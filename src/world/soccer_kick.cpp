// Monkey Soccer's kicks: the pass (to the middle, along a corner, to a team-mate, through), taking a
// pass, and the shot at a corner of the goal. decomp2: mini_futsal.c part 3 (futsal_pass ..
// futsal_aim_corner)
#include "math/trig.hpp"
#include "world/soccer.hpp"
#include "world/soccer_play.hpp"
#include "world/world.hpp"

static float absolute(float x) {
    return x < 0 ? -x : x;
}

// mathutil_vec_dot_normalized_safe
static float dot_units(Vec3 a, Vec3 b) {
    const float la = sum_of_squares(a), lb = sum_of_squares(b);
    if (la < tiny || lb < tiny) {
        return 0;
    }
    return dot(a, b) * inverse_root(la) * inverse_root(lb);
}

// the foot of a point on the segment a-b, if it falls on it. decomp2: fn_1_10EA30
static bool foot_on(Vec3 p, Vec3 a, Vec3 b, Vec3& out) {
    const float ex = b.x - a.x, ez = b.z - a.z;
    if (absolute(ex) < tiny && absolute(ez) < tiny) {
        return false;
    }
    const float along = ex * (p.x - a.x) + ez * (p.z - a.z);
    const float len2 = ex * ex + ez * ez;
    if (along < 0 || along > len2) {
        return false;
    }
    const float t = along / len2;
    out.x = a.x + ex * t;
    out.z = a.z + ez * t;
    return true;
}

// picks the team-mate to pass to along `dir`; returns the cosine of the angle to him. Within 22.5
// degrees it goes by distance: the far one, in his own half the near one. decomp2: futsal_pick_receiver
static float pick_receiver(Soccer& soccer, const SoccerMan& man, Vec3 dir) {
    SoccerState& state = soccer.state;
    float best = -1.0f, min_dist, max_dist, best_dist;
    bool far;
    if (absolute(man.pos.x) < 5.25f) {
        min_dist = 3.0f;
        max_dist = 16.5f;
        far = true;
        best_dist = 1e10f;
    } else if (man.pos.x * state.side[man.team] > 0) {
        min_dist = 3.0f;
        max_dist = 19.800001f;
        far = true;
        best_dist = 1e10f;
    } else {
        min_dist = 2.0f;
        max_dist = 13.2f;
        far = false;
        best_dist = 0.0f;
    }
    min_dist *= min_dist;
    max_dist *= max_dist;
    for (int i = 0; i < soccer_side; ++i) {
        const SoccerMan& mate = soccer.men[man.team * soccer_side + i];
        if (mate.index == man.index) {
            continue;
        }
        Vec3 d = {mate.pos.x - man.pos.x, 0, mate.pos.z - man.pos.z};
        const float dist_sq = d.x * d.x + d.z * d.z;
        if (dist_sq < min_dist || dist_sq > max_dist) {
            continue;
        }
        const float inv = inverse_root(dist_sq);
        d.x *= inv;
        d.z *= inv;
        const float along = dot(d, dir);
        bool take = false;
        if (along > 0.9238795f) {
            take = best <= 0.9238795f || (!far && best_dist > dist_sq) || (far && best_dist < dist_sq);
        } else {
            take = along > best;
        }
        if (take) {
            best_dist = dist_sq;
            best = along;
            state.receiver = mate.index;
        }
    }
    state.passer = man.index;
    return best;
}

// decomp2: futsal_aim_receiver
static Vec3 aim_receiver(const Soccer& soccer, Vec3 pos) {
    const SoccerMan& receiver = soccer.men[soccer.state.receiver];
    Vec3 dir = {receiver.pos.x - pos.x, 0, receiver.pos.z - pos.z};
    normalize(dir);
    return dir;
}

// does a pass along `dir` go to the middle in front of the goal (within 22.5 degrees)? Then the
// nearest team-mate there gets it. decomp2: futsal_aim_middle
static bool aim_middle(Soccer& soccer, const SoccerMan& man, Vec3 pos, Vec3 dir, float& dist) {
    SoccerState& state = soccer.state;
    const Vec3 to = {11.25f * -state.side[man.team], 0, 0};
    const float dx = to.x - pos.x, dz = to.z - pos.z;
    const float dist_sq = dx * dx + dz * dz;
    dist = square_root(dist_sq);
    const float inv = dist > 0 ? 1.0f / dist : 0.0f;
    const Vec3 to_dir = {dx * inv, 0, dz * inv};
    if (!(dist_sq < 316.125f && dot(to_dir, dir) > 0.9238795f)) {
        return false;
    }
    float min = 1e8f;
    int best = man.team * soccer_side;
    for (int i = 0; i < soccer_side - 1; ++i) {
        const SoccerMan& mate = soccer.men[man.team * soccer_side + i];
        if (mate.index == man.index) {
            continue;
        }
        const float d = sum_of_squares(to.x - mate.pos.x, to.z - mate.pos.z);
        if (d < min) {
            min = d;
            best = mate.index;
        }
    }
    state.passer = man.index;
    state.receiver = static_cast<std::int8_t>(best);
    state.pass_to = to;
    state.pass_frames = static_cast<std::int16_t>(to_int(1.0f + square_root(min) / 0.11f));
    return true;
}

// is he in a corner of the pitch and passing into it? decomp2: futsal_aim_corner
static bool aim_corner(const SoccerMan& man, Vec3 pos, Vec3 dir) {
    if (absolute(man.pos.z) < 6.0f || absolute(man.pos.x) < 10.0f) {
        return false;
    }
    const Vec3 d = {(pos.x > 0 ? 15.75f : -15.75f) - man.pos.x, 0, (pos.z > 0 ? 8.25f : -8.25f) - man.pos.z};
    return dot_units(dir, d) >= 0.976296f;
}

// the frames of a pass by how far it goes: too slow or too fast picks the soft or hard kick
static int pass_kick(float dist, float& frames) {
    const float ratio = dist / frames;
    if (ratio < 0.15f) {
        frames = 6.6666665f * dist;
        return 0;
    }
    if (ratio > 0.3f) {
        frames = 3.3333333f * dist;
        return 2;
    }
    return 1;
}

// the man passing: runs to the ball and passes where the stick points: to the middle in front of
// the goal, along the corner, to the team-mate nearest that way, or just ahead. decomp2: futsal_pass
void pass(World& world, SoccerMan& man) {
    Soccer& soccer = world.soccer;
    SoccerState& state = soccer.state;
    SoccerPad& pad = pad_of(soccer, man);
    const Vec3 ball = soccer.ball.pos[soccer.ball.cur];
    Vec3 dir;
    if (pad.tilt <= tiny) {
        dir = {ball.x - man.pos.x, 0, ball.z - man.pos.z};
        normalize(dir);
    } else if (dir_at_wall(soccer, pad.stick, pad.dir)) {
        dir = pad.dir;
    } else {
        dir = pad.stick;
    }
    Vec3 to_ball;
    bool there;
    if (!state.turned) {
        turn(man, dir.x, dir.z);
        there = run_to_ball(soccer, man, 1.0f, to_ball, dir);
        normalize(dir);
    } else {
        dir = state.turn_stick;
        turn(man, dir.x, dir.z);
        to_ball = ball - man.pos;
        there = true;
        const float back = 0.67499995f;
        reach_ball_beside(soccer, man.pos, 0.11f, man.vel, man.dest, {-dir.x * back, 0, -dir.z * back});
    }
    bool flicked = false;
    const bool near = sum_of_squares(to_ball) < 0.5625f;
    int sub = 1;
    if (near && there) {
        Vec3 at;
        dribble_pos(soccer, at, man, false);
        float dist;
        if (aim_middle(soccer, man, at, dir, dist)) {
            float frames = static_cast<float>(state.pass_frames);
            sub = pass_kick(dist, frames);
            state.pass_frames = static_cast<std::int16_t>(to_int(frames));
            sound_pass(world, 1.0f);
            request_kick(world, man.index, man.index, 2, at, state.pass_to, 0.75f, state.pass_frames, soccer_gravity);
        } else if (aim_corner(man, at, dir)) {
            const Vec3 to = {at.x + dir.x * 3.0f, 0, at.z + dir.z * 3.0f};
            request_kick(world, man.index, man.index, 2, at, to, 0.75f, 4, soccer_gravity);
            sub = 2;
            sound_pass(world, 1.0f);
        } else {
            bool passed = false;
            if (pick_receiver(soccer, man, dir) > 0.5f) {
                dir = aim_receiver(soccer, at);
                const Vec3 to = {at.x + 100.0f * dir.x, 0, at.z + 100.0f * dir.z};
                const SoccerMan& receiver = soccer.men[state.receiver];
                Vec3 foot{};
                const Vec3 back_of_box = {3.0f * -state.side[man.team] - man.pos.x, 0, -man.pos.z};
                // to his foot on the line, unless it is a pass back from the middle
                if (foot_on(receiver.pos, at, to, foot) &&
                    !(absolute(man.pos.x) < 5.25f && state.front[1 - man.team] * state.side[man.team] > -7.875f &&
                      dot_units({dir.x, 0, dir.z}, back_of_box) > 0.70710677f)) {
                    foot.y = 0;
                    Vec3 d = foot - at;
                    float len = sum_of_squares(d);
                    if (len < tiny) {
                        d = {1, 0, 0};
                        len = 0;
                    } else {
                        len = square_root(len);
                        d = d * (1.0f / len);
                    }
                    soccer_walls(foot, 0.75f, d, len, 0.0f, false, false, false);
                    const float dist2 = square_root(sum_of_squares(at.x - foot.x, at.z - foot.z));
                    float frames = 9.090909f * square_root(sum_of_squares(receiver.pos.x - foot.x, receiver.pos.z - foot.z));
                    sub = pass_kick(dist2, frames);
                    state.pass_to = foot;
                    state.pass_frames = static_cast<std::int16_t>(to_int(frames - tiny) + 1);
                    request_kick(world, man.index, man.index, 2, at, foot, 0.75f, state.pass_frames, soccer_gravity);
                    sound_pass(world, 1.0f);
                    passed = true;
                }
            }
            if (!passed) {
                // just ahead: harder up the pitch
                float speed = 0.6f;
                if (absolute(at.x) > 5.25f) {
                    if (at.x * state.side[man.team] > 0) {
                        speed = 0.75f;
                        sub = 2;
                    } else {
                        speed = 0.5f;
                        sub = 0;
                    }
                }
                const Vec3 vel = {dir.x * speed, square_root(soccer_gravity), dir.z * speed};
                request_kick(world, man.index, man.index, 3, at, vel, 0.75f, 1, soccer_gravity);
                sound_pass(world, 1.0f);
            }
        }
        man.vel.x = 0.13f * dir.x;
        man.vel.z = 0.13f * dir.z;
        pad.timer_b = 0;
    } else if (near && wall_behind(soccer, pad.stick)) {
        flick_ball(world, man, pad.stick);
        pad.timer_b = 10;
        flicked = true;
    }
    if (!flicked && (man.kick_time <= 12 || near)) {
        man.action = 2;
        man.action_sub = static_cast<std::int8_t>(sub);
        man.action_frame = static_cast<std::uint8_t>(near ? 12 * 4 : (12 - man.kick_time) * 4);
    }
}

// the man a pass goes to: where it comes down, or behind the ball as the stick points, and traps it
// decomp2: futsal_receive
void receive(World& world, SoccerMan& man) {
    Soccer& soccer = world.soccer;
    SoccerState& state = soccer.state;
    const SoccerPad& pad = pad_of(soccer, man);
    Vec3 vel;
    if (pad.tilt < tiny) {
        vel = {man.ball_vel.x, 0, man.ball_vel.z};
    } else {
        Vec3 dest;
        reach_ball_beside(soccer, man.pos, 0.11f, vel, dest, {0.75f * -pad.stick.x, 0, 0.75f * -pad.stick.z});
    }
    const float along = pad.tilt <= tiny ? -1.0f : dot_units(vel, pad.stick);
    if (along < 0.9238795f) {
        float x = 0, z = 0;
        if (pad.tilt > tiny && along > -0.9238795f) {
            x = 0.625f * pad.stick.x;
            z = 0.625f * pad.stick.z;
        }
        vel = {state.pass_to.x - x - man.pos.x, 0, state.pass_to.z - z - man.pos.z};
        float dist_sq = vel.x * vel.x + vel.z * vel.z;
        if (dist_sq > 0.0121f) {
            dist_sq = 0.11f * inverse_root(dist_sq);
            vel.x *= dist_sq;
            vel.z *= dist_sq;
            turn(man, vel.x, vel.z);
        } else if (dist_sq < 0.0001f) {
            vel.x = vel.z = 0;
            turn(man, man.ball_vel.x, man.ball_vel.z);
        } else {
            turn(man, vel.x, vel.z);
        }
    } else {
        turn(man, vel.x, vel.z);
    }
    const Vec3 d = soccer.ball.pos[soccer.ball.cur] - man.pos;
    man.vel.x = vel.x;
    man.vel.z = vel.z;
    if (sum_of_squares(d) >= 0.5625f) {
        return;
    }
    Vec3 at;
    dribble_pos(soccer, at, man, false);
    if (at.y > 0.4722222f) {
        at.y = 0.4722222f;
    }
    Vec3 dir = {at.x - man.pos.x, 0, at.z - man.pos.z};
    normalize(dir);
    const Vec3 to = {at.x + 0.1f * dir.x, 0.75f, at.z + 0.1f * dir.z};
    request_kick(world, man.index, man.index, 0, at, to, 0.375f, 12, soccer_gravity);
    sound_touch(world, 0.6f);
    state.field = SoccerField::dribble;
}

// the man shooting: runs to the ball and shoots at a corner of the goal. decomp2: futsal_shoot
void shoot(World& world, SoccerMan& man) {
    Soccer& soccer = world.soccer;
    const SoccerState& state = soccer.state;
    SoccerPad& pad = pad_of(soccer, man);
    const SoccerBall& b = soccer.ball;
    const Vec3 ball = b.pos[b.cur];
    float goal_x = 15.5f * -state.side[man.team];
    const float right = 1.725f, left = -1.725f;
    float goal_z;
    if (absolute(goal_x - ball.x) < 0.41421357f * absolute(ball.z)) {
        goal_z = ball.z < 0 ? left : right;
    } else if (pad.stick.z < -0.38268343f) {
        goal_z = left;
    } else if (pad.stick.z > 0.38268343f) {
        goal_z = right;
    } else if (ball.z < -1.0f) {
        goal_z = left;
    } else if (ball.x > 1.0f) { // the original tests x here
        goal_z = right;
    } else {
        goal_z = 2.0f * pad.stick.z;
    }
    Vec3 dir;
    dir.y = 0;
    dir.z = goal_z - ball.z;
    if (goal_z * ball.z < 0 || absolute(ball.z) < 2.0f) {
        goal_x = 16.0f * -state.side[man.team];
    }
    dir.x = goal_x - ball.x;
    Vec3 aim = dir;
    normalize(dir);
    const bool playing = in_motion(man, 0x15, 2);
    if (playing && man.action_sub != 2) {
        if (man.action_sub == 1) {
            turn(man, -dir.x, -dir.z);
        } else {
            Vec3 back = {-(ball.x - b.pos[b.prev].x), 0, -(ball.z - b.pos[b.prev].z)};
            normalize(back);
            turn(man, back.x, back.z);
        }
    } else {
        turn(man, man.vel.x, man.vel.z);
    }
    Vec3 to_ball = {ball.x - 0.75f * dir.x, 0.5f, ball.z - 0.75f * dir.z};
    bool there, stuck;
    if (in_wall(to_ball)) {
        dir = {ball.x - man.pos.x, 0, ball.z - man.pos.z};
        run_to_ball(soccer, man, 1.0f, to_ball, dir);
        normalize(dir);
        there = false;
        stuck = true;
    } else {
        there = run_to_ball(soccer, man, 1.0f, to_ball, dir);
        stuck = false;
    }
    to_ball = ball - (man.pos + man.vel);
    bool kicked = false;
    if (sum_of_squares(to_ball) < 0.5625f) {
        normalize(aim);
        if (there) {
            Vec3 at;
            dribble_pos(soccer, at, man, false);
            dir.x = goal_x - at.x;
            dir.z = goal_z - at.z;
            normalize(dir);
            const Vec3 vel = {0.65f * dir.x, square_root(soccer_gravity), 0.65f * dir.z};
            request_kick(world, man.index, man.index, 4, at, vel, 0.75f, 1, soccer_gravity);
            man.vel.x = 0.15f * man.face.cos;
            man.vel.z = 0.15f * -man.face.sin;
            sound_shot(world, 1.0f);
            kicked = true;
            pad.timer_a = 0;
        } else if (wall_behind(soccer, aim)) {
            flick_ball(world, man, aim);
            pad.timer_a = 10;
        }
    }
    if (stuck || !(man.kick_time <= 12 || kicked)) {
        return;
    }
    const float ahead = dir.x * man.face.cos - dir.z * man.face.sin;
    const bool mirrored = man.face.cos * dir.z - man.face.sin * dir.x < 0;
    if (playing) {
        man.action = 3;
    } else if (!state.dribble) {
        man.action = 3;
        if (ahead < -0.33333334f) {
            man.action_sub = 1;
        } else if (ahead < 0.33333334f) {
            man.action_sub = 0;
            man.mirror = mirrored;
        } else {
            man.action_sub = 2;
        }
    } else {
        if (ahead < 0) {
            man.action = 3;
            man.action_sub = 0;
        } else {
            man.action = 1;
            man.action_sub = 2;
        }
        man.mirror = mirrored;
    }
    man.action_frame = static_cast<std::uint8_t>(kicked ? 12 * 4 : (12 - man.kick_time) * 4);
}
