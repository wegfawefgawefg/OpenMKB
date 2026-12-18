// What each of game 2's screens has its apes play, as the original's modes ask: the ball's roll on
// the stages, rowing in Monkey Boat, batting, pitching and fielding, and the tennis strokes.
// decomp2: ball.c (u_choose_ape_anim), boat_ape.c, bb_ape.c, bb_batter.c, bb_ball.c, bb_fielder.c, tn_act.c
#include "view/apes.hpp"

#include "formats/motion.hpp"
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "world/course.hpp"

#include <algorithm>

static constexpr int common = 0; // the common MAL's states
static constexpr std::uint32_t standing = 1, falling = 2;
static constexpr std::uint32_t motion_ended = 0x2000;
static constexpr float teeter_speed = 0.05f; // ours: the monkeys' edge test doesn't look at speed

// the game 1 monkey's turn (it faces -x) as an ape's (it faces -z)
static Quat ape_turn(const Quat& monkey) {
    Mtx m = to_mtx(monkey);
    rotate_y(m, 0x4000);
    return to_quat(m);
}

static Quat yaw_turn(Angle yaw) {
    Mtx m = identity();
    rotate_y(m, yaw);
    return to_quat(m);
}

// the speeds (km/h) the common MAL's state 2 sub-entries start at: the MAL's own (unk14), which we
// don't read yet, as boat_ape.c's fn_14_113A4 has them, the fast one from 100
static constexpr float rolling_from[13] = {0, 1, 2.5f, 4, 5.5f, 7, 8.4f, 10, 13, 16, 30, 65, 100};

static int rolling_sub(float kmh) {
    for (int i = 12; i >= 0; --i) {
        if (kmh > rolling_from[i]) {
            return i;
        }
    }
    return 0;
}

// in a rolling ball. decomp2: u_choose_ape_anim, choose_goal_ape_anim
void pose_rolling(Ape& ape, const ApeCharacter& files, const World& world, const Ball& ball) {
    const float speed = length(ball.vel);
    ape.flags &= ~0x13u;
    if (!ball.on_ground && ball.vel.y < -0.16203703f) {
        ape.flags |= falling;
    } else if (speed < 0.00027777778f) {
        ape.flags |= standing;
    }
    ape.facing = ape_turn(ball.monkey);
    ape.pos = ball.pos;
    if (ape.flags & falling) {
        ape_ask(ape, files, common, 5, 0);
    } else if (ball.state == BallState::goal && is_bonus_stage(world)) {
        ape_ask(ape, files, 1, 0, 0); // decomp2: the main MAL's bonus cheer
    } else if (ball.state == BallState::goal) {
        const int left = std::clamp(world.clock, 0, clock_steps);
        const int sub = left * 5 > clock_steps * 4   ? 8
                        : left * 5 > clock_steps * 3 ? 6
                        : left * 5 > clock_steps * 2 ? 4
                        : left * 5 > clock_steps     ? 2
                                                     : 0;
        ape_ask(ape, files, common, 7, sub);
    } else if (world.end == StageEnd::time_over) {
        ape_ask(ape, files, common, 8, 1);
    } else if (ape.teeter && ball.on_ground && speed < teeter_speed) {
        ape_ask(ape, files, common, 4, 1); // decomp2: BALL_FLAG_TEETER
    } else if (ape.flags & standing) {
        ape_ask(ape, files, common, 1, 0);
    } else {
        ape_ask(ape, files, common, 2, rolling_sub(216 * speed));
    }
}

// decomp2: fn_14_113A4: the power-up's roll by speed
static void pose_boat_power(Ape& ape, const ApeCharacter& files, const Ball& ball) {
    float kmh = 216 * length(ball.vel);
    int motion = 0;
    if (kmh >= 100) {
        kmh = std::min(kmh, 160.0f);
        motion = 12;
        ape_set_speed(ape, 0.65f + 0.35f * ((kmh - 100) / 60));
    } else {
        for (int i = 11; i >= 0; --i) {
            if (rolling_from[i] <= kmh) {
                motion = i;
                break;
            }
        }
        ape_set_speed(ape, 1);
    }
    ape_ask(ape, files, common, 2, motion);
}

// decomp2: fn_14_108A4 and what it calls
static void pose_boat(Ape& ape, const ApeCharacter& files, const World& world, int index, float& lift) {
    static constexpr int boat = 18;
    static constexpr int push_off_steps = 44; // a stroke at 0.9
    const Boater& b = world.boat.boaters[static_cast<std::size_t>(index % max_players)];
    const Ball& ball = world.balls[static_cast<std::size_t>(index)];
    int racing_count = 0;
    for (const Boater& other : world.boat.boaters) {
        racing_count += other.out ? 0 : 1;
    }
    if (b.finished && !(b.place >= 2 && b.place == racing_count)) {
        // fn_14_10B28: the place's pose after a jump
        ape_set_speed(ape, 1);
        if (ape.ask_scene == boat) {
            if (ape.ask_sub != 6) {
                ape_ask(ape, files, boat, 0, 6);
            } else if (ape.flags & motion_ended) {
                static constexpr int poses[4] = {8, 6, 4, 2};
                ape_ask(ape, files, common, 7, poses[std::clamp(b.place - 1, 0, 3)]);
            }
        } else if (ape.ask_scene == 0 && ape.ask_state != 7) {
            ape_ask(ape, files, boat, 0, 6);
        }
    } else if (b.finished || b.state == BoaterState::out) {
        ape_set_speed(ape, 1); // fn_14_10CE4: last, or out
        ape_ask(ape, files, common, 8, 1);
    } else if (world.boat.phase == BoatPhase::race && b.state == BoaterState::row) {
        // fn_14_10E58 (fn_14_11298 for the computer's: ours rows side to side like a player)
        if (b.state_steps < push_off_steps && b.ape_motion == 0) {
            // fn_14_10DE0: FORCE_FIRE's push-off, a right stroke at 0.9
            ape_set_speed(ape, 0.9f);
            ape_ask(ape, files, boat, 0, 2);
        } else if (b.power_steps > 30) {
            pose_boat_power(ape, files, ball);
        } else {
            ape_set_speed(ape, b.cpu ? 1.5f : b.ape_speed);
            ape_ask(ape, files, boat, 0, b.ape_motion);
        }
    } else {
        ape_set_speed(ape, 1);
        ape_ask(ape, files, boat, 0, 0);
    }
    // sat on the boat: lifted, more when finished, less while the power-up grows it
    if (b.finished || b.state == BoaterState::out) {
        lift = std::min(lift + 0.3f / 12, 0.3f);
    } else if (b.power_steps > 0) {
        lift = 0.1f * (1 - b.scale) / 0.25f;
    } else {
        lift = 0.1f;
    }
    ape.pos = ball.pos + Vec3{0, lift, 0};
    Mtx m = identity();
    rotate_y(m, b.rot_y);
    rotate_x(m, b.rot_x);
    rotate_z(m, b.rot_z);
    ape.facing = to_quat(m);
}

// Monkey Baseball: new_ape_stat_motion(ape, 22, kind, state). decomp2: bb_ape_thread, bb_get_motion
static void pose_baseball(Ape& ape, const ApeCharacter& files, const World& world, int index) {
    static constexpr int bball = 22;
    const Baseball& bb = world.baseball;
    const Ball& ball = world.balls[static_cast<std::size_t>(index)];
    const float speed = length(ball.vel);
    ape.pos = ball.pos;
    ape.facing = ape_turn(ball.monkey);
    ape.flags &= ~0x13u;
    if (speed < 0.00027777778f) {
        ape.flags |= standing;
    }
    if (bb.phase == BaseballPhase::title && index <= baseball_batter) {
        // decomp2: bb_title_ball_init: bb_set_motion(0, 1, 4), (1, 0, 0)
        ape_ask(ape, files, bball, index == 0 ? 1 : 0, index == 0 ? 4 : 0);
        return;
    }
    if (bb.phase == BaseballPhase::wheel && index == baseball_batter) {
        ape_ask(ape, files, bball, 1, 4); // decomp2: bb_lot_ball_init: bb_set_motion(7, 1, 4)
        return;
    }
    if (index == baseball_ball) {
        // the pitcher in the ball. decomp2: bb_ball.c: 5 the throw, then by speed
        int motion = 0;
        if (bb.phase == BaseballPhase::wind_up || bb.phase == BaseballPhase::ready) {
            motion = 5;
        } else if (bb.phase == BaseballPhase::pitch || bb.phase == BaseballPhase::hit ||
                   bb.phase == BaseballPhase::chase) {
            motion = speed < 0.01f ? 4 : speed < 0.03f ? 3 : speed < 0.06f ? 2 : 1;
            if (!(ape.flags & motion_ended) && ape_in_state(ape, bball, 0) && ape.ask_sub >= 1 && ape.ask_sub <= 4) {
                motion = ape.ask_sub; // decomp2: bb_ball_run_motion changes at a motion's end
            }
        }
        ape_ask(ape, files, bball, 0, motion);
        return;
    }
    if (index == baseball_batter) {
        // decomp2: bb_batter.c's steps, and bbBatterMotions by side of the plate; it stands
        // facing the pitcher, its motions turn it (bb_batter_place)
        const int side = baseball_bat_side(bb);
        ape.facing = {0, 0, 0, 1};
        int motion = 0; // ready
        if (bb.swinging) {
            motion = 3; // the swing
        } else if (bb.swung && (bb.phase == BaseballPhase::pitch || bb.phase == BaseballPhase::hit)) {
            motion = 4; // the follow through
        } else if (bb.phase == BaseballPhase::wind_up) {
            motion = 1; // the bat up
        } else if (bb.phase == BaseballPhase::pitch) {
            motion = 2; // waiting
        } else if (bb.phase == BaseballPhase::call && !bb.swung) {
            motion = 6; // the ball went past
        } else if (speed > 0.005f) {
            motion = 5; // walking
        }
        if (motion == 4 && ape.ask_sub / 2 == 4 && (ape.flags & motion_ended)) {
            motion = 0;
        }
        ape_ask(ape, files, bball, 1, motion * 2 + side);
        if (motion == 3) {
            ape_ask_frame(ape, bb.swing_frame); // the world's swing, frame for frame
        }
        return;
    }
    // a fielder: 1 guarding, 2 running, 0 resting. decomp2: bb_fielder.c
    int motion = 1;
    if (speed > 0.01f) {
        motion = 2;
    } else if (bb.phase == BaseballPhase::call || bb.phase == BaseballPhase::change) {
        motion = 0;
    }
    if (ball.vel.x * ball.vel.x + ball.vel.z * ball.vel.z > 0.0001f) {
        ape.facing = yaw_turn(arc_tangent(-ball.vel.x, -ball.vel.z));
    }
    ape_ask(ape, files, bball, 2, motion);
}

// Monkey Tennis: tn_act.c's steps as (motion, variant) of state 0x14's
static void pose_tennis(Ape& ape, const ApeCharacter& files, const World& world, int index) {
    static constexpr int tennis = 20;
    const Tennis& tn = world.tennis;
    const Ball& ball = world.balls[static_cast<std::size_t>(index)];
    const TennisPlayer& player = tn.players[static_cast<std::size_t>(index)];
    ape.pos = ball.pos;
    ape.facing = ape_turn(ball.monkey);
    const float speed = length(ball.vel);
    int motion = 0, variant = 1; // waitSteps
    const bool won = tn.winner == player.team;
    if (player.pose == pose_walk_on || player.pose == pose_stand) {
        // decomp2: tn_act.c introWalkSteps, introStandSteps
        ape_ask(ape, files, tennis, 0, player.pose == pose_walk_on ? 3 : 1);
        return;
    }
    if (tn.phase == TennisPhase::point_over || tn.phase == TennisPhase::game_over ||
        tn.phase >= TennisPhase::results) {
        motion = 0;
        variant = won ? 6 : 8; // win1Steps, lose1Steps
    } else if (tn.phase == TennisPhase::serve && index == tn.server) {
        motion = 1;
        if (tn.toss > 0) {
            variant = tn.hit_at > 0 && tn.toss >= tn.hit_at ? 5 : 3; // serveHitSteps, serveTossSteps
        } else {
            variant = speed > 0.005f ? 2 : 0; // serveWalkSteps, serveWaitSteps
        }
    } else if (player.swing > 0) {
        // which side of it the ball is: forehand on the right
        const Vec3 at = world.balls[tennis_most].pos - ball.pos;
        const Vec3 right = transform_vector(to_mtx(ape.facing), {1, 0, 0});
        const bool forehand = at.x * right.x + at.z * right.z >= 0;
        if (player.shot == shot_smash) {
            motion = 4;
            variant = 2;
        } else {
            motion = 2;
            variant = forehand ? 1 : 3;
        }
    } else if (speed > 0.04f) {
        variant = 5; // runSteps
    } else if (speed > 0.005f) {
        motion = 1;
        variant = 6; // walkSteps
    }
    ape_ask(ape, files, tennis, motion, variant);
}

void pose_ball_ape(Ape& ape, const ApeCharacter& files, const World& world, int ball, float& lift) {
    switch (world.screen) {
    case Screen::boat:
        pose_boat(ape, files, world, ball, lift);
        break;
    case Screen::baseball:
        pose_baseball(ape, files, world, ball);
        break;
    case Screen::tennis:
        if (ball < tennis_most) {
            pose_tennis(ape, files, world, ball);
        }
        break;
    case Screen::race:
    case Screen::fight:
    case Screen::target:
    case Screen::dogfight:
    case Screen::golf:
        pose_party_ape(ape, files, world, ball);
        break;
    default:
        pose_rolling(ape, files, world, world.balls[static_cast<std::size_t>(ball)]);
        if (world.end == StageEnd::staff_roll2) {
            // decomp2: staff_roll.c fn_2_1B788: the goal's cheer, the big ball's bigger
            const Ball& mine = world.balls[static_cast<std::size_t>(ball)];
            const Roll2Player& roll = world.roll2.players[mine.player % max_players];
            ape_ask(ape, files, 0, 7, roll.power != 0 ? 8 : 4);
            // landed, in the intro's last three seconds it turns slowly up the floor
            if (roll.landed && roll.countdown <= 3 * 60) {
                ape.facing = slerp(ape.last_facing, Quat{0, 0, 0, 1}, 0.02f);
            }
        }
        break;
    }
}
