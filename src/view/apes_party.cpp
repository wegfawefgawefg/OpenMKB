// What game 2's apes play in its party games where they ride in their balls: the race's start,
// hits, finish and fall; the fight's win and loss; the wings in Target and Dogfight; golf's
// address, backswing, downswing and follow through by club and power.
// decomp2: mini_race_6.c (race2_ape_pick_anim), mini_fight_6.c (fight_ape_main), mini_pilot.c
// (pilot2_ape_pick_anim), dogfight.c (dogfight_ape_pick_anim), mini_golf_6.c
#include "view/apes.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"

#include <algorithm>

static constexpr int common = 0;
static constexpr std::uint32_t falling = 2;
static constexpr std::uint32_t motion_ended = 0x2000;

// decomp2: race2_ape_pick_anim
static void pose_race(Ape& ape, const ApeCharacter& files, const World& world, const Ball& ball) {
    static constexpr int race = 12;
    const Racer& racer = world.race.racers[static_cast<std::size_t>(ball.player % max_players)];
    pose_rolling(ape, files, world, ball); // the place, facing and flags, and the roll by speed
    ape_set_speed(ape, 1);
    if (world.race.phase == RacePhase::intro) {
        ape_ask(ape, files, common, 1, 0);
    } else if (world.race.phase == RacePhase::ready) {
        ape_ask(ape, files, race, 0, 0); // the ready pose
    } else if (ape.flags & falling || racer.state == RacerState::fallen) {
        ape_ask(ape, files, common, 5, 0);
    } else if (world.race.out_of_time || racer.state == RacerState::unplaced) {
        ape_ask(ape, files, common, 8, 1);
    } else if (racer.finished) {
        ape_ask(ape, files, common, 7, racer.place >= 5 ? 0 : (5 - racer.place) * 2);
    } else if (racer.hit_steps > 0) {
        // spun by a hit, then the dizzy one after it
        const bool after = ape.scene == race && ape.now_sub == 1 && (ape.flags & motion_ended);
        ape_ask(ape, files, race, 0, after || (ape.scene == race && ape.now_sub == 6) ? 6 : 1);
    }
}

// decomp2: fight_ape_main: the round's end has the ones left cheer and the fallen sulk
static void pose_fight(Ape& ape, const ApeCharacter& files, const World& world, const Ball& ball, int index) {
    static constexpr int wins[5] = {0, 2, 4, 6, 8};
    const Fighter& fighter = world.fight.fighters[static_cast<std::size_t>(ball.player % max_players)];
    pose_rolling(ape, files, world, ball);
    if (world.fight.phase != FightPhase::round_end && world.fight.phase != FightPhase::results) {
        return;
    }
    // the original draws one of these at random; here one by ball and round
    const int pick = index + world.fight.round;
    if (fighter.state == FighterState::play) {
        ape_ask(ape, files, common, 7, wins[pick % 5]);
    } else {
        ape_ask(ape, files, common, 8, pick % 2);
    }
}

// decomp2: pilot2_ape_pick_anim: along the wings, leaning with the stick
static void pose_target(Ape& ape, const ApeCharacter& files, const World& world, const Ball& ball) {
    static constexpr int pilot = 14;
    const int player = ball.player % max_players;
    const Flier& flier = world.target.fliers[static_cast<std::size_t>(player)];
    pose_rolling(ape, files, world, ball);
    if (flier.spread > 0) {
        const int stick = world.players[static_cast<std::size_t>(player)].input.stick_x;
        int sub = 0;
        if (flier.state == FlierState::crash || flier.hit) {
            sub = ball.on_ground ? 5 : 2;
        } else if (flier.sea_steps > 0) {
            sub = 2;
        } else if (stick < -30) {
            sub = 7;
        } else if (stick > 30) {
            sub = 8;
        }
        ape_ask(ape, files, pilot, 0, sub);
    } else if (flier.state == FlierState::landed && flier.done_steps > 0) {
        const int points = flier.points;
        ape_ask(ape, files, common, 7, points >= 3000 ? 8 : points >= 1000 ? 6 : points >= 500 ? 4 : points >= 100 ? 2 : 0);
    }
}

// decomp2: bowl_ape_pick_anim: placing, the run-up by power, the roll's first steps and the result's
// cheer or sulk by what was knocked down
static void pose_bowling(Ape& ape, const ApeCharacter& files, const World& world, const Ball& ball) {
    static constexpr int bowl = 16;
    static constexpr int roll_steps = 1020; // decomp2: 0x3FC
    const Bowler& bowler = world.bowling.bowlers[static_cast<std::size_t>(ball.player % max_players)];
    pose_rolling(ape, files, world, ball);
    const ScoreCard& card = bowler.card;
    const int roll = roll_index(card); // the one just bowled, till the next starts
    switch (bowler.state) {
    case BowlerState::pick:
    case BowlerState::place:
        ape_ask(ape, files, bowl, 0, ball.vel.x > 0 ? 1 : ball.vel.x < 0 ? 2 : 0);
        break;
    case BowlerState::intro:
    case BowlerState::angle:
    case BowlerState::power:
        ape_ask(ape, files, bowl, 0, 0);
        break;
    case BowlerState::run_up:
        if (bowler.timer > 70) {
            ape_ask(ape, files, bowl, 1, 4);
        } else if (bowler.timer > 1) {
            ape_ask(ape, files, bowl, 1, bowler.power >= 1 ? 0 : bowler.power > 0.66f ? 1 : bowler.power > 0.33f ? 2 : 3);
        } else {
            ape_ask(ape, files, common, 6, 0);
        }
        break;
    case BowlerState::roll:
        if (bowler.timer > roll_steps - 30) {
            ape_ask(ape, files, common, 6, 0);
        }
        break;
    case BowlerState::result:
        if (world.bowling.special != 0) {
            // decomp2: BOWL_STATE_STRIKE_END, by the roll's pins and the run of strikes
            const int pins = card.pins[static_cast<std::size_t>(roll)];
            if (pins >= 10) {
                ape_ask(ape, files, card.strikes < 20 ? common : bowl, card.strikes < 20 ? 7 : 2,
                        card.strikes < 3 ? 4 : card.strikes < 20 ? 8 : 0);
            } else if (pins >= 6) {
                ape_ask(ape, files, common, 7, 0);
            } else if (pins > 0) {
                ape_ask(ape, files, common, 8, 0);
            } else {
                ape_ask(ape, files, bowl, 3, 0);
            }
            break;
        }
        if (world.bowling.challenge) {
            if (bowler.standing == 0) {
                ape_ask(ape, files, card.cleared == 0x3FF ? bowl : common, card.cleared == 0x3FF ? 2 : 7,
                        card.cleared == 0x3FF ? 0 : 6);
            } else {
                ape_ask(ape, files, card.balls_left < 1 ? bowl : common, card.balls_left < 1 ? 3 : 8, 0);
            }
            break;
        }
        if (!bowler.reached) {
            ape_ask(ape, files, bowl, 3, 0); // fell out
            break;
        }
        switch (card.kinds[static_cast<std::size_t>(roll)]) {
        case RollKind::strike:
            if (card.strikes < 12) {
                ape_ask(ape, files, common, 7, card.strikes < 3 ? 4 : 8);
            } else {
                ape_ask(ape, files, bowl, 2, 0);
            }
            break;
        case RollKind::spare:
            ape_ask(ape, files, common, 7, 2);
            break;
        case RollKind::zero:
        case RollKind::miss:
            ape_ask(ape, files, bowl, 3, 0);
            break;
        default:
            if (card.pins[static_cast<std::size_t>(roll)] >= 6 &&
                (card.ball == 1 || (card.frame == bowling_frames && card.ball == 2 && roll > 0 &&
                                    card.kinds[static_cast<std::size_t>(roll - 1)] == RollKind::strike))) {
                ape_ask(ape, files, common, 7, 0);
            } else {
                ape_ask(ape, files, common, 8, 0);
            }
            break;
        }
        break;
    default:
        break;
    }
}

// decomp2: dogfight_ape_pick_anim
static void pose_dogfight(Ape& ape, const ApeCharacter& files, const World& world, const Ball& ball, int index) {
    static constexpr int dogf = 19;
    const Pilot& pilot = world.dogfight.pilots[static_cast<std::size_t>(index % max_players)];
    pose_rolling(ape, files, world, ball);
    if (world.dogfight.phase == DogfightPhase::results) {
        ape_ask(ape, files, dogf, 1, pilot.rank <= 1 ? 0 : 1); // won, lost
    } else if (pilot.spread > 0) {
        ape_ask(ape, files, dogf, 0, pilot.down || pilot.tumble > 0 ? 1 : 0); // flying, hurt
    }
}

// decomp2: mini_golf_6.c: 0 the address, 1 the follow through, 3 the swing (the putter's in 0)
static void pose_golf(Ape& ape, const ApeCharacter& files, const World& world, const Ball& ball) {
    static constexpr int golf = 15;
    static constexpr int swing_motions[golf_clubs2][3] = {
        {5, 4, 3}, {5, 4, 3}, {5, 4, 3}, {4, 3, 2}, {4, 3, 2}, {4, 3, 2}, {3, 2, 1}, {3, 2, 1},
        {3, 2, 1}, {3, 2, 1}, {2, 1, 0}, {2, 1, 0}, {2, 1, 0}, {2, 1, 0}, {2, 1, 0}};
    static constexpr int backswing = 31, downswing = 36;
    const Golfer& golfer = world.golf.golfers[static_cast<std::size_t>(ball.player % max_players)];
    const int club = std::min<int>(golfer.club, golf_clubs2 - 1);
    const bool putter = putter2(club);
    pose_rolling(ape, files, world, ball);
    switch (golfer.state) {
    case GolferState::ready:
    case GolferState::aim:
    case GolferState::look:
        ape_ask(ape, files, golf, 0, 0);
        break;
    case GolferState::wind_up:
    case GolferState::power:
        if (golfer.state == GolferState::wind_up && golfer.state_steps <= backswing) {
            ape_ask(ape, files, golf, putter ? 0 : 3, putter ? 1 : 0);
        } else {
            ape_ask(ape, files, golf, putter ? 0 : 3, putter ? 2 : 1);
        }
        break;
    case GolferState::swing:
        if (golfer.state_steps < downswing) {
            ape_ask(ape, files, golf, putter ? 0 : 3, putter ? 3 : 2);
        } else {
            const int band = golfer.power < 0.333333f ? 2 : golfer.power < 0.66666666f ? 1 : 0;
            ape_ask(ape, files, golf, 1, swing_motions[club][band]);
        }
        break;
    case GolferState::holed:
        if (world.golf.phase == GolfPhase::under_par && world.golf.scene) {
            // decomp2: golf_draw_round_end: a celebration at random (hudApeMotions) whenever the last
            // has played twice; ours picks by the step, the same on every machine
            static constexpr int cheers[5] = {0, 2, 4, 6, 8};
            if (ape_in_state(ape, common, 7) && ape.ask_state == 7 && ape.body.now.loops < 2) {
                ape_ask(ape, files, common, 7, ape.ask_sub);
            } else {
                const std::uint32_t dice = (static_cast<std::uint32_t>(world.golf.steps) + 7u * static_cast<std::uint32_t>(ball.player)) * 2654435761u;
                ape_ask(ape, files, common, 7, cheers[(dice >> 16) % 5]);
            }
            break;
        }
        ape_ask(ape, files, common, 7, 4);
        break;
    case GolferState::out:
    case GolferState::gave_up:
        ape_ask(ape, files, common, 8, golfer.state == GolferState::out ? 0 : 1);
        break;
    default:
        break;
    }
}

void pose_party_ape(Ape& ape, const ApeCharacter& files, const World& world, int index) {
    const Ball& ball = world.balls[static_cast<std::size_t>(index)];
    switch (world.screen) {
    case Screen::race:
        pose_race(ape, files, world, ball);
        break;
    case Screen::fight:
        pose_fight(ape, files, world, ball, index);
        break;
    case Screen::target:
        pose_target(ape, files, world, ball);
        break;
    case Screen::dogfight:
        pose_dogfight(ape, files, world, ball, index);
        break;
    case Screen::golf:
        pose_golf(ape, files, world, ball);
        break;
    case Screen::bowling:
        pose_bowling(ape, files, world, ball);
        break;
    default:
        pose_rolling(ape, files, world, ball);
        break;
    }
}
