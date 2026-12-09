// Rolling, flying, landing and sinking. decomp: mini_pilot.c
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "world/collide.hpp"
#include "world/step.hpp"

#include <algorithm>

// decomp: mathutil_quat_mult
static Quat multiply(Quat a, Quat b) {
    return {fused(a.w, b.x, fused(a.x, b.w, fused(a.y, b.z, -(a.z * b.y)))),
            fused(a.w, b.y, fused(a.y, b.w, fused(a.z, b.x, -(a.x * b.z)))),
            fused(a.w, b.z, fused(a.z, b.w, fused(a.x, b.y, -(a.y * b.x)))),
            fused(a.w, b.w, -(a.x * b.x + a.y * b.y + a.z * b.z))};
}

// turns the ball about its own axes; it stays where it is
static void turn_by(Ball& ball, Quat turn) {
    const Mtx turned = multiply(ball.transform, to_mtx(turn));
    for (int row = 0; row < 3; ++row) {
        for (int column = 0; column < 3; ++column) {
            ball.transform.m[row][column] = turned.m[row][column];
        }
    }
}

static Vec3 scaled(Vec3 v, double by) {
    return {static_cast<float>(by * v.x), static_cast<float>(by * v.y),
            static_cast<float>(by * v.z)};
}

// decomp: pilot_wings_open
void open_wings(World& world, int player) {
    Flier& flier = world.target.fliers[player];
    Ball& ball = world.balls[player];
    flier.state = FlierState::fly;
    flier.state_steps = 0;
    flier.opened = 1;
    flier.spread = 1;
    flier.air_speed = 0.46296296f;
    ball.spin = {0, 0, 0, 1};
    Mtx level = translation(ball.pos);
    if (sum_of_squares(ball.vel.x, ball.vel.z) > 0.034293552812071325 || ball.on_ground) {
        rotate_y(level, arc_tangent(-ball.vel.x, -ball.vel.z));
    }
    ball.transform = level;
    add_target_cue(world, TargetCue::open, player);
}

// the stick, the airflow and the body's own levelling turn it
static void steer(const World& world, Flier& flier, Ball& ball, const PadInput& input) {
    const Vec3 relative = ball.vel - world.target.wind;
    const Vec3 forward = transform_vector(ball.transform, {0, 0, -1});
    const Vec3 side = transform_vector(ball.transform, {1, 0, 0});
    const Vec3 local_vel = inverse_vector(ball.transform, ball.vel);
    const float up_y = transform_vector(ball.transform, {0, 1, 0}).y;
    flier.air_speed = dot_fused(relative, forward);
    const bool two = world.target.game == Game::two;
    const bool steers = flier.state == FlierState::fly;
    float stick_x = steers ? static_cast<float>(input.stick_x) : 0;
    float stick_y = steers ? static_cast<float>(input.stick_y) : 0;
    if (two) {
        // decomp2: pilot2_flight_physics: a diagonal counts less, pulling up turns less, and slow or
        // fast the stick answers within bounds
        Angle diag = arc_tangent(std::fabs(stick_y), std::fabs(stick_x));
        diag = diag > 0x2000 ? static_cast<Angle>(0x4000 - diag) : diag;
        const float scale = 1.0f - 0.29289323f * static_cast<float>(diag) / 8192.0f;
        if (stick_y > 0) {
            stick_x *= scale;
            stick_y *= scale;
        }
        stick_y = static_cast<float>(stick_y - 0.25 * std::fabs(stick_x));
    }
    const float answers = two ? square_root(std::clamp(flier.air_speed, 0.20833333f, 1.2962962f))
                              : square_root(flier.air_speed);
    stick_x *= answers;
    stick_y *= answers;

    Quat turn = quat_from_axis({1, 0, 0}, to_angle((two ? -3.5 : -2.6) * stick_y));
    turn = multiply(turn, quat_from_axis({0, 0, 1}, to_angle((two ? -9.0 : -6.2) * stick_x)));
    turn = multiply(turn, quat_from_axis({0, 1, 0}, to_angle((two ? -2.0 : -1.0) * stick_x)));
    turn_by(ball, turn);
    if (flier.tumble > 0) {
        flier.tumble = static_cast<float>(flier.tumble * 0.985);
        turn_by(ball, quat_from_axis({1, 1, 1}, to_angle(flier.tumble * 10430.3779296875)));
    }
    turn = quat_from_axis({0, 1, 0}, to_angle(1800.0 * -local_vel.x));
    const float climb = static_cast<float>(local_vel.y * (0.05 * (21.0 - flier.spread)));
    turn = multiply(turn, quat_from_axis({1, 0, 0}, to_angle(5000.0 * climb)));
    turn = multiply(turn, quat_from_axis({0, 0, 1}, to_angle(400.0 * -side.y)));
    float nose = -forward.y;
    if (two && up_y < 0) { // upside down, it doesn't level the nose up
        nose = nose > 0 ? 0 : up_y < -0.5f ? nose * up_y : nose * (1.0f + 3.0f * up_y);
    }
    turn = multiply(turn, quat_from_axis({1, 0, 0}, to_angle((two ? 425.0 : 440.0) * nose)));
    turn_by(ball, turn);
}

// far out, back to the middle: a push, and the wind turns round for everyone
static void stay_near(World& world, Ball& ball) {
    Vec3 out = {ball.pos.x, 0, ball.pos.z};
    float past = static_cast<float>(length(out) - 2800.0);
    if (past <= 0) {
        return;
    }
    if (dot_fused(ball.pos, ball.vel) < 0) {
        past = static_cast<float>(past * 0.3);
    }
    normalize(out);
    ball.vel = ball.vel + scaled(out, 8e-05 * -past);
    world.target.wind = out * -world.target.wind_strength;
}

// decomp: pilot_flight_physics
static void fly(World& world, Flier& flier, Ball& ball, const PadInput& input) {
    const bool crashed = flier.state == FlierState::crash;
    if (!crashed && flier.spread < full_spread) {
        flier.spread = std::min(flier.spread + 1, full_spread);
    }
    Vec3 up = transform_vector(ball.transform, {0, 1, 0});
    const Vec3 relative = ball.vel - world.target.wind;
    steer(world, flier, ball, input);

    // lift, from the angle it meets the air at
    const Vec3 air = inverse_vector(ball.transform, relative);
    const Angle attack = arc_tangent(air.y, -air.z);
    flier.lift = -sine(attack * 2);
    if (attack > 0x4000 || attack < -0x4000) {
        flier.lift *= -1.0f;
    }
    flier.lift = static_cast<float>(
        (world.target.game == Game::two ? 0.11f : 0.1) *
        ((flier.spread / 20.0) * (flier.lift * (flier.air_speed * flier.air_speed))));
    up = up * flier.lift;

    ball.prev_pos = ball.pos;
    Vec3 force = {0, world.target.game == Game::two ? -0.0027222222f : -0.0054444443f, 0};
    if (!crashed) {
        // dragged to the wind's speed, much less forward and up than sideways
        Vec3 drag = inverse_vector(ball.transform, world.target.wind - ball.vel);
        drag.y = static_cast<float>(drag.y * 0.01);
        drag.z = static_cast<float>(drag.z * 0.01);
        drag = transform_vector(ball.transform, drag);
        force = force + scaled(drag, 0.0175) + up;
    }
    stay_near(world, ball);
    if (crashed) {
        ball.vel.x = static_cast<float>(ball.vel.x * 0.96);
        ball.vel.z = static_cast<float>(ball.vel.z * 0.96);
        force.y = -ball_gravity;
    }
    ball.vel = ball.vel + force;
}

// moves it and hits what is there. decomp: pilot_init_physball, pilot_collide_stage
static BallBody move(const World& world, const Stage& stage, const Flier& flier, Ball& ball) {
    ball.pos = ball.pos + ball.vel;
    BallBody body = make_body(ball);
    if (flier.state == FlierState::crash) {
        body.friction = 0.1f;
        body.bounce = 0.24f;
    } else if (flier.state == FlierState::fly) {
        body.friction = world.target.game == Game::two ? 0.025f : 0.03f;
    } else {
        body.friction = flier.power == TargetPower::stop   ? 0.9f
                        : flier.power == TargetPower::grip ? (world.target.game == Game::two ? 0.1f : 0.14f)
                        : world.target.game == Game::two   ? 0.025f
                                                           : 0.03f;
        body.bounce = flier.power == TargetPower::stop   ? 0.02f
                      : flier.power == TargetPower::grip ? 0.07f
                                                         : 0.24f;
    }
    collide_stage(world, stage, body);
    ball.pos = body.pos;
    ball.vel = body.vel;
    ball.on_ground = body.touched;
    ball.hit_speed = body.hit_speed;
    return body;
}

// against what it lies on
static float ground_speed(const World& world, const Ball& ball, const BallBody& body) {
    return length(ball.vel - carried(world, ball, body));
}

// decomp: pilot_ball_glide, pilot_glide_kinematics
static void glide(World& world, const Stage& stage, Flier& flier, int player) {
    Ball& ball = world.balls[player];
    fly(world, flier, ball, world.players[player].input);
    const BallBody body = move(world, stage, flier, ball);
    turn_ball(ball);
    if (!body.touched) {
        flier.slow_steps = 0;
        return;
    }
    const Vec3 normal =
        transform_vector(world.groups[body.hit_group].transform, body.hit_normal);
    if (flier.state == FlierState::fly && flier.spread >= full_spread &&
        (normal.y >= 0.8f || ball.pos.y <= 25)) {
        flier.state = FlierState::crash;
        flier.state_steps = 0;
        flier.spread = 16;
        add_target_cue(world, TargetCue::crash, player);
    } else if (flier.state == FlierState::crash) {
        const float speed = ground_speed(world, ball, body);
        flier.slow_steps = speed < 0.01 ? flier.slow_steps + 1 : flier.slow_steps;
        if (speed < 0.001 || flier.slow_steps > 60) {
            flier.state = FlierState::missed;
            add_target_cue(world, TargetCue::missed, player);
        }
    }
}

// decomp: get_coli_flags_score, pilot_score_landing
static int spot_points(const World& world, const Stage& stage, Vec3 pos) {
    const FloorHit floor = find_floor(world, stage, pos);
    if (!floor.hit) {
        return 15;
    }
    return floor.flags & 0x8000 ? floor.flags >> 1 & 0x3FFF : 0;
}

// on the ground: when has it stopped. decomp: pilot_fall_kinematics
static void settle(World& world, const Stage& stage, Flier& flier, const BallBody& body,
                   int player) {
    const Ball& ball = world.balls[player];
    const float speed = ground_speed(world, ball, body);
    if (flier.state == FlierState::landed) {
        if (speed > 0.03) {
            flier.state = FlierState::roll; // knocked
            flier.slow_steps = 0;
        } else {
            flier.points = spot_points(world, stage, ball.pos);
        }
        return;
    }
    if (speed < 0.01) {
        flier.slow_steps += 1;
    }
    const bool stops = flier.power == TargetPower::stop;
    if (flier.slow_steps > (stops ? 30 : 150) ||
        (speed < 0.0005 && flier.slow_steps > (stops ? 8 : 28))) {
        flier.state = FlierState::landed;
        flier.points = spot_points(world, stage, ball.pos);
        // only the first stop has its moment
        if (flier.done_steps == 0) {
            add_target_cue(world, TargetCue::landed, player);
        }
    } else if (flier.state == FlierState::drop) {
        flier.state = FlierState::roll;
        add_target_cue(world, TargetCue::touchdown, player);
    }
}

// decomp: pilot_ball_fall
static void fall(World& world, const Stage& stage, Flier& flier, int player) {
    Ball& ball = world.balls[player];
    if (flier.spread > 0) {
        flier.spread = static_cast<float>(flier.spread - (flier.sea_steps == 0 ? 1.0 : 0.4));
        if (flier.spread <= 0) {
            flier.spread = 0;
            add_target_cue(world, TargetCue::shut, player);
        }
    }
    ball.prev_pos = ball.pos;
    ball.vel.y -= ball_gravity;
    const BallBody body = move(world, stage, flier, ball);
    if (body.touched) {
        settle(world, stage, flier, body, player);
    } else {
        ball.vel = ball.vel + scaled(world.target.wind - ball.vel, 0.011);
        flier.slow_steps = 0;
    }
    spin_ball(world, ball, body);
    turn_ball(ball);
}

// in the water, and FALL OUT. decomp: pilot_update
static void sink(World& world, Flier& flier, int player) {
    Ball& ball = world.balls[player];
    if (ball.pos.y >= -0.2 && !flier.sunk) {
        flier.sea_steps = 0;
        return;
    }
    if (flier.sea_steps == 0) {
        add_target_cue(world, TargetCue::splash, player);
    } else if (flier.sea_steps == 10) {
        add_target_cue(world, TargetCue::bubbles, player);
    }
    flier.sea_steps = static_cast<std::uint16_t>(std::min(flier.sea_steps + 1, 0xFFFF));
    const float level = square_root(sum_of_squares(ball.vel.x, ball.vel.z));
    if (!flier.sunk &&
        ((level < 0.09259259259259259 && ball.pos.y < -5.0) || ball.pos.y < -60.0)) {
        flier.sunk = 1;
        add_target_cue(world, TargetCue::sunk, player);
    }
    ball.vel = scaled(ball.vel, flier.spread > 0 ? 0.98 : 0.95);
    if (ball.vel.y < 0) {
        ball.vel.y = static_cast<float>(ball.vel.y * (world.target.game == Game::two ? 0.85 : 0.9));
    }
}

Vec3 gate_plate(float steps) {
    const float t = std::clamp((steps - 150.0f) / 90.0f, 0.0f, 1.0f);
    return {0, 145.0f + 1.5f * t, 394};
}

float gate_door_slide(float steps) {
    return std::clamp(steps / 120.0f, 0.0f, 1.0f) * 3.2f;
}

// on the plate, with nothing to hit, till the gates are open. decomp2: pilot2_roll_kinematics
static void wait_at_gate(World& world, Ball& ball) {
    ball.prev_pos = ball.pos;
    ball.vel = {};
    ball.pos.y = gate_plate(static_cast<float>(world.target.gate_steps)).y + 0.5f;
    ball.transform.m[0][3] = ball.pos.x;
    ball.transform.m[1][3] = ball.pos.y;
    ball.transform.m[2][3] = ball.pos.z;
    ball.on_ground = 1;
}

void step_flier(World& world, const Stage& stage, int player) {
    Flier& flier = world.target.fliers[player];
    Ball& ball = world.balls[player];
    ball.prev_transform = ball.transform;
    ball.was_on_ground = ball.on_ground;
    ball.on_ground = 0;
    ball.hit_speed = 0;
    const bool gated = world.target.game == Game::two && world.target.gate_steps <= gate_open_steps;
    switch (flier.state) {
    case FlierState::ramp:
        if (gated) {
            wait_at_gate(world, ball);
        } else {
            roll_ball(world, stage, ball);
        }
        break;
    case FlierState::fly:
    case FlierState::crash:
        glide(world, stage, flier, player);
        ball.steps += 1;
        break;
    case FlierState::drop:
    case FlierState::roll:
    case FlierState::landed:
        fall(world, stage, flier, player);
        ball.steps += 1;
        break;
    case FlierState::missed:
        ball.prev_pos = ball.pos;
        ball.vel = {};
        break;
    }
    sink(world, flier, player);
    // decomp: pilot_check_stall
    flier.stall = flier.state == FlierState::fly && flier.air_speed < (world.target.game == Game::two ? 0.18518518 : 0.3055555555555555) &&
                  flier.sea_steps == 0;

    // the monkey lies along the open ball. decomp: pilot_ape_thread
    ball.heading = find_heading(ball);
    if (flier.spread > 0) {
        Mtx lying = ball.transform;
        rotate_y(lying, -0x4000);
        ball.monkey = to_quat(lying);
    } else if (world.target.phase >= TargetPhase::play) {
        step_monkey(world, stage, ball);
    }
}

// balls knock each other away; alike, so they trade speeds
void bump_fliers(World& world) {
    const auto& fliers = world.target.fliers;
    for (int i = 0; i < max_players; ++i) {
        for (int j = i + 1; j < max_players; ++j) {
            if (!fliers[i].in || !fliers[j].in || fliers[i].sunk || fliers[j].sunk) {
                continue;
            }
            Ball& a = world.balls[i];
            Ball& b = world.balls[j];
            Vec3 apart = b.pos - a.pos;
            const float far = normalize(apart);
            const float into = dot(a.vel - b.vel, apart);
            if (far >= 2 * ball_radius || far < tiny) {
                continue;
            }
            const bool a_stuck = fliers[i].state == FlierState::missed;
            const bool b_stuck = fliers[j].state == FlierState::missed;
            const Vec3 push = apart * ((2 * ball_radius - far) * 0.5f);
            a.pos = a_stuck ? a.pos : a.pos - push;
            b.pos = b_stuck ? b.pos : b.pos + push;
            if (into > 0) {
                const Vec3 kick = apart * (into * (world.target.game == Game::two ? 0.75f : 0.9f));
                a.vel = a_stuck ? a.vel : a.vel - kick;
                b.vel = b_stuck ? b.vel : b.vel + kick;
                if (into > 0.05f) {
                    add_cue(world, CueKind::target, i, static_cast<int>(TargetCue::bump), a.pos);
                }
            }
        }
    }
}
