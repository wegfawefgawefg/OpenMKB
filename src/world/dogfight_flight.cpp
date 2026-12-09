// Monkey Dogfight's planes: the start places, the flight model, the sea, the arena's walls, the
// bumps and the chase camera. decomp2: dogfight.c, dogfight_camera.c
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "world/collide.hpp"
#include "world/dogfight.hpp"
#include "world/fight.hpp"
#include "world/step.hpp"
#include "world/world.hpp"

#include <algorithm>
#include <cmath>

static constexpr float gravity = 9.8f / (60.0f * 60.0f);

// decomp: mathutil_quat_mult
static Quat multiply(Quat a, Quat b) {
    return {fused(a.w, b.x, fused(a.x, b.w, fused(a.y, b.z, -(a.z * b.y)))),
            fused(a.w, b.y, fused(a.y, b.w, fused(a.z, b.x, -(a.x * b.z)))),
            fused(a.w, b.z, fused(a.z, b.w, fused(a.x, b.y, -(a.y * b.x)))),
            fused(a.w, b.w, -(a.x * b.x + a.y * b.y + a.z * b.z))};
}

// turns it about its own axes; it stays where it is
static void turn_by(Mtx& transform, Quat turn) {
    const Mtx turned = multiply(transform, to_mtx(turn));
    for (int row = 0; row < 3; ++row) {
        for (int column = 0; column < 3; ++column) {
            transform.m[row][column] = turned.m[row][column];
        }
    }
}

static float magnitude(float v) {
    return v < 0 ? -v : v;
}

// four around the middle facing in (decomp2: dogfightStarts); the next four between them
static void start_place(int stage, int index, Vec3& pos, Angle& yaw) {
    struct Start {
        Vec3 pos;
        int yaw;
    };
    static constexpr Start starts[dogfight_stages][4] = {
        {{{-1, 250, 95}, 0}, {{95, 251.5f, 1}, 0x4000}, {{1, 250, -95}, -0x8000}, {{-95, 251.5f, -1}, -0x4000}},
        {{{0, 560, 450}, 0}, {{450, 560, 0}, 0x4000}, {{0, 560, -450}, -0x8000}, {{-450, 560, 0}, -0x4000}},
        {{{-1, 634, 95}, 0}, {{95, 635.5f, 1}, 0x4000}, {{1, 634, -95}, -0x8000}, {{-95, 635.5f, -1}, -0x4000}},
    };
    const Start& start = starts[stage % dogfight_stages][index % 4];
    pos = start.pos;
    yaw = static_cast<Angle>(start.yaw);
    if (index >= 4) {
        Mtx turn = identity();
        rotate_y(turn, 0x2000);
        pos = transform_vector(turn, pos);
        pos.y += 6;
        yaw = static_cast<Angle>(yaw + 0x2000);
    }
}

// back at its start place, flying. decomp2: dogfight_ball_start
void place_pilot(World& world, int index) {
    Pilot& pilot = world.dogfight.pilots[index];
    Pilot kept = pilot;
    pilot = {};
    pilot.in = 1;
    pilot.computer = kept.computer;
    pilot.score = kept.score;
    pilot.uncounted = kept.uncounted;
    pilot.popup = kept.popup;
    pilot.popup_steps = kept.popup_steps;
    pilot.hit_steps = kept.hit_steps;
    pilot.hit_note = kept.hit_note;
    pilot.count_steps = kept.count_steps;
    pilot.out = kept.out;
    pilot.out_time = kept.out_time;
    pilot.rank = kept.rank;
    pilot.flying = kept.flying;
    pilot.health = static_cast<std::int16_t>(world.dogfight_rules.survival ? 2 * dogfight_health : dogfight_health);
    pilot.missiles = dogfight_missiles;
    pilot.sight = pilot.shot_by = pilot.com_target = pilot.last_chaser = -1;
    pilot.locks = {-1, -1, -1};
    pilot.com_skill = static_cast<std::int8_t>(index % 3);
    pilot.spread = 20;
    pilot.air_speed = 0.32407406f;
    pilot.safe = 1;
    Ball& ball = world.balls[index];
    ball = {};
    ball.used = 1;
    ball.player = static_cast<std::uint8_t>(index);
    ball.state = BallState::play;
    Angle yaw = 0;
    start_place(world.dogfight.stage, index, ball.pos, yaw);
    ball.prev_pos = ball.pos;
    ball.transform = translation(ball.pos);
    rotate_y(ball.transform, yaw);
    ball.prev_transform = ball.transform;
    ball.vel = transform_vector(ball.transform, {0, 0, -0.32407406f});
    ball.spin = {0, 0, 0, 1};
    ball.rot = to_angles(ball.transform);
    Mtx lying = ball.transform;
    rotate_y(lying, -0x4000);
    ball.monkey = to_quat(lying);
    world.players[index].camera.state = CameraState::start;
}

// thrust and lift fade out near the ceiling. decomp2: dogfight_air_factor
static float air_factor(int stage, const Ball& ball) {
    const float top = stage == 0 ? 400.0f : 1000.0f;
    const float range = stage == 0 ? 100.0f : 200.0f;
    return std::min(std::max(top - ball.pos.y, 0.0f) / range, 1.0f);
}

// decomp2: dogfight_keep_in_arena
static void keep_in_arena(int stage, Ball& ball) {
    if (stage == 2) {
        return;
    }
    const float wall = stage == 0 ? 1100.0f : 600.0f;
    const Vec3 centre = stage == 0 ? Vec3{0, 0, 0} : Vec3{0, 650, 0};
    Vec3 d = ball.pos - centre;
    if (stage == 0) {
        d.y = 0;
    }
    float past = length(d) - wall;
    if (past <= 0) {
        return;
    }
    normalize(d);
    past = std::min(past, 5.0f);
    ball.pos = ball.pos + d * -past;
    Angle angle = 0;
    const float out = dot(d, ball.vel);
    if (out > 0) {
        angle = to_angle(512.0f * out);
        if (cross(d, ball.vel).y < 0) {
            angle = static_cast<Angle>(-angle);
        }
    }
    if (angle != 0) {
        turn_by(ball.transform, quat_from_axis(inverse_vector(ball.transform, {0, 1, 0}), angle));
        Mtx turn = identity();
        rotate_y(turn, angle);
        ball.vel = transform_vector(turn, ball.vel);
    }
    const float still_out = dot(d, ball.vel);
    if (still_out > 0) {
        ball.vel = ball.vel + d * (0.5f * -still_out);
    }
}

// a quick flick left and right gives a second's roll boost
static float roll_boost(Pilot& pilot, float stick_x) {
    if (pilot.roll_steps != 0) {
        pilot.roll_steps -= 1;
        if (stick_x >= 0) {
            pilot.roll_flags &= ~4;
        }
        if (stick_x <= 0) {
            pilot.roll_flags &= ~8;
        }
        if (pilot.roll_flags == 0) {
            pilot.roll_steps = 0;
        }
    } else {
        pilot.roll_flags = 0;
    }
    if (stick_x > 50) {
        pilot.right_flick = pilot.right_steps > 8 ? 0 : 1;
        pilot.right_steps = static_cast<std::uint8_t>(std::min(pilot.right_steps + 1, 9));
    } else {
        pilot.right_steps = 0;
    }
    if (stick_x < -50) {
        pilot.left_flick = pilot.left_steps > 8 ? 0 : 1;
        pilot.left_steps = static_cast<std::uint8_t>(std::min(pilot.left_steps + 1, 9));
    } else {
        pilot.left_steps = 0;
    }
    if (pilot.right_flick && ++pilot.right_flick > 10) {
        pilot.right_flick = 0;
    }
    if (pilot.left_flick && ++pilot.left_flick > 10) {
        pilot.left_flick = 0;
    }
    if (pilot.right_flick && pilot.left_flick) {
        pilot.right_flick = pilot.left_flick = 0;
        pilot.roll_flags |= stick_x > 0 ? 8 : 4;
        pilot.roll_steps = 60;
    }
    return std::min(pilot.roll_steps / 20.0f, 1.0f);
}

// decomp2: dogfight_flight_physics
static void flight(World& world, Pilot& pilot, Ball& ball, bool scores) {
    const int stage = world.dogfight.stage;
    float stick_x = 60.0f * pilot.stick_x;
    float stick_y = 60.0f * pilot.stick_y;
    int accel = pilot.throttle > 0 ? static_cast<int>(140.0f * pilot.throttle) : 0;
    int brake = pilot.throttle < 0 ? static_cast<int>(140.0f * -pilot.throttle) : 0;
    if (pilot.down || !pilot.flying) {
        stick_x = stick_y = 0;
        accel = brake = 0;
        pilot.roll_steps = 0;
    } else if (pilot.in_sea) {
        stick_x *= 0.5f;
        stick_y *= 0.5f;
    }
    const float boost = roll_boost(pilot, stick_x);
    stick_x *= 1.0f + 1.3f * boost;
    const int diagonal = arc_tangent(magnitude(stick_y), magnitude(stick_x));
    const int diag = diagonal > 0x2000 ? 0x4000 - diagonal : diagonal;
    if (stick_y > 0) {
        const float scale = 1.0f - 0.29289323f * diag / 8192.0f;
        stick_x *= scale;
        stick_y *= scale;
    }
    stick_y -= 9.0f;
    const Vec3 forward = transform_vector(ball.transform, {0, 0, -1});
    Vec3 up = transform_vector(ball.transform, {0, 1, 0});
    const Vec3 side = transform_vector(ball.transform, {1, 0, 0});
    const Vec3 local_vel = inverse_vector(ball.transform, ball.vel);
    const Vec3 relative = ball.vel; // the wind is still
    pilot.air_speed = dot(relative, forward);
    if ((ball.rot.z > 0 && stick_x < 0) || (ball.rot.z < 0 && stick_x > 0)) {
        stick_y -= square_root(sum_of_squares(up.x, up.z)) * (0.5f * magnitude(stick_x));
    }
    float k = 0.46296296f / std::clamp(pilot.air_speed, 0.09259259f, 1.3888888f);
    k = std::min(k * square_root(k), 1.0f);
    stick_y *= k;
    stick_x *= 0.9f;
    Quat turn = quat_from_axis({1, 0, 0}, to_angle(-5.0f * stick_y));
    turn = multiply(turn, quat_from_axis({0, 0, 1}, to_angle(-9.0f * stick_x)));
    turn = multiply(turn, quat_from_axis({0, 1, 0}, to_angle(-2.0f * stick_x)));
    turn_by(ball.transform, turn);
    if (pilot.tumble > 0) {
        pilot.tumble *= 0.999f;
        turn_by(ball.transform, quat_from_axis({0, 1, 1}, to_angle(pilot.tumble * 10430.378f)));
    }
    if (!pilot.down) {
        // the body levels itself
        turn = quat_from_axis({0, 1, 0}, to_angle(1800.0f * -local_vel.x));
        turn = multiply(turn, quat_from_axis({1, 0, 0}, to_angle(5000.0f * (local_vel.y * 0.5f))));
        float level = -side.y;
        if (!(pilot.roll_flags & 0xC)) {
            level *= 1.0f - boost;
        }
        turn = multiply(turn, quat_from_axis({0, 0, 1}, to_angle(500.0f * level)));
        float nose = -forward.y;
        if (stick_y > 0) {
            nose = static_cast<float>(nose * (1.0 - 0.5 * magnitude(stick_y) / 60.0));
        }
        if (up.y < 0) {
            nose = nose > 0 ? 0 : up.y < -0.5f ? nose * up.y : nose * (1.0f + 3.0f * up.y);
        }
        turn = multiply(turn, quat_from_axis({1, 0, 0}, to_angle(210.0f * nose)));
        turn_by(ball.transform, turn);
    }
    // lift from the angle it meets the air at
    const Vec3 air = inverse_vector(ball.transform, relative);
    const Angle attack = arc_tangent(air.y, -air.z);
    pilot.lift = -sine(attack * 2);
    if (attack > 0x4000 || attack < -0x4000) {
        pilot.lift *= -1.0f;
    }
    pilot.lift = 0.2f * ((pilot.spread / 20.0f) * (pilot.lift * (pilot.air_speed * pilot.air_speed)));
    up = up * pilot.lift;
    const float air_push = air_factor(stage, ball);
    if (brake != 0 && length({ball.vel.x, 0, ball.vel.z}) > 0.18518518f) {
        const float slow = 1.0f - 0.008f * (brake / 140.0f);
        ball.vel.x *= slow;
        ball.vel.z *= slow;
    }
    if (accel != 0 && !pilot.in_sea && length(ball.vel) < 0.8796296f) {
        const float a = 0.85f * (accel / 140.0f) * std::min((0.8425926f - pilot.air_speed) / 0.37037036f, 1.0f);
        ball.vel = ball.vel + forward * (a / 216.0f) * air_push;
    }
    if (!pilot.down && pilot.sea_steps == 0 && pilot.air_speed < 0.46296296f) {
        const float a = (0.46296296f - pilot.air_speed) / 0.46296296f * 0.8f * ((140.0f - brake) / 140.0f);
        ball.vel = ball.vel + forward * (a / 216.0f) * air_push;
    }
    if (pilot.boost_steps != 0) {
        pilot.boost_steps -= 1;
        ball.vel = ball.vel + forward * 0.009259259f;
    }
    Vec3 force = {0, -gravity, 0};
    keep_in_arena(stage, ball);
    if (!pilot.down) {
        force = force + up * air_push;
    }
    if (sum_of_squares(ball.vel) > 0.69830775f) {
        ball.vel = ball.vel * 0.9991f;
        if (sum_of_squares(ball.vel) > 9.852623f) {
            ball.vel = with_length(ball.vel, 3.1388888f);
        }
    }
    ball.vel = ball.vel + force;
    // a point a few units flown
    if (scores && !pilot.down && !pilot.in_sea && !pilot.back) {
        pilot.distance += 0.33333334f * length(ball.vel);
        if (pilot.distance > 1.0f) {
            const int whole = static_cast<int>(pilot.distance);
            pilot.distance -= static_cast<float>(whole);
            pilot.score = std::min(pilot.score + 1, 9999999);
        }
    }
}

// in the sea it sinks and slows; stuck there it is down. decomp2: dogfight_sea
static void sea(World& world, Pilot& pilot, Ball& ball, int index) {
    if (ball.pos.y >= -0.05f && !pilot.in_sea) {
        pilot.sea_steps = 0;
        return;
    }
    if (pilot.sea_steps == 0) {
        add_dogfight_cue(world, DogfightCue::splash, index, ball.pos);
    }
    pilot.sea_steps = static_cast<std::int16_t>(std::min(pilot.sea_steps + 1, 30000));
    const bool stuck = (square_root(sum_of_squares(ball.vel.x, ball.vel.z)) < 0.09259259f && ball.pos.y < -5) ||
                       ball.pos.y < -60;
    if (!pilot.in_sea && stuck) {
        pilot.in_sea = 1;
    }
    ball.vel = ball.vel * 0.96f;
    if (ball.vel.y < 0) {
        ball.vel.y *= 0.9f;
    }
}

// decomp2: dogfight_ball_fly, dogfight_ball_move
void fly_pilot(World& world, const Stage& stage, int index) {
    Pilot& pilot = world.dogfight.pilots[index];
    Ball& ball = world.balls[index];
    const bool play = world.dogfight.phase == DogfightPhase::play;
    sea(world, pilot, ball, index);
    if (pilot.steps == 150) {
        pilot.back = 0;
        pilot.safe = 0;
    }
    if (pilot.down && pilot.down_steps < 1800) {
        pilot.down_steps += 1;
    }
    if (pilot.down || pilot.in_sea) {
        pilot.gone_steps = static_cast<std::int16_t>(std::min(pilot.gone_steps + 1, 1800));
        if (pilot.gone_steps == 180) {
            pilot.spent = 1;
        }
        if (!world.dogfight_rules.survival && pilot.gone_steps >= 300 && play) {
            place_pilot(world, index);
            pilot.back = 1;
            return;
        }
    }
    if (pilot.out) {
        pilot.flying = 0;
    }
    ball.prev_pos = ball.pos;
    ball.prev_transform = ball.transform;
    flight(world, pilot, ball, play);
    ball.pos = ball.pos + ball.vel;
    BallBody body = make_body(ball);
    body.radius = dogfight_radius;
    body.friction = 0.025f;
    collide_stage(world, stage, body);
    ball.pos = body.pos;
    ball.vel = body.vel;
    ball.on_ground = body.touched;
    ball.hit_speed = body.hit_speed;
    ball.transform.m[0][3] = ball.pos.x;
    ball.transform.m[1][3] = ball.pos.y;
    ball.transform.m[2][3] = ball.pos.z;
    ball.rot = to_angles(ball.transform);
    ball.heading = ball.rot.y;
    ball.steps += 1;
    pilot.stall = pilot.air_speed < 0.18518518f && pilot.sea_steps == 0;
    pilot.steps = static_cast<std::uint16_t>(std::min(pilot.steps + 1, 60000));
    // the monkey lies along the open ball
    Mtx lying = ball.transform;
    rotate_y(lying, -0x4000);
    ball.monkey = to_quat(lying);
}

// they knock each other away. decomp2: dogfight_ball_collisions
void bump_pilots(World& world) {
    const auto& pilots = world.dogfight.pilots;
    for (int i = 0; i < max_players; ++i) {
        for (int j = i + 1; j < max_players && pilots[i].in; ++j) {
            if (!pilots[j].in) {
                continue;
            }
            Ball& a = world.balls[i];
            Ball& b = world.balls[j];
            Vec3 to_a = a.pos, to_b = b.pos;
            if (dot(b.prev_pos - a.prev_pos, a.vel - b.vel) > 0 &&
                stop_where_they_touch(a.prev_pos, to_a, b.prev_pos, to_b, dogfight_radius, dogfight_radius)) {
                const float speed_a = sum_of_squares(a.vel), speed_b = sum_of_squares(b.vel);
                bounce_apart(to_a - to_b, a.vel, b.vel, 1, 1);
                const float change =
                    std::fabs(sum_of_squares(a.vel) - speed_a) + std::fabs(sum_of_squares(b.vel) - speed_b);
                a.pos = to_a + a.vel;
                b.pos = to_b + b.vel;
                // a bump that took some speed: both pads shake, both monkeys cry out, and a knock
                // pitched by how hard (its 16 bits as the original's, wrapping round)
                if (change > 0.001f) {
                    const float hard = std::min(change * 6.6666665f, 1.0f);
                    const auto pitch = static_cast<std::uint16_t>(static_cast<int>(131071.0f * hard) + 0x2000);
                    add_dogfight_cue(world, DogfightCue::bump, a.player, b.pos, b.player | pitch << 3);
                }
            }
            Vec3 apart = a.pos - b.pos;
            const float overlap = 2 * dogfight_radius - (normalize(apart) - 0.01f);
            if (overlap > 0) {
                a.pos = a.pos + apart * (0.5f * overlap);
                b.pos = b.pos - apart * (0.5f * overlap);
            }
        }
    }
}

// behind and a little above, turning after the plane and banking with it.
// decomp2: dogfight_camera_flight
void step_pilot_camera(World& world, int player, int follow) {
    PlayCamera& camera = world.players[player].camera;
    const Ball& ball = world.balls[follow];
    const Pilot& pilot = world.dogfight.pilots[follow];
    if (!ball.used) {
        return;
    }
    static constexpr float behind = 3.1f, above = 0.6f;
    const Vec3 prev_eye = camera.eye;
    const Vec3 look = {ball.pos.x, ball.pos.y + above, ball.pos.z};
    if (camera.state != CameraState::play) {
        camera = {};
        camera.state = CameraState::play;
        camera.rot.y = ball.rot.y;
        Mtx m = translation(look);
        rotate_y(m, ball.rot.y);
        camera.trail = transform_point(m, {0, 0, behind});
        camera.eye = camera.trail;
    }
    const Vec3 way = look - camera.trail;
    int pitch = arc_tangent(way.y, square_root(sum_of_squares(way.x, way.z)));
    if (!pilot.down) {
        pitch = std::clamp(pitch, -0x3800, 0x2800);
    }
    camera.pitch = static_cast<Angle>(camera.pitch + to_int(0.2 * (pitch - camera.pitch)));
    Angle yaw = static_cast<Angle>(arc_tangent(way.x, way.z) - 0x8000);
    int change = static_cast<Angle>(yaw - camera.rot.y);
    change = std::clamp(static_cast<int>(change * 0.6f), -0x1A0, 0x1A0);
    yaw = static_cast<Angle>(camera.rot.y + change);
    if (!pilot.down) {
        yaw = static_cast<Angle>(yaw + (static_cast<Angle>(ball.rot.y - yaw) >> 3));
    }
    change = std::clamp(static_cast<int>(static_cast<Angle>(yaw - camera.rot.y)), -0x300, 0x300);
    yaw = static_cast<Angle>(camera.rot.y + change);
    if (!pilot.down) {
        int roll = ball.rot.z;
        roll = roll > 0x4000 ? 0x8000 - roll : roll < -0x4000 ? -0x8000 - roll : roll;
        roll = to_int(0.025f * (roll * pilot.spread));
        const int off = to_int(0.75f * roll) - camera.rot.z;
        camera.rot.z = static_cast<Angle>(camera.rot.z + to_int(0.04f * off));
    } else {
        camera.rot.z = to_angle(camera.rot.z - 0.05 * camera.rot.z);
    }
    Mtx m = translation(look);
    rotate_y(m, yaw);
    rotate_x(m, camera.pitch);
    camera.trail = transform_point(m, {0, 0, behind});
    camera.rot.y = yaw;
    camera.rot.x = static_cast<Angle>(camera.pitch - 0x200);
    m = translation(look);
    rotate_y(m, camera.rot.y);
    rotate_x(m, camera.rot.x);
    camera.eye = transform_point(m, {0, 0, behind});
    camera.look_at = look;
    camera.eye_vel = camera.eye - prev_eye;
}
