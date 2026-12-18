#include "capture_moments.hpp"

#include "world/bowling.hpp"
#include "world/fight.hpp"
#include "world/golf.hpp"
#include "world/race.hpp"
#include "world/target.hpp"
#include "world/world.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

bool parse_moment(const char* value, Moment& moment) {
    const char* comma = std::strchr(value, ',');
    if (comma == nullptr) {
        return false;
    }
    moment.name.assign(value, static_cast<std::size_t>(comma - value));
    moment.frame = std::atoi(comma + 1);
    return moment.frame > 0;
}

// the ball dropped on the cup with this stroke counted, so it holes as it stops
static void hole_out(World& world, int strokes) {
    Golf& golf = world.golf;
    Golfer& golfer = golf.golfers[0];
    Ball& ball = world.balls[0];
    golfer.strokes[golf.hole] = static_cast<std::uint8_t>(strokes);
    ball.pos = ball.prev_pos = golf.cup + Vec3{0, 0.5f, 0};
    ball.vel = {0, 0, 0};
    golfer.state = GolferState::roll;
    golfer.state_steps = 0;
    golfer.still_steps = 0;
    golfer.knocked = 0;
}

// frames 1 to 9 bowled 9 and a miss, as the Dolphin pokes have it
static void tenth_frame(World& world) {
    for (Bowler& bowler : world.bowling.bowlers) {
        if (!bowler.in) {
            continue;
        }
        for (int frame = 1; frame < bowling_frames; ++frame) {
            score_roll(bowler.card, 1);
            next_roll(bowler.card);
            score_roll(bowler.card, 1);
            next_roll(bowler.card);
        }
    }
}

// and the ball put back on the middle of the lane, heading straight, so it gets there
static void knock_all(World& world) {
    Ball& ball = world.balls[0];
    ball.pos.x = ball.prev_pos.x = 0;
    ball.vel.x = 0;
    for (BowlPin& pin : world.bowling.bowlers[0].pins) {
        if (pin.state & pin_live) {
            pin.state = static_cast<std::uint8_t>(pin.state | pin_hit);
        }
    }
}

// straight down onto the middle target of the round's stage
static void land(World& world) {
    Flier& flier = world.target.fliers[0];
    Ball& ball = world.balls[0];
    ball.pos.x = 0;
    ball.pos.z = -200;
    ball.prev_pos = ball.pos;
    ball.vel = {0, std::min(ball.vel.y, 0.0f), 0};
    flier.state = FlierState::drop;
    flier.state_steps = 0;
}

// the scores as Dolphin's p1-fight-2900 had them, one win the match
static void fight_end(World& world) {
    static constexpr int scores[4] = {0, 25, 5, 45};
    for (int i = 0; i < max_players; ++i) {
        world.fight.fighters[i].score = i < 4 ? scores[i] : 0;
    }
    world.fight_rules.wins = 1;
    world.fight.rank_again = 1; // keep_ranks puts them in order
    world.fight.clock = 30;
}

// everyone a hair short of the line on the last lap, in seat order
static void finish(World& world) {
    Race& race = world.race;
    for (std::size_t i = 0; i < race.racers.size(); ++i) {
        Racer& racer = race.racers[i];
        racer.lap = static_cast<std::uint8_t>(race.laps - 1);
        racer.raw_lap_dist = 99.9f - 0.4f * static_cast<float>(i);
    }
}

void apply_moments(World& world, const std::vector<Moment>& moments, int frame) {
    for (const Moment& moment : moments) {
        if (moment.frame != frame) {
            continue;
        }
        const std::string& name = moment.name;
        if (name.size() == 5 && name.compare(0, 4, "hole") == 0 && name[4] >= '1' && name[4] <= '9') {
            hole_out(world, name[4] - '0');
        } else if (name == "tenth") {
            tenth_frame(world);
        } else if (name == "knock") {
            knock_all(world);
        } else if (name == "last-round") { // of ten, as Dolphin's 10 ROUND FLIGHT
            world.target.rounds = 10;
            world.target.round = 10;
        } else if (name == "land") {
            land(world);
        } else if (name == "fight-end") {
            fight_end(world);
        } else if (name == "finish") {
            finish(world);
        } else {
            std::fprintf(stderr, "--moment: no %s\n", name.c_str());
        }
    }
}
