// Monkey Soccer's men running: to the ball from the side they want to kick it to, steering with
// their speed and turn, touching the ball, and the dribble.
// decomp2: mini_futsal.c part 3 (futsal_run_to_ball .. futsal_dribble), futsal_turn
#include "math/trig.hpp"
#include "world/soccer.hpp"
#include "world/soccer_play.hpp"
#include "world/world.hpp"

// mathutil_vec_dot_normalized_safe
static float dot_units(Vec3 a, Vec3 b) {
    const float la = sum_of_squares(a), lb = sum_of_squares(b);
    if (la < tiny || lb < tiny) {
        return 0;
    }
    return dot(a, b) * inverse_root(la) * inverse_root(lb);
}

// turned about y by sin, cos (mathutil_mtxA_rotate_y_sin_cos and tf_vec)
static Vec3 turned_y(Vec3 v, float s, float c) {
    return {c * v.x + s * v.z, v.y, -s * v.x + c * v.z};
}

// sends a man to the ball so he comes to it along `dir`; if the ball is in his way there, round it
// by the nearer side. True: he is there next frame. `to_ball`: from him to the ball
// decomp2: futsal_run_to_ball
bool run_to_ball(Soccer& soccer, SoccerMan& man, float speed, Vec3& to_ball, Vec3 dir) {
    normalize(dir);
    const Vec3 ofs = {0.625f * -dir.x, 0, 0.625f * -dir.z};
    int time = reach_ball_beside(soccer, man.pos, 0.1f * speed, man.vel, man.dest, ofs);
    float x = man.dest.x, z = man.dest.z;
    int i = 1;
    for (; i <= 8; ++i) {
        x -= man.vel.x;
        z -= man.vel.z;
        const Vec3 ball = ball_in(soccer, static_cast<float>(time - i));
        if (sum_of_squares(ball.x - x, ball.z - z) < 0.25f) {
            break;
        }
    }
    if (i != 9) {
        const Vec3 side = {0.75f * -dir.x, 0, 0.75f * -dir.z};
        const Vec3 side_a = turned_y(side, 1.0f, 0.0f);
        const Vec3 side_b = turned_y(side, -1.0f, 0.0f);
        Vec3 vel_a, vel_b, dest_a, dest_b;
        const int time_a = reach_ball_beside(soccer, man.pos, 0.1f * speed, vel_a, dest_a, side_a);
        const int time_b = reach_ball_beside(soccer, man.pos, 0.1f * speed, vel_b, dest_b, side_b);
        const bool a = time_a < time_b;
        Vec3 vel = a ? vel_a : vel_b;
        Vec3 dest = a ? dest_a : dest_b;
        if (dot_units(vel, man.vel) > 0) {
            time = a ? time_a : time_b;
            man.vel = vel;
            man.dest = dest;
            time += reach_ball_beside(soccer, dest, 0.1f * speed, vel, dest, ofs);
        }
    }
    man.kick_time = static_cast<std::int16_t>(time);
    to_ball = soccer.ball.pos[soccer.ball.cur] - man.pos;
    return time <= 1;
}

// a man's velocity for the next frame on the way to `target`: he gains or loses 0.01 a frame up to
// `max_speed`. mode 0: to stop there; 1: run through; 2: as 0 without turning him. Sets `move`;
// returns the frames it will take. decomp2: futsal_steer
int steer(SoccerMan& man, Vec3& vel, Vec3 target, float max_speed, std::uint8_t mode) {
    const bool stops = mode == 0 || mode == 2;
    float dx = target.x - man.pos.x, dz = target.z - man.pos.z;
    float dist_sq = dx * dx + dz * dz;
    float speed_sq = man.vel.x * man.vel.x + man.vel.z * man.vel.z;
    if (stops && dist_sq <= 0.012100119f && speed_sq <= 0.00010011921f) {
        vel.x = vel.z = 0;
        man.move = SoccerMove::stop;
        if (mode != 2) {
            turn(man, man.dir.cos, -man.dir.sin);
        }
        return 0;
    }
    if (dist_sq < tiny) {
        dx = 0.0001f;
        dist_sq = dx * dx;
    }
    const float dist = square_root(dist_sq);
    const Vec3 dir = {dx / dist, 0, dz / dist};
    float speed, inv_speed;
    Vec3 vel_dir;
    if (speed_sq < tiny) {
        speed = 0.0001f;
        inv_speed = 10000.0f;
        vel_dir = {1, 0, 0};
    } else {
        speed = square_root(speed_sq);
        inv_speed = 1.0f / speed;
        vel_dir = {man.vel.x * inv_speed, 0, man.vel.z * inv_speed};
    }
    float d, t;
    if (dot(dir, vel_dir) < 0.9961947f) {
        // turning: push sideways at least 0.01
        Vec3 acc = {dx - man.vel.x, 0, dz - man.vel.z};
        float ax = acc.x < 0 ? -acc.x : acc.x, az = acc.z < 0 ? -acc.z : acc.z;
        if (ax < az) {
            if (ax < 0.01f) {
                az = square_root(0.0001f - ax * ax);
                acc.z = acc.z > 0 ? az : -az;
            }
        } else if (az < 0.01f) {
            ax = square_root(0.0001f - az * az);
            acc.x = acc.x > 0 ? ax : -ax;
        }
        normalize(acc);
        if (stops) {
            t = 100.0f * speed;
            d = speed * t + 0.005f * t * t;
            if (d > dist) {
                acc = {-man.vel.x, 0, -man.vel.z};
                normalize(acc);
            }
        }
        vel = {man.vel.x + acc.x * 0.01f, 0, man.vel.z + acc.z * 0.01f};
        d = vel.x * vel.x + vel.z * vel.z;
        if (d > max_speed * max_speed) {
            d = max_speed * inverse_root(d);
            vel.x *= d;
            vel.z *= d;
        }
        man.move = SoccerMove::dirchg;
        if (mode != 2) {
            turn(man, dir.x, dir.z);
        }
    } else {
        man.vel.x = speed * dir.x;
        man.vel.z = speed * dir.z;
        if (stops) {
            t = 1.0f + 100.0f * speed;
            d = speed * t + 0.005f * t * t;
            if (d > dist) {
                vel.x = man.vel.x - 0.01f * dir.x;
                vel.z = man.vel.z - 0.01f * dir.z;
                man.move = SoccerMove::tostop;
                if (mode != 2) {
                    turn(man, man.dir.cos, -man.dir.sin);
                }
                return static_cast<int>(t) - 1;
            }
            d += 0.01f + speed;
            if (d > dist) {
                vel.x = man.vel.x;
                vel.z = man.vel.z;
                man.move = SoccerMove::spd;
                if (mode != 2) {
                    turn(man, man.dir.cos, -man.dir.sin);
                }
                return static_cast<int>(t);
            }
        }
        vel = {man.vel.x + 0.01f * dir.x, 0, man.vel.z + 0.01f * dir.z};
        d = vel.x * vel.x + vel.z * vel.z;
        if (d > max_speed * max_speed) {
            d = max_speed * inverse_root(d);
            vel.x *= d;
            vel.z *= d;
        }
        man.move = SoccerMove::acc;
    }
    // how long: up to full speed, on, and down again
    if (stops) {
        t = 11.0f;
        d = 0.11f * t + 0.005f * t * t;
    } else {
        t = 0;
        d = 0;
    }
    const float t2 = 100.0f * (0.11f - speed);
    const float d2 = (0.11f - speed) * t2 + 0.005f * t2 * t2;
    if (stops && d + d2 > dist) {
        float v = 0.11f;
        d = d + d2 - v;
        int n = static_cast<int>(t + t2 - 1.0f);
        for (; n > 0; --n) {
            if (d < dist) {
                break;
            }
            v -= 0.01f;
            d -= 2.0f * v;
        }
        if (mode != 2) {
            turn(man, man.dir.cos, -man.dir.sin);
        }
        return n;
    }
    if (mode != 2) {
        turn(man, dir.x, dir.z);
    }
    return static_cast<int>(t + t2 + inv_speed * (dist - d - d2));
}

// when two moving balls first touch, 0..1 of the frame. decomp2: fn_1_10E0D8 (bil_sweep_spheres)
static bool sweep_spheres(Vec3 p0, Vec3 p1, float r0, Vec3 q0, Vec3 q1, float r1, float& t) {
    t = 100.0f;
    const Vec3 d = p0 - q0;
    const Vec3 v = (p1 - q1) - d;
    const float a = dot(v, v);
    if (a < tiny) {
        return false;
    }
    const float r = r0 + r1;
    const float b = dot(d, v);
    const float c = dot(d, d) - r * r;
    const float disc = b * b - a * c;
    if (disc < 0) {
        return false;
    }
    if (c <= 0) {
        t = 0;
        return true;
    }
    if (!(c + (b + (a + b)) <= 0)) {
        if (b >= 0 || -b >= a) {
            return false;
        }
    }
    t = -(b + square_root(disc)) / a;
    return true;
}

// a man touching the ball next frame: while play is stopped he pushes it to the middle (the penalty
// spot), else it bounces off him. decomp2: futsal_touch_ball
void touch_ball(World& world, SoccerMan& man) {
    Soccer& soccer = world.soccer;
    const SoccerBall& ball = soccer.ball;
    const Vec3 next = man.pos + man.vel;
    float t;
    if (!sweep_spheres(man.pos, next, 0.5f, ball.pos[ball.cur], ball_in(soccer, 1.0f), 0.25f, t)) {
        return;
    }
    if (soccer.state.field == SoccerField::halftime) {
        push_ball(world, man, 0, 0);
        return;
    }
    if (soccer.state.field == SoccerField::pk) {
        push_ball(world, man, 10.0f * soccer.play.side, 0);
        return;
    }
    Vec3 at;
    dribble_pos(soccer, at, man, true);
    const Vec3 moved = ball.pos[ball.cur] - ball.pos[ball.prev];
    Vec3 vel;
    if (t < tiny) {
        vel = at - man.pos;
        float bounce = 0.6f * square_root(sum_of_squares(moved));
        bounce *= inverse_root(sum_of_squares(vel));
        vel = vel * bounce;
    } else {
        // off the man's ball, as off a wall facing out from him at the touch
        const Vec3 d = at - man.pos;
        float flat = d.x * d.x + d.z * d.z;
        if (flat < 0.0001f) {
            flat = 0.0001f;
        }
        const float len = square_root(flat);
        const float inv = 1.0f / len;
        const float scale = inverse_root(flat + d.y * d.y);
        const float ys = d.x * inv, yc = d.z * inv;     // about y
        const float zs = d.y * scale, zc = scale * len; // then about z
        // into the frame: Ry * Rz transposed
        const Vec3 a = turned_y(moved, -ys, yc);
        Vec3 local = {zc * a.x + zs * a.y, -zs * a.x + zc * a.y, a.z};
        local.z = 0.6f * -local.z;
        const Vec3 b = {zc * local.x - zs * local.y, zs * local.x + zc * local.y, local.z};
        vel = turned_y(b, ys, yc);
        vel.x += man.vel.x;
        vel.z += man.vel.z;
    }
    if (vel.y < 0) {
        vel.y = -vel.y;
    }
    const float rise = square_root(0.013574784f * (1.25f - at.y));
    if (vel.y < rise) {
        vel.y = rise;
    }
    request_kick(world, man.index, soccer.state.ball_player, 1, at, vel, rise, 1, soccer_gravity);
    sound_touch(world, square_root(vel.x * vel.x + vel.z * vel.z));
}

// does a man's ball at `place` reach into a board? decomp2: is_in_wall
bool in_wall(Vec3 place) {
    Vec3 dir = {place.x, 0, place.z};
    float len = sum_of_squares(dir);
    if (len < tiny) {
        dir = {1, 0, 0};
        len = 0;
    }
    return soccer_walls(place, 0.5f, dir, len, 0.0f, false, true, true);
}

// would a man behind the ball, about to kick it along `dir`, stand in a board? decomp2: wall_behind
bool wall_behind(const Soccer& soccer, Vec3 dir) {
    const Vec3 ball = soccer.ball.pos[soccer.ball.cur];
    return in_wall({ball.x - 0.75f * dir.x, 0.25f, ball.z - 0.75f * dir.z});
}

// lifts the ball over the man to his other side, along `dir`. decomp2: flick_ball
void flick_ball(World& world, SoccerMan& man, Vec3 dir) {
    Vec3 at;
    dribble_pos(world.soccer, at, man, false);
    const float reach = 1.55f;
    const Vec3 to = {man.pos.x + dir.x * reach, 0.25f, man.pos.z + dir.z * reach};
    request_kick(world, man.index, man.index, 6, at, to, 1.25f, 17, 0.010181088f);
    sound_flick(world, 1.0f);
}

// the man with the ball: runs at it from where the stick points away from; next to it he kicks it
// ahead (how high and far goes by the monkey), or flicks it round himself at a board
// decomp2: futsal_dribble
void dribble(World& world, SoccerMan& man) {
    Soccer& soccer = world.soccer;
    SoccerPad& pad = pad_of(soccer, man);
    float height = 0.375f;
    int frames_of_kick = 24;
    switch (chara_of(soccer, man)) {
    case 2:
        height = 0.325f;
        frames_of_kick = 16;
        break;
    case 3:
        height = 0.5f;
        frames_of_kick = 34;
        break;
    default:
        break;
    }
    if (pad.neutral) {
        man.vel.x = man.vel.z = 0;
        touch_ball(world, man);
        return;
    }
    const bool away = dir_at_wall(soccer, pad.stick, pad.dir);
    Vec3 to_ball;
    const bool there = run_to_ball(soccer, man, pad.tilt, to_ball, pad.dir);
    const SoccerBall& ball = soccer.ball;
    to_ball = ball.pos[ball.cur] - (man.pos + man.vel);
    turn(man, to_ball.x, to_ball.z);
    if (sum_of_squares(to_ball) >= 0.5625f) {
        return;
    }
    const Vec3 kick_dir = pad.dir;
    Vec3 at;
    const bool lifted = dribble_pos(soccer, at, man, false);
    if (there && lifted) {
        // over what it is stuck on
        Vec3 to = {2.0f * at.x - man.pos.x, 0.25f, 2.0f * at.z - man.pos.z};
        soccer_blocked(to, at, 0.5f);
        to = {to.x - at.x, 0, to.z - at.z};
        normalize(to);
        to = {2.0f * (0.75f * to.x) + at.x, to.y, 2.0f * (0.75f * to.z) + at.z};
        request_kick(world, man.index, man.index, 6, at, to, 1.25f, 17, 0.010181088f);
        sound_bounce(soccer, 1.0f, 1);
        return;
    }
    if (!(ball.kicker != man.index || ball.kick_kind || ball.cur >= ball.top)) {
        return;
    }
    if (there) {
        if (at.y > 0.4722222f) {
            at.y = 0.4722222f;
        }
        float frames = static_cast<float>(frames_of_kick);
        const float reach = 0.1f * pad.tilt * frames;
        Vec3 to = {at.x + kick_dir.x * reach, 0, at.z + kick_dir.z * reach};
        if (away) {
            frames *= 0.5f;
        } else {
            soccer_blocked(to, man.pos, 0.5f);
        }
        request_kick(world, man.index, man.index, 0, at, to, height, static_cast<int>(frames), soccer_gravity);
        sound_flick(world, 1.0f);
    } else if (wall_behind(soccer, pad.dir)) {
        flick_ball(world, man, pad.stick);
        sound_flick(world, 1.0f);
    }
}

// turns a man towards (x, z), 11.25 degrees a frame at most. decomp2: futsal_turn
void turn(SoccerMan& man, float x, float z) {
    const auto target = static_cast<std::int16_t>(arc_tangent(-z, x));
    auto angle = static_cast<std::int16_t>(arc_tangent(man.face.sin, man.face.cos));
    const auto diff = static_cast<std::int16_t>(static_cast<std::uint16_t>(target) - static_cast<std::uint16_t>(angle));
    if (diff < 0x800 && diff > -0x800) {
        angle = target;
    } else if (diff < 0) {
        angle = static_cast<std::int16_t>(angle - 0x800);
    } else {
        angle = static_cast<std::int16_t>(angle + 0x800);
    }
    man.face = {sine(angle), cosine(angle)};
}
