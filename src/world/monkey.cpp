#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "world/collide.hpp"
#include "world/step.hpp"

inline constexpr float still = 0.00027777777f; // a step

// decomp: ball_ape_yang
Angle find_heading(const Ball& ball) {
    const Vec3 forward = transform_vector(to_mtx(ball.monkey), {-1, 0, 0});
    const int facing = arc_tangent(forward.x, forward.z) - 32768;
    const int going = arc_tangent(ball.vel.x, ball.vel.z) - 32768;
    const float speed = square_root(sum_of_squares(ball.vel.x, ball.vel.z));
    // the faster, the more it is where the ball goes and not where the monkey faces
    float share = 1;
    if (speed < 0.23148148148148145) {
        share = 0;
    } else if (speed < 0.37037037037037035) {
        share = static_cast<float>((speed - 0.23148148148148145) / 0.1388888888888889);
    }
    const Angle apart = static_cast<Angle>(going - facing);
    return to_angle(static_cast<float>(facing) + static_cast<float>(apart) * share);
}

// the turn of the ball this step. decomp: ball_post_update
static Quat ball_turn(const Ball& ball) {
    // judged by the axis that turned most
    const Vec3 axes[3] = {{0, 1, 0}, {1, 0, 0}, {0, 0, 1}};
    Vec3 was = {}, now = {};
    float least = 0;
    for (int i = 0; i < 3; ++i) {
        const Vec3 axis_was = transform_vector(ball.prev_transform, axes[i]);
        const Vec3 axis_now = transform_vector(ball.transform, axes[i]);
        const float same = dot_normalized(axis_was, axis_now);
        if (i == 0 || least > same) {
            least = same;
            was = axis_was;
            now = axis_now;
        }
    }
    if (least > -0.9998f && least < 0.9998f) {
        return quat_between(was, now);
    }
    return {0, 0, 0, 1};
}

// how far the ball's lowest point has moved this step. decomp: ball_post_update
static float rolled(const Ball& ball) {
    const Vec3 lowest = inverse_vector(ball.transform, {0, -ball_radius, 0});
    Vec3 was = transform_vector(ball.prev_transform, lowest);
    was.y += ball_radius;
    return length(was);
}

// carried round by the ball, then stands up. decomp: u_ball_something_with_ape_rotation
static Mtx stand_up(const Ball& ball, Mtx stance) {
    Quat turn = ball_turn(ball);
    turn.w /= 0.65f;
    turn.x *= 0.65f;
    turn.y *= 0.65f;
    turn.z *= 0.65f;
    normalize(turn);
    stance = multiply(to_mtx(turn), stance);
    normalize_axes(stance);
    if (turn.w < 0.9941f) {
        return stance;
    }
    const Vec3 up = inverse_vector(stance, {0, 1, 0});
    const float leaning = 1.0f - dot_normalized(up, {0, 1, 0});
    Quat righting;
    if (leaning > 0.01f) {
        const Vec3 axis = leaning > 1.999f ? Vec3{1, 0, 0} : cross({0, 1, 0}, up);
        righting = quat_from_axis(axis, 0x38E);
    } else {
        righting = quat_between({0, 1, 0}, up);
    }
    normalize(righting);
    Mtx m = to_mtx(righting);
    normalize_axes(m);
    return multiply(stance, m);
}

// turns to where the ball goes. decomp: u_ball_something_with_walking_speed
static Mtx face_travel(const Ball& ball, const Mtx& stance) {
    Vec3 vel = {ball.vel.x, 0, ball.vel.z};
    if (length(vel) < still) {
        return stance;
    }
    normalize(vel);
    vel = inverse_vector(stance, vel);
    Quat turn;
    if (vel.x > -0.992f) {
        const Vec3 axis =
            1.0f - vel.x > 9.9999999392252903e-09f ? cross({-1, 0, 0}, vel) : Vec3{0, 1, 0};
        turn = quat_from_axis(axis, 0x2D8);
    } else {
        turn = quat_between({-1, 0, 0}, vel);
    }
    Mtx m = to_mtx(turn);
    normalize_axes(m);
    return multiply(stance, m);
}

// falling: face up. decomp: ape_tilt_left_side_up
static Mtx face_up(const Mtx& stance) {
    const Vec3 forward = transform_vector(stance, {-1, 0, 0});
    Quat turn;
    if (forward.y < 0.99f) {
        turn = quat_from_axis(cross(forward, {0, 1, 0}), 0x38E);
    } else {
        turn = quat_between(forward, {0, 1, 0});
    }
    Mtx m = to_mtx(turn);
    normalize_axes(m);
    return multiply(m, stance);
}

// decomp: u_ball_ape_thread
void step_monkey(const World& world, const Stage& stage, Ball& ball) {
    const bool falling =
        ball.vel.y < -0.16203702986240387f && !find_floor(world, stage, ball.pos).hit;
    Mtx stance = to_mtx(ball.monkey);
    normalize_axes(stance);
    if (ball.state == BallState::goal || (!falling && !(rolled(ball) < still))) {
        stance = face_travel(ball, stand_up(ball, stance));
    } else if (falling) {
        stance = face_up(stance);
    }
    ball.monkey = to_quat(stance);
}
