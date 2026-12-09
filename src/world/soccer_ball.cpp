// Monkey Soccer's ball: a kick works out its whole path at once, bounces off the boards round the
// pitch and the floor, squashes and slows in the net. Then it only plays the path back.
// decomp2: mini_futsal.c part 1 (futsal_reset_ball .. futsal_ball_at) and futsal_walls
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "world/soccer.hpp"
#include "world/soccer_play.hpp"
#include "world/world.hpp"

// TODO: the net's back is futsalNet.maxX, the furthest point of minigame model 6 (futsal_net_init);
// until GameData reads it, the middle of the goal's depth
static constexpr float net_back_x = 17.25f;

// one board round a quarter of the pitch; the others are its mirror images. decomp2: FutsalWall
struct SoccerWall {
    std::int8_t type;   // 0 straight, 2 a corner's quarter circle
    std::uint8_t flags; // 1: for the ball and players in play, 2: for players off the pitch
    Vec3 pos;
    float sin, cos;
    float width; // half of it
};

// decomp2: futsalWalls
static constexpr SoccerWall wall_list[] = {
    {0, 3, {0.0f, 0.0f, 8.25f}, 0.0f, -1.0f, 15.75f},    // side line
    {0, 1, {17.25f, 0.0f, 2.0f}, 0.0f, -1.0f, 1.5f},     // the goal's side
    {0, 1, {15.75f, 0.0f, 5.125f}, -1.0f, 0.0f, 3.125f}, // goal line beside the goal
    {0, 1, {18.75f, 0.0f, 0.0f}, -1.0f, 0.0f, 2.0f},     // the goal's back
    {0, 2, {15.75f, 0.0f, 0.0f}, -1.0f, 0.0f, 6.0f},     // the whole goal line
    {2, 3, {13.5f, 0.0f, 6.0f}, -0.70710677f, -0.70710677f, 2.25f}, // the round corner
};
static constexpr int soccer_wall_count = 6;

// --- the original's quaternions ---

// decomp2: mathutil_quat_mult
Quat quat_times(Quat a, Quat b) {
    return {a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y + a.y * b.w + a.z * b.x - a.x * b.z,
            a.w * b.z + a.z * b.w + a.x * b.y - a.y * b.x, a.w * b.w - (a.x * b.x + a.y * b.y + a.z * b.z)};
}

Quat quat_unit(Quat q) {
    const float squares = q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w;
    const float r = squares > 0 ? inverse_root(squares) : 1.0f;
    return {q.x * r, q.y * r, q.z * r, q.w * r};
}

// the spin that rolls a ball of radius r at this speed. decomp2: g_math_unk8
Quat roll_spin(float r, Vec3 vel, Vec3 up) {
    Vec3 axis = cross(vel, up);
    normalize(axis);
    float speed = square_root(sum_of_squares(vel));
    if (speed > 3.1415927f * r - tiny) {
        speed = 3.1415927f * r - tiny;
    }
    const auto angle = static_cast<std::int16_t>(to_int(65536.0f * (0.15915494f * speed / r)));
    return quat_from_axis(axis, static_cast<Angle>(-angle));
}

// decomp2: quat_slerp
static Quat quat_slerp(Quat a, Quat b, float t) {
    float c = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
    if (c < 0) {
        c = -c;
        b = {-b.x, -b.y, -b.z, -b.w};
    }
    float from = 1 - t, to = t;
    if (1.0f - c > 0.000001f) {
        const int angle = arc_tangent(square_root(1 - c * c), c);
        const float s = sine(angle);
        from = sine(static_cast<int>(static_cast<float>(angle) * (1 - t))) / s;
        to = sine(static_cast<int>(static_cast<float>(angle) * t)) / s;
    }
    return {from * a.x + to * b.x, from * a.y + to * b.y, from * a.z + to * b.z, from * a.w + to * b.w};
}

// --- the boards ---

// a place turned about y by sin, cos and moved to `at`: mtxA's rigid_inv_tf and tf
struct Frame2 {
    Vec3 at;
    float s, c;
};
static Vec3 to_local(const Frame2& f, Vec3 p) {
    const float dx = p.x - f.at.x, dz = p.z - f.at.z;
    return {f.c * dx - f.s * dz, p.y - f.at.y, f.s * dx + f.c * dz};
}
static Vec3 to_local_vec(const Frame2& f, Vec3 v) {
    return {f.c * v.x - f.s * v.z, v.y, f.s * v.x + f.c * v.z};
}
static Vec3 from_local(const Frame2& f, Vec3 l) {
    return {f.c * l.x + f.s * l.z + f.at.x, l.y + f.at.y, -f.s * l.x + f.c * l.z + f.at.z};
}
static Vec3 from_local_vec(const Frame2& f, Vec3 l) {
    return {f.c * l.x + f.s * l.z, l.y, -f.s * l.x + f.c * l.z};
}

// how near a segment comes to a point. decomp2: fn_1_10E394
float segment_distance(float x0, float z0, float x1, float z1, float px, float pz) {
    const float d0 = (x0 - px) * (x0 - px) + (z0 - pz) * (z0 - pz);
    const float d1 = (x1 - px) * (x1 - px) + (z1 - pz) * (z1 - pz);
    const float line = px * (z0 - z1) + pz * (x1 - x0) + x0 * (z1 - z0) + z0 * (x0 - x1);
    const float len2 = (z1 - z0) * (z1 - z0) + (x0 - x1) * (x0 - x1);
    const float q = line * line / len2;
    float best = d0 > d1 ? d1 : d0;
    if (best > q) {
        const float t = -((x0 - px) * (x1 - x0) + (z0 - pz) * (z1 - z0)) / len2;
        if (t >= 0 && t <= 1) {
            best = q;
        }
    }
    return square_root(best);
}

// where a segment from a crosses a circle round the origin of radius r. decomp2: fn_1_10E5B8, side 0
static bool segment_circle(Vec3 a, Vec3 b, float r, Vec3& hit) {
    const float dx = b.x - a.x, dz = b.z - a.z;
    if ((dx < 0 ? -dx : dx) < tiny && (dz < 0 ? -dz : dz) < tiny) {
        return false;
    }
    const float qa = dx * dx + dz * dz;
    const float qb = dx * a.x + dz * a.z;
    const float c = a.x * a.x + a.z * a.z - r * r;
    const float disc = qb * qb - qa * c;
    if (disc < 0) {
        return false;
    }
    const float root = square_root(disc);
    const float t1 = (-qb + root) / qa, t2 = (-qb - root) / qa;
    float t;
    if ((t1 < 0 || t1 > 1) && (t2 < 0 || t2 > 1)) {
        t = t2;
    } else if (t1 >= 0 && t1 <= 1 && t2 >= 0 && t2 <= 1) {
        t = t1 * t1 * qa < t2 * t2 * qa ? t1 : t2;
    } else if (t1 > 0 && t1 <= 1) {
        t = t1;
    } else {
        t = t2;
    }
    hit = {a.x + t * dx, 0, a.z + t * dz};
    return true;
}

// keeps a ball of `radius` that came to `pos` along `dir` at `speed` inside the boards. `slide`:
// to where it hit, not straight back; `reflect`: turn `dir` round, keeping `bounce` of the speed;
// `ball`: the boards for the ball and the players on the pitch, else those for players off it
// decomp2: futsal_walls
bool soccer_walls(Vec3& pos, float radius, Vec3& dir, float& speed, float bounce, bool reflect, bool ball, bool slide) {
    bool hit = false;
    if (pos.x < 13.5f && pos.x > -13.5f && pos.z < 6.0f && pos.z > -6.0f) {
        return false;
    }
    const float sx = pos.x > 0 ? 1.0f : -1.0f;
    const float sz = pos.z > 0 ? 1.0f : -1.0f;
    Vec3 prev = pos - dir * speed;
    int last = -1;
    bool again = true;
    while (again) {
        again = false;
        for (int i = 0; i < soccer_wall_count; ++i) {
            if (i == last) {
                continue;
            }
            const SoccerWall& wall = wall_list[i];
            if (!((ball && (wall.flags & 1)) || (!ball && (wall.flags & 2)))) {
                continue;
            }
            const Frame2 frame = {{wall.pos.x * sx, 0, wall.pos.z * sz}, wall.sin * sx, wall.cos * sz};
            Vec3 local = to_local(frame, pos);
            if (wall.type == 0) {
                if (local.z >= 0.0001f + radius) {
                    continue;
                }
                const Vec3 local_prev = to_local(frame, prev);
                float t = local.z - local_prev.z;
                if ((t < 0 ? -t : t) < tiny) {
                    continue;
                }
                t = (radius - local_prev.z) / t;
                const float x = local_prev.x + t * (local.x - local_prev.x);
                const float width = wall.width + radius;
                if (!(x < width && x > -width && local_prev.z >= radius && local_prev.z >= local.z)) {
                    continue;
                }
                Vec3 local_dir = to_local_vec(frame, dir);
                if (slide) {
                    local.x = x;
                }
                local.z = 0.001f + radius;
                pos = from_local(frame, local);
                if (!slide) {
                    prev = pos - dir * speed;
                }
                if (reflect) {
                    local_dir.z = local_dir.z < 0 ? -local_dir.z : 0.0f;
                    speed *= 1.0f - (1.0f - bounce) * local_dir.z;
                    dir = from_local_vec(frame, local_dir);
                }
            } else {
                const Vec3 local_prev = to_local(frame, prev);
                const float r = 2.25f - radius;
                if (!(local.x * local.x + local.z * local.z > r * r &&
                      segment_distance(local.x, local.z, local_prev.x, local_prev.z, 0, 0) < r)) {
                    continue;
                }
                Vec3 at{};
                segment_circle(local, local_prev, r, at);
                Vec3 normal = {-at.x, 0, -at.z};
                normalize(normal);
                if (normal.z <= 0.70710677f) {
                    continue;
                }
                if (slide) {
                    local.x = at.x;
                    local.z = at.z;
                }
                const float scale = (2.25f - radius - 0.001f) * inverse_root(local.x * local.x + local.z * local.z);
                local.x *= scale;
                local.z *= scale;
                pos = from_local(frame, local);
                if (reflect) {
                    Vec3 in = {wall.pos.x * sx - pos.x, 0, wall.pos.z * sz - pos.z};
                    normalize(in);
                    const Frame2 at_ball = {{pos.x, 0, pos.z}, in.x, in.z};
                    Vec3 local_dir = to_local_vec(at_ball, dir);
                    if (local_dir.z < 0) {
                        local_dir.z = -local_dir.z;
                    }
                    speed *= 1.0f - (1.0f - bounce) * local_dir.z;
                    dir = from_local_vec(at_ball, local_dir);
                }
            }
            if (i != 0) {
                again = true;
            }
            hit = true;
            last = i;
        }
    }
    return hit;
}

// decomp2: futsal_ball_hits
bool ball_hits(Vec3& pos, float radius, Vec3& dir, float& speed, float bounce) {
    return soccer_walls(pos, radius, dir, speed, bounce, true, true, true);
}

// is there a board between two points? `pos` is kept on this side. decomp2: futsal_blocked
bool soccer_blocked(Vec3& pos, Vec3 prev, float radius) {
    Vec3 dir = pos - prev;
    float len = sum_of_squares(dir);
    if (len < tiny) {
        dir = {1, 0, 0};
        len = 0;
    } else {
        len = square_root(len);
        dir = dir * (1.0f / len);
    }
    return soccer_walls(pos, radius, dir, len, 0.0f, false, true, false);
}

// where the ball can be kicked from where it lies: into a board it lies at becomes along it, away
// from it 45 degrees (true). decomp2: futsal_dir_at_wall
bool dir_at_wall(const Soccer& soccer, Vec3 dir, Vec3& out) {
    const Vec3 ball = soccer.ball.pos[soccer.ball.cur];
    const bool top = ball.z > 7.5f, bottom = ball.z < -7.5f, right = ball.x > 15.0f, left = ball.x < -15.0f;
    out = dir;
    if ((top && dir.z > 0) || (bottom && dir.z < 0)) {
        if (dir.x > 0.5f) {
            out.x = 1;
            out.z = 0;
        } else if (dir.x < -0.5f) {
            out.x = -1;
            out.z = 0;
        }
    }
    if ((right && dir.x > 0) || (left && dir.x < 0)) {
        if (dir.z > 0.5f) {
            out.x = 0;
            out.z = 1;
        } else if (dir.z < -0.5f) {
            out.x = 0;
            out.z = -1;
        }
    }
    bool away = false;
    if (top && dir.z < 0) {
        out.z = 0.70710677f;
        out.x = out.x > 0 ? 0.70710677f : -0.70710677f;
        away = true;
    }
    if (bottom && dir.z > 0) {
        out.z = -0.70710677f;
        out.x = out.x > 0 ? 0.70710677f : -0.70710677f;
        away = true;
    }
    if (right && dir.x < 0) {
        out.x = 0.70710677f;
        out.z = out.z > 0 ? 0.70710677f : -0.70710677f;
        away = true;
    }
    if (left && dir.z > 0) { // the original tests z here
        out.x = -0.70710677f;
        out.z = out.z > 0 ? 0.70710677f : -0.70710677f;
        away = true;
    }
    return away;
}

// --- the path ---

// decomp2: futsal_reset_ball
void reset_ball(Soccer& soccer) {
    SoccerBall& ball = soccer.ball;
    const bool pk = soccer.state.state == SoccerStage::pk_coin || soccer.state.state == SoccerStage::pk_restart ||
                    soccer.state.state == SoccerStage::pk;
    for (int i = 0; i < soccer_ball_path; ++i) {
        ball.pos[i] = {pk ? 10.0f * soccer.play.side : 0.0f, 0.25f, 0.0f};
        ball.rot[i] = {0, 0, 0, 1};
        ball.squash[i] = 1.0f;
    }
    ball.cur = 1;
    ball.prev = 0;
    ball.step = 1;
}

// kicks the ball from one point to be at another after `frames`, rising to `height`
// decomp2: futsal_kick_to
void kick_to(World& world, Vec3 from, Vec3 to, float height, int frames, float gravity) {
    const float drag = world.soccer.state.state == SoccerStage::pk ? 0.995f : 0.98f;
    float vy;
    if (height > from.y) {
        vy = square_root(2.0f * (height - from.y) * gravity);
    } else {
        vy = 1.3333334f * square_root(2.0f * (height - 0.25f) * gravity);
        vy = vy * vy - 2.0f * gravity * (from.y - 0.25f);
        vy = vy < 0 ? 0.0f : -square_root(vy);
    }
    float v = vy, y = from.y;
    Vec3 dir = {to.x - from.x, 0, to.z - from.z};
    const float dist = square_root(sum_of_squares(dir.x, dir.z));
    float sum = 1.0f, step = 1.0f;
    world.soccer.ball.top = 0;
    for (int i = 2; i < frames; ++i) {
        y += v;
        if (y < 0.25f) {
            v = 0.75f * -v;
            if (v > 0.025f) {
                step *= 0.3f;
            }
            const float squash = 3.0f * -v;
            y = 0.25f * (squash < 0.9999f ? 1.0f + squash : 1.0f);
        }
        step *= drag;
        v -= gravity;
        sum += step;
    }
    kick_ball(world, dist / sum, vy, dir, from, gravity);
}

// kicks the ball: works out its whole path. decomp2: futsal_kick
void kick_ball(World& world, float speed, float vy, Vec3 dir, Vec3 from, float gravity) {
    Soccer& soccer = world.soccer;
    SoccerBall& ball = soccer.ball;
    const Vec3 up = {0, 1, 0};
    const float drag = soccer.state.state == SoccerStage::pk ? 0.995f : 0.98f;
    normalize(dir);
    ball.pos[0] = ball.pos[ball.cur];
    ball.pos[1] = from;
    ball.rot[0] = ball.rot[ball.cur];
    Vec3 axis = {-dir.x, dir.y, -dir.z};
    normalize(axis);
    axis.x *= 0.5f * speed;
    axis.z *= 0.5f * speed;
    Quat spin = roll_spin(0.25f, axis, up);
    float squash = 1.0f;
    ball.goal = 0;
    int wall = -1;
    for (int i = 2; i < soccer_ball_path; ++i) {
        const Vec3 old_dir = dir;
        Vec3& pos = ball.pos[i];
        pos.x = ball.pos[i - 1].x + dir.x * speed;
        pos.z = ball.pos[i - 1].z + dir.z * speed;
        ball.rot[i] = quat_times(spin, ball.rot[i - 1]);
        pos.y = ball.pos[i - 1].y + vy;
        if (ball_hits(pos, 0.25f, dir, speed, 0.75f)) {
            spin = roll_spin(0.25f, {dir.x * speed, vy, dir.z * speed}, up);
            sound_bounce(soccer, speed * (5.0f * (0.5f * (1.0f - dot(old_dir, dir)))), i);
        }
        if (ball.goal == 0 && (pos.x < 0 ? -pos.x : pos.x) > 15.45f && (pos.z < 0 ? -pos.z : pos.z) < 2.6f) {
            ball.goal = 1;
            int j = i - 1;
            for (; j > 0; --j) {
                if ((ball.pos[j].x < 0 ? -ball.pos[j].x : ball.pos[j].x) < 15.15f) {
                    break;
                }
            }
            ball.goal_frame = static_cast<std::int16_t>(j);
        }
        if (pos.y < 0.25f) {
            vy = 0.75f * -vy;
            if (vy > 0.025f) {
                speed *= 0.3f;
            }
            const Quat rolling = roll_spin(0.25f, {dir.x * speed, 0, dir.z * speed}, up);
            spin = quat_slerp(spin, rolling, 0.3f);
            const float f = 3.0f * -vy;
            if (f < 0.9999f) {
                squash = 1.0f + f;
            }
            pos.y = 0.25f * squash;
            ball.squash[i] = squash;
        } else {
            ball.squash[i] = 1.0f;
        }
        // in the net: it slows and is drawn back
        float f = (pos.x < 0 ? -pos.x : pos.x) - net_back_x;
        if (f > 0) {
            f = 0.025f * f;
            if (f > 0.1f) {
                f = 0.1f;
            }
            if (pos.x > 0) {
                f = -f;
            }
            if (wall < 0) {
                wall = i;
                if (speed > 0.1f) {
                    speed = 0.1f;
                }
            }
            if (speed > 0.01f) {
                speed *= 0.9f;
            }
            Vec3 vel = {dir.x * speed + f, 0, dir.z * speed};
            speed = square_root(vel.x * vel.x + vel.z * vel.z);
            const float inv = speed > 0 ? 1.0f / speed : 0.0f;
            dir.x = vel.x * inv;
            dir.z = vel.z * inv;
            spin.w *= 1.1111112f;
            spin = quat_unit(spin);
        }
        if (ball.top == 0 && vy < 0) {
            ball.top = static_cast<std::int16_t>(i);
        }
        speed *= drag;
        vy -= gravity;
    }
    ball.prev = 0;
    ball.cur = 1;
    ball.step = 1;
    if (wall > 0) {
        sound_net(soccer, 1.0f, wall);
    }
}

// puts the ball at a point, at rest. decomp2: futsal_ball_at
void ball_at(Soccer& soccer, Vec3 pos) {
    SoccerBall& ball = soccer.ball;
    ball.pos[0] = ball.pos[ball.prev];
    ball.rot[0] = ball.rot[ball.prev];
    for (int i = 0; i < soccer_ball_path; ++i) {
        ball.pos[i] = pos;
        ball.rot[i] = ball.rot[0];
    }
    ball.prev = 0;
    ball.cur = 1;
    ball.step = 1;
    ball.top = soccer_ball_path;
}

// where the ball is `n` frames from now
Vec3 ball_in(const Soccer& soccer, float n) {
    int frame = to_int(static_cast<float>(soccer.ball.cur) + n);
    if (frame >= soccer_ball_path) {
        frame = soccer_ball_path - 1;
    }
    return soccer.ball.pos[frame];
}

// the ball's next frame. decomp2: move_ball
void move_ball(Soccer& soccer) {
    SoccerBall& ball = soccer.ball;
    if (ball.step) {
        ball.step = 0;
        return;
    }
    ball.prev = ball.cur;
    if (ball.cur < soccer_ball_path - 1) {
        ball.cur += 1;
    }
}

Vec3 soccer_ball_pos(const Soccer& soccer) {
    return soccer.ball.pos[soccer.ball.cur];
}

Quat soccer_ball_rot(const Soccer& soccer) {
    return soccer.ball.rot[soccer.ball.cur];
}

float soccer_ball_squash(const Soccer& soccer) {
    return soccer.ball.squash[soccer.ball.cur];
}
