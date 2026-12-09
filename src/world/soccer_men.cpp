// Monkey Soccer's men each frame: the defender and the keeper, tackles, every man's role, the kick
// they asked for, keeping them apart and moving them; the motions the play reads back.
// decomp2: mini_futsal.c parts 3 and 4 (futsal_defend .. futsal_part_players, move_players)
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "world/soccer.hpp"
#include "world/soccer_play.hpp"
#include "world/step.hpp"
#include "world/world.hpp"

// the motion each action plays, in scene 0x15. decomp2: futsalActionMotions
static constexpr std::int8_t action_motions[8] = {2, 0, 1, 2, 3, 4, 7, 8};
static constexpr int action_scene = 0x15;
// has the motion played to its end? decomp2: the ape's flag 0x2000
static bool motion_ended(const SoccerMan& man) {
    return man.mot_frames != 0 && man.mot_frame >= (man.mot_frames - 1) * 4;
}

// runs on at `vel`. decomp2: run_at
static void run_at(SoccerMan& man, Vec3 vel) {
    if (vel.x * vel.x + vel.z * vel.z < tiny) {
        man.vel.x = man.vel.z = 0;
        return;
    }
    steer(man, man.vel, {man.pos.x + vel.x, 0, man.pos.z + vel.z}, 0.11f, 1);
}

// a pad's man off the ball: straight at it when the stick points there, else 3 to that side of it
// decomp2: futsal_defend
void defend(World& world, SoccerMan& man) {
    Soccer& soccer = world.soccer;
    const SoccerPad& pad = pad_of(soccer, man);
    touch_ball(world, man);
    if (pad.tilt < tiny) {
        float speed = square_root(man.vel.x * man.vel.x + man.vel.z * man.vel.z);
        speed = speed > 0.01f ? (speed - 0.01f) / speed : 0.0f;
        man.vel.x *= speed;
        man.vel.z *= speed;
        return;
    }
    Vec3 dir = man.ball_vel;
    normalize(dir);
    if (dot(dir, pad.stick) > 0.98078525f) {
        run_at(man, man.ball_vel);
        return;
    }
    Vec3 vel;
    reach_ball_beside(soccer, man.pos, 0.11f, vel, man.dest, {3.0f * pad.stick.x, 0, 3.0f * pad.stick.z});
    run_at(man, vel);
}

// the keeper: to his place facing half way between the ball and the pitch; dives when he will be
// late for a shot. decomp2: futsal_keep_goal
void keep_goal(World& world, SoccerMan& man) {
    Soccer& soccer = world.soccer;
    const SoccerBall& ball = soccer.ball;
    touch_ball(world, man);
    man.steer_time = steer(man, man.vel, man.dest, 0.11f, 2);
    Vec3 dir = {ball.pos[ball.cur].x - man.pos.x, 0, ball.pos[ball.cur].z - man.pos.z};
    normalize(dir);
    turn(man, dir.x - soccer.state.side[man.team], dir.z);
    if (ball.goal && ball.cur > 4 && man.steer_time > ball.goal_frame - ball.cur) {
        Vec3 dive = {man.dest.x - man.pos.x, 0, man.dest.z - man.pos.z};
        normalize(dive);
        if (dive.x * man.face.cos - dive.z * man.face.sin > 0) {
            man.vel.x = 0.16f * dive.x;
            man.vel.z = 0.16f * dive.z;
            man.tackle = 32;
            sound_tackle(world, 0.1f);
            man.action = 5;
            man.action_sub = 3;
            man.mirror = dive.z * soccer.state.side[man.team] > 0;
            return;
        }
    }
    man.action = 5;
    if (man.action_sub == 1 && !motion_ended(man)) {
        man.action_sub = 1;
    } else {
        man.action_sub = man.steer_time > 0 ? 1 : 0;
    }
}

// decomp2: start_tackle
static void start_tackle(World& world, SoccerMan& man) {
    SoccerPad& pad = pad_of(world.soccer, man);
    touch_ball(world, man);
    man.vel.x = 0.24f * man.face.cos;
    man.vel.z = 0.24f * -man.face.sin;
    man.tackle = chara_of(world.soccer, man) == 2 ? 48 : 32;
    sound_tackle(world, 1.0f);
    pad.timer_a = pad.timer_b = 0;
    man.action = 4;
    man.action_sub = 0;
}

// every man's frame: on with a tackle, or what his role says. decomp2: futsal_run_players
void run_players(World& world) {
    Soccer& soccer = world.soccer;
    for (SoccerMan& man : soccer.men) {
        if (man.tackle > 0) {
            const float left = 1.0f - 1.0f / static_cast<float>(man.tackle);
            man.tackle -= 1;
            if (soccer.ball.kicker != man.index) {
                touch_ball(world, man);
            }
            if (in_motion(man, action_scene, 0)) {
                turn(man, -15.75f * soccer.state.side[man.team] - man.pos.x, -man.pos.z);
            } else if (man.role == SoccerRole::keeper) {
                turn(man, -soccer.state.side[man.team], 0);
            } else if (man.role == SoccerRole::pk_keep) {
                turn(man, -soccer.play.side, 0);
            } else if (man.vel.x * man.vel.x + man.vel.z * man.vel.z > 1e-5f) {
                turn(man, man.vel.x, man.vel.z);
            }
            man.vel.x *= left;
            man.vel.z *= left;
            continue;
        }
        switch (man.role) {
        case SoccerRole::dribble: dribble(world, man); break;
        case SoccerRole::pass: pass(world, man); break;
        case SoccerRole::passget: receive(world, man); break;
        case SoccerRole::shoot: shoot(world, man); break;
        case SoccerRole::base:
            touch_ball(world, man);
            man.steer_time = steer(man, man.vel, man.dest, 0.11f, 0);
            break;
        case SoccerRole::path:
            touch_ball(world, man);
            man.steer_time = steer(man, man.vel, man.dest, 0.11f, 0);
            if (man.steer_time == 0) {
                man.pos.y = man.dest.y;
            } else {
                man.pos.y += (man.dest.y - man.pos.y) / static_cast<float>(man.steer_time);
            }
            break;
        case SoccerRole::keeper: keep_goal(world, man); break;
        case SoccerRole::defense: defend(world, man); break;
        case SoccerRole::tackle: start_tackle(world, man); break;
        case SoccerRole::pk_keep: pk_keep(world, man); break;
        case SoccerRole::pk_kick: pk_kick(world, man); break;
        default: {
            man.vel.x = man.vel.z = 0;
            const Vec3 ball = soccer.ball.pos[soccer.ball.cur];
            turn(man, ball.x - man.pos.x, ball.z - man.pos.z);
            break;
        }
        }
    }
}

// what every frame starts with. decomp2: futsal_start_frame
void start_frame(Soccer& soccer) {
    soccer.kick.active = 0;
    for (SoccerMan& man : soccer.men) {
        man.action = -1;
        man.action_frame = 0xFF;
        man.dribble = 0;
    }
    soccer.match.replay = 0;
    soccer.match.replay_freeze = 0;
}

// does the kick the men asked for: the ball's new path, and how long the kicker is busy with it
// decomp2: futsal_do_kick
void do_kick(World& world) {
    Soccer& soccer = world.soccer;
    SoccerKick& kick = soccer.kick;
    SoccerState& state = soccer.state;
    if (!kick.active) {
        return;
    }
    clear_ball_sounds(soccer);
    soccer.ball.kicker = kick.player;
    // the replay starts from the scorer's kick (the view records the play)
    if (state.state == SoccerStage::game && state.goal_timer == 0) {
        const int team = (kick.player / soccer_side) & 1;
        state.kick_frame[team] = soccer.match.frame;
        state.kick_man[team] = kick.player;
    }
    soccer.ball.kick_kind = static_cast<std::int8_t>(kick.kind);
    switch (kick.kind) {
    case 0:
    case 6:
        kick_to(world, kick.from, kick.to, kick.height, kick.frames, kick.gravity);
        state.field = SoccerField::dribble;
        break;
    case 2:
        kick_to(world, kick.from, kick.to, kick.height, kick.frames, kick.gravity);
        state.field = state.field == SoccerField::pass ? SoccerField::passget : SoccerField::loose;
        break;
    case 7:
        ball_at(soccer, kick.from);
        state.field = SoccerField::dribble;
        break;
    case 1:
    case 3:
    case 4: { // by velocity: at most up to 0.75
        const float gravity = kick.gravity;
        float speed = square_root(kick.to.x * kick.to.x + kick.to.z * kick.to.z);
        if (speed < 0.1f) {
            speed = 0.1f;
        }
        if (kick.from.y > 0.75f) {
            kick.to.y = 0.75f - kick.from.y;
        } else {
            const float vy = square_root(2.0f * gravity * (0.75f - kick.from.y));
            if (kick.to.y > vy) {
                kick.to.y = vy;
            }
        }
        const float vy = 2.0f * (1.7777778f * (0.5f * gravity) - gravity * (kick.from.y - 0.25f));
        if (vy < 0 || -square_root(vy) > kick.to.y) {
            kick.to.y = vy;
        }
        kick_ball(world, speed, kick.to.y < 0 ? -kick.to.y : kick.to.y, {kick.to.x, 0, kick.to.z}, kick.from, gravity);
        state.field = SoccerField::loose;
        break;
    }
    case 5:
        kick_to(world, kick.from, kick.to, kick.height, kick.frames, kick.gravity);
        break;
    default:
        kick_to(world, kick.from, kick.to, kick.height, kick.frames, kick.gravity);
        state.field = SoccerField::loose;
        break;
    }
    SoccerMan& kicker = soccer.men[kick.player];
    SoccerMan& target = soccer.men[kick.target];
    switch (kick.kind) {
    case 0:
        state.dribble = 1;
        target.tackle = 0;
        break;
    case 1:
        if (kicker.tackle == 0) {
            kicker.vel.x = kicker.vel.z = 0;
        }
        kicker.tackle = static_cast<std::int8_t>(kicker.tackle + 4);
        if (state.dribble) {
            target.vel.x = target.vel.z = 0;
            target.tackle = 24;
        }
        state.dribble = 0;
        break;
    case 2:
    case 3:
        state.dribble = 0;
        target.tackle = 12;
        break;
    case 4:
        state.dribble = 0;
        target.tackle = 30;
        break;
    case 5:
        state.dribble = 0;
        target.tackle = 60;
        break;
    case 6:
        state.dribble = 1;
        target.tackle = 8;
        target.vel.x = target.vel.z = 0;
        break;
    default:
        break;
    }
    state.turned = 0;
}

// keeps the men a unit apart by changing their velocities, up to 10 passes. A tackler gives way
// little, the man with the ball not at all. decomp2: futsal_part_players
void part_players(Soccer& soccer) {
    const SoccerState& state = soccer.state;
    const bool playing = state.state == SoccerStage::game || state.state == SoccerStage::pk;
    bool moved = true;
    for (int pass_no = 0; moved && pass_no < 10; ++pass_no) {
        moved = false;
        for (int i = 0; i < soccer_men - 1; ++i) {
            SoccerMan& a = soccer.men[i];
            for (int j = i + 1; j < soccer_men; ++j) {
                SoccerMan& b = soccer.men[j];
                const float ax = a.pos.x + a.vel.x, az = a.pos.z + a.vel.z;
                const float bx = b.pos.x + b.vel.x, bz = b.pos.z + b.vel.z;
                const float dx = bx - ax, dz = bz - az;
                float dist_sq = dx * dx + dz * dz;
                if (dist_sq >= 1.0f) {
                    continue;
                }
                float share_a = 0.5f, share_b = 0.5f;
                if (!playing) {
                    if (a.mark != -1) {
                        share_a = 0.2f;
                        share_b = 0.8f;
                    } else if (b.mark != -1) {
                        share_a = 0.8f;
                        share_b = 0.2f;
                    }
                } else if (a.role == SoccerRole::tackle) {
                    if (b.role != SoccerRole::tackle) {
                        const bool big = chara_of(soccer, a) == 3;
                        share_a = big ? 0.0f : 0.8f;
                        share_b = big ? 1.0f : 0.2f;
                    }
                } else if (b.role == SoccerRole::tackle) {
                    const bool big = chara_of(soccer, b) == 3;
                    share_a = big ? 1.0f : 0.2f;
                    share_b = big ? 0.0f : 0.8f;
                } else if (state.dribble) {
                    if (a.index == state.ball_player) {
                        share_a = 0.0f;
                        share_b = 1.0f;
                    } else if (b.index == state.ball_player) {
                        share_a = 1.0f;
                        share_b = 0.0f;
                    }
                }
                dist_sq = 1.005f * inverse_root(dist_sq) - 1.0f;
                a.vel.x = ax - share_a * (dx * dist_sq) - a.pos.x;
                a.vel.z = az - share_a * (dz * dist_sq) - a.pos.z;
                b.vel.x = bx + share_b * (dx * dist_sq) - b.pos.x;
                b.vel.z = bz + share_b * (dz * dist_sq) - b.pos.z;
                moved = true;
            }
        }
    }
}

// moves the men by their velocities, rolls their balls, keeps them inside the boards
// decomp2: move_players
void move_players(Soccer& soccer) {
    const Vec3 up = {0, 1, 0};
    for (SoccerMan& man : soccer.men) {
        const Vec3 old = man.pos;
        man.pos.x += man.vel.x;
        man.pos.z += man.vel.z;
        man.ball_spin = roll_spin(0.5f, man.vel, up);
        man.ball_rot = quat_times(man.ball_spin, man.ball_rot);
        if (man.role != SoccerRole::path) {
            soccer_blocked(man.pos, old, 0.5f);
        }
    }
}

bool in_motion(const SoccerMan& man, int scene, int state) {
    return man.mot_scene == scene && man.mot_state == state;
}

static void play_motion(SoccerMan& man, int scene, int state, int sub) {
    if (man.mot_scene != scene || man.mot_state != state || man.mot_sub != sub) {
        man.mot_scene = static_cast<std::int8_t>(scene);
        man.mot_state = static_cast<std::int8_t>(state);
        man.mot_sub = static_cast<std::int8_t>(sub);
        man.mot_frame = 0;
    }
}

// the length of the motion a man shows now
static void note_frames(const Soccer& soccer, SoccerMan& man, const SoccerMotions& motions) {
    const int frames = soccer_motion_frames(motions, chara_of(soccer, man), man.mot_scene, man.mot_state, man.mot_sub);
    man.mot_frames = static_cast<std::uint8_t>(frames > 63 ? 63 : frames);
}

// the motion each man shows, as the ape would pick it: an action's, or running by his speed
// decomp2: futsal_ape_motion
void run_motions(Soccer& soccer, const SoccerMotions& motions) {
    for (SoccerMan& man : soccer.men) {
        const std::uint8_t before = man.mot_frame;
        const int scene = man.mot_scene, state = man.mot_state;
        const bool ended = motion_ended(man);
        if (man.action == 6 || man.action == 7) {
            play_motion(man, 0, action_motions[man.action], man.action_sub);
        } else if (man.action > 0) {
            play_motion(man, action_scene, action_motions[man.action], man.action_sub);
            if (man.action_frame != 0xFF) {
                man.mot_frame = man.action_frame;
                note_frames(soccer, man, motions);
                continue;
            }
        } else {
            const bool tackling = scene == action_scene && state == 4 && man.tackle > 0;
            const bool acting = scene == action_scene && state >= 0 && state <= 3;
            if (!tackling && (!acting || ended)) {
                const float speed = square_root(sum_of_squares(man.vel));
                int level = 10;
                static constexpr float steps[10] = {0.011f, 0.022f, 0.033f, 0.044f, 0.055f,
                                                    0.066f, 0.077f, 0.088f, 0.099f, 0.10999988f};
                while (level > 0 && !(speed > steps[level - 1])) {
                    level -= 1;
                }
                if (level == 0) {
                    play_motion(man, 0, 1, 0);
                    man.mirror = 0;
                } else if (man.dribble) {
                    play_motion(man, action_scene, 0x69, level);
                } else {
                    play_motion(man, 0, 2, level);
                }
            }
        }
        if (man.mot_scene == scene && man.mot_state == state && before < 0xFF - 4) {
            man.mot_frame = static_cast<std::uint8_t>(before + 4);
        }
        note_frames(soccer, man, motions);
    }
}

// a party slot to draw a man's ball as: the person's own, or a slot nobody is in
static int ball_owner_slot(const World& world, const SoccerMan& man, int index) {
    if (man.person >= 0) {
        return man.person;
    }
    for (int k = man.team; k < max_players; k += 2) {
        if (!world.players[k].here) {
            return k;
        }
    }
    return index % max_players;
}

// the men as balls with monkeys in, for the view: man n is World::balls[n]
void show_men(World& world, const Stage& stage) {
    for (int m = 0; m < soccer_men; ++m) {
        const SoccerMan& man = world.soccer.men[m];
        Ball& ball = world.balls[m];
        if (!ball.used) {
            ball = {};
            ball.used = 1;
            ball.state = BallState::play;
            ball.spin = {0, 0, 0, 1};
            ball.monkey = {0, 0, 0, 1};
            ball.transform = translation(man.pos);
        }
        ball.player = static_cast<std::uint8_t>(ball_owner_slot(world, man, m));
        ball.prev_pos = ball.pos;
        ball.prev_transform = ball.transform;
        ball.pos = man.pos;
        ball.vel = man.vel;
        ball.on_ground = 1;
        ball.spin = man.ball_spin;
        ball.transform = to_mtx(man.ball_rot);
        ball.transform.m[0][3] = man.pos.x;
        ball.transform.m[1][3] = man.pos.y;
        ball.transform.m[2][3] = man.pos.z;
        ball.heading = arc_tangent(man.face.sin, man.face.cos);
        ball.steps += 1;
        step_monkey(world, stage, ball);
    }
}
