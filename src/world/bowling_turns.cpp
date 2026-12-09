// A game of Monkey Bowling: who bowls when, and the end. All at once, everyone bowls their frames
// on their own lane as fast as they like. Taking turns, one bowls a frame while the rest watch, the
// lowest frame first. When the leader changes World::turns, whoever is mid-frame finishes it, then
// everyone goes on the new way.
#include "world/bowling.hpp"

#include "math/trig.hpp"
#include "stage/game_data.hpp"
#include "world/commend_games.hpp"
#include "world/step.hpp"

#include <algorithm>
#include <cstring>

static constexpr int card_steps = 60 * 20;
static constexpr int results_steps = 60 * 30;
static constexpr int skip_steps = 120; // A goes on after this

void start_bowling(World& world, bool challenge) {
    std::memset(static_cast<void*>(&world.bowling), 0, sizeof world.bowling);
    world.screen = Screen::bowling;
    world.bowling.challenge = challenge ? 1 : 0;
    world.bowling.game = world.game;
    world.bowling.nine = world.game == Game::two && !challenge && world.bowling_rule == 1 ? 1 : 0;
    world.bowling.strike = world.game == Game::two && !challenge && world.bowling_rule == 2 ? 1 : 0;
    world.bowling.special = world.game == Game::two && !challenge && world.bowling_rule == 0
                                ? std::min<std::uint8_t>(world.bowling_special, 3)
                                : 0;
    world.started_stage = 0;
}

static bool is_done(const Bowling& bowling, const Bowler& bowler) {
    return bowler.card.frame > card_frames(bowling);
}

int count_bowlers(const World& world) {
    int count = 0;
    for (const Bowler& bowler : world.bowling.bowlers) {
        count += bowler.in;
    }
    return count;
}

int bowler_points(const Bowling& bowling, int player) {
    return bowling.bowlers[player].card.total;
}

// best first. decomp: bowl_game_end
int bowling_standings(const World& world, std::array<int, max_players>& order) {
    int count = 0;
    for (int i = 0; i < max_players; ++i) {
        if (world.bowling.bowlers[i].in && plays(world.players[i])) {
            order[count++] = i;
        }
    }
    std::sort(order.begin(), order.begin() + count, [&](int a, int b) {
        const int pa = bowler_points(world.bowling, a), pb = bowler_points(world.bowling, b);
        return pa != pb ? pa > pb : a < b;
    });
    return count;
}

int watched_bowler(const World& world, int player) {
    const auto& bowlers = world.bowling.bowlers;
    if (world.bowling.phase != BowlingPhase::play ||
        (bowlers[player].in && bowlers[player].state != BowlerState::waiting)) {
        return player;
    }
    for (int i = 1; i < max_players; ++i) {
        const int other = (player + i) % max_players;
        if (bowlers[other].in && bowlers[other].state != BowlerState::waiting) {
            return other;
        }
    }
    return player;
}

// decomp: stage time to the groups' poses, as step_groups does
void pose_pinsetter(const Stage& stage, int machine, int group, GroupPose& pose) {
    if (group >= static_cast<int>(stage.groups.size())) {
        return;
    }
    float seconds = static_cast<float>(static_cast<float>(machine) / 60.0);
    seconds += static_cast<float>(stage.loop_start);
    const float loop = static_cast<float>(stage.loop_end - stage.loop_start);
    if (loop > 0) {
        seconds -= loop * round_down(seconds / loop);
    }
    seconds += static_cast<float>(stage.loop_start);
    const AnimGroup& anim = stage.groups[static_cast<std::size_t>(group)];
    pose.pos = anim.pos;
    pose.rot = anim.rot;
    pose_group(anim, seconds, pose);
}

// who is here bowls; who left doesn't; a newcomer starts at the frame the slowest is on, with
// nothing in the frames before
static void follow_party(World& world) {
    Bowling& bowling = world.bowling;
    int slowest = card_frames(bowling) + 1;
    for (const Bowler& bowler : bowling.bowlers) {
        if (bowler.in) {
            slowest = std::min<int>(slowest, bowler.card.frame);
        }
    }
    if (slowest > card_frames(bowling)) {
        slowest = 1;
    }
    for (int i = 0; i < max_players; ++i) {
        Bowler& bowler = bowling.bowlers[i];
        if (!plays(world.players[i])) {
            if (bowler.in) {
                // a watcher keeps their card, without the frame they were in the middle of
                const ScoreCard card = bowler.card;
                bowler = {};
                if (world.players[i].here) {
                    bowler.card = card;
                    drop_frame_rolls(bowler.card, bowling.strike != 0);
                }
                world.balls[i] = {};
            }
            continue;
        }
        if (bowler.in) {
            continue;
        }
        // back from watching: their own card (a kept one's frame is never 0), caught up like a newcomer's
        const ScoreCard card = bowler.card;
        bowler = {};
        bowler.in = 1;
        clear_card(bowler.card);
        if (card.frame != 0) {
            bowler.card = card;
        }
        if (!bowling.challenge) {
            catch_up_card(bowler.card, slowest, bowling.strike != 0);
        }
        rack_pins(bowler, full_rack(bowling, bowler));
        bowler.standing = static_cast<std::uint16_t>(full_rack(bowling, bowler));
        reset_bowling_ball(world, i);
        world.players[i].camera = {};
    }
}

static void start_frame(World& world, int player) {
    if (world.bowling.challenge) {
        Bowler& bowler = world.bowling.bowlers[player];
        bowler.state = BowlerState::pick;
        bowler.steps = 0;
        bowler.view = BowlView::position;
        reset_bowling_ball(world, player);
        return;
    }
    set_up_roll(world, player);
}

// decomp: u_init_player_data_2 (who is next)
static void start_frames(World& world) {
    Bowling& bowling = world.bowling;
    int busy = 0;
    for (const Bowler& bowler : bowling.bowlers) {
        busy += bowler.in && bowler.state != BowlerState::waiting;
    }
    // a change of way waits for the frames being bowled
    if (busy == 0) {
        bowling.turns = world.turns;
    } else if (bowling.turns != world.turns) {
        return;
    }
    if (!bowling.turns) {
        for (int i = 0; i < max_players; ++i) {
            const Bowler& bowler = bowling.bowlers[i];
            if (bowler.in && bowler.state == BowlerState::waiting && !is_done(bowling, bowler)) {
                start_frame(world, i);
            }
        }
        return;
    }
    if (busy > 0) {
        return;
    }
    // the lowest frame first, then by number
    int next = -1;
    for (int i = 0; i < max_players; ++i) {
        const Bowler& bowler = bowling.bowlers[i];
        if (bowler.in && !is_done(bowling, bowler) &&
            (next < 0 || bowler.card.frame < bowling.bowlers[next].card.frame)) {
            next = i;
        }
    }
    if (next >= 0) {
        start_frame(world, next);
    }
}

static bool all_done(const World& world) {
    int in = 0;
    for (const Bowler& bowler : world.bowling.bowlers) {
        if (bowler.in) {
            in += 1;
            if (!is_done(world.bowling, bowler) || bowler.state != BowlerState::waiting) {
                return false;
            }
        }
    }
    return in > 0;
}

static void go_to(World& world, BowlingPhase phase, BowlingCue cue) {
    world.bowling.phase = phase;
    world.bowling.steps = 0;
    add_bowling_cue(world, cue, world.leader);
}

// decomp: bowl_init
static void start_lane(World& world, const Stage& stage) {
    world.started_game = world.bowling.game;
    world.started_stage = stage.id;
    world.stage = stage.id;
    world.game = world.bowling.game;
    world.phase = StagePhase::play;
    world.ready_steps = 0;
    world.stage_time = 0;
    world.groups = {};
    world.balls = {};
    reset_groups(world, stage);
    for (Bowler& bowler : world.bowling.bowlers) {
        bowler.in = 0;
    }
    world.bowling.turns = world.turns;
    world.bowling.phase = BowlingPhase::play;
    world.bowling.steps = 0;
}

void step_bowling(World& world, GameData& data) {
    Bowling& bowling = world.bowling;
    const Stage* stage = bowling.game == Game::two ? find_stage(data, Game::two, bowling_stage2)
                                                     : find_stage(data, Game::one, bowling_stage);
    if (!stage) {
        return;
    }
    if (world.started_stage != stage->id) {
        start_lane(world, *stage);
    }
    bowling.steps = std::min(bowling.steps + 1, 1 << 29);
    const bool a = anyone_pressed(world, button_a);
    switch (bowling.phase) {
    case BowlingPhase::play:
        follow_party(world);
        start_frames(world);
        step_bowlers(world, *stage);
        if (all_done(world)) {
            go_to(world, BowlingPhase::card, BowlingCue::card);
        }
        break;
    case BowlingPhase::card:
        step_bowlers(world, *stage);
        if (bowling.steps > card_steps || (a && bowling.steps > skip_steps)) {
            go_to(world, BowlingPhase::results, BowlingCue::results);
            ask_party_record(world);
        }
        break;
    case BowlingPhase::results:
        if (step_party_commend(world)) {
            break;
        }
        if (bowling.steps > results_steps || (a && bowling.steps > skip_steps)) {
            if (!start_party_commend(world)) {
                go_to_menu(world);
            }
        }
        break;
    }
}
