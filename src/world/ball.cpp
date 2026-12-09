#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "world/collide.hpp"
#include "world/step.hpp"

// decomp: ball_func_3
void start_drop(Ball& ball, const Stage& stage, int steps) {
    const float left = static_cast<float>(steps);
    const float slope = (stage.start.y - ball.pos.y) / left;
    ball.prev_pos = ball.pos;
    ball.vel = {0, static_cast<float>(ball_gravity * left * 0.5 + slope), 0};
    ball.rot = {0x2000, static_cast<Angle>(stage.start_rot.y - 0x4000), 0};
    ball.transform = translation(ball.pos);
    rotate_y(ball.transform, ball.rot.y);
    rotate_x(ball.transform, ball.rot.x);
    rotate_z(ball.transform, ball.rot.z);
    ball.prev_transform = ball.transform;
    ball.state = BallState::play;
}

static Mtx tilt_mtx(const Player& player) {
    Mtx m = identity();
    rotate_x(m, player.tilt_x);
    rotate_z(m, player.tilt_z);
    return m;
}

// a ball rolling towards the camera feels less gravity. decomp: handle_ball_linear_kinematics
static float towards_camera_gravity(const Ball& ball, Angle camera_yaw) {
    const float squares = sum_of_squares(ball.vel.x, ball.vel.z);
    if (!(squares > tiny)) {
        return 1;
    }
    const float by = static_cast<float>(1.0 / square_root(squares));
    const float x = ball.vel.x * by;
    const float z = ball.vel.z * by;
    const float away = -sine(camera_yaw) * x + -cosine(camera_yaw) * z;
    return away < 0 ? static_cast<float>(-away * -0.65 + 1.0) : 1.0f;
}

// decomp: handle_ball_linear_kinematics. `how_to`: the attract loop's how-to, where the original
// leaves out the lighter gravity towards the camera (gameSubmode SMD_ADV_INFO_MAIN, game 2's 14)
static BallBody move_ball(World& world, const Stage& stage, Ball& ball, bool how_to) {
    const Player& player = world.players[ball.player];
    float gravity = -ball_gravity;
    if (ball.rising) {
        gravity = -gravity;
    } else if (ball.state == BallState::goal) {
        gravity = 0;
    }
    if (ball.state == BallState::play && ball.was_on_ground && !how_to) {
        gravity *= towards_camera_gravity(ball, player.camera.rot.y);
    }
    ball.vel = ball.vel + inverse_vector(tilt_mtx(player), {0, gravity, 0});
    ball.prev_pos = ball.pos;
    ball.pos = ball.pos + ball.vel;

    BallBody body = make_body(ball);
    if (stage.game == Game::two) {
        push_seesaws(world, stage, body);
    }
    collide_stage(world, stage, body);
    ball.pos = body.pos;
    ball.vel = body.vel;
    ball.on_ground = body.touched;
    ball.hit_speed = body.hit_speed;
    return body;
}

// how the point it touches was carried along by the group this step. decomp: ball_8003BBF4
Vec3 carried(const World& world, const Ball& ball, const BallBody& body) {
    const GroupPose& pose = world.groups[body.hit_group];
    const Vec3 point = transform_point(pose.transform, body.hit_point);
    const Vec3 normal = transform_vector(pose.transform, body.hit_normal);
    const Vec3 to = point - ball.pos;
    const Vec3 at = {ball.pos.x + to.x * normal.x, ball.pos.y + to.y * normal.y,
                     ball.pos.z + to.z * normal.z};
    const Vec3 was = transform_point(pose.prev_transform, inverse_point(pose.transform, at));
    return at - was;
}

// the part of the movement along the surface is slowed. decomp: ball_8003BD68
static void drag_along(Ball& ball, Vec3 moved, Vec3 normal) {
    const Vec3 into = normal * dot_fused(moved, normal);
    const Vec3 slower = {static_cast<float>(into.x + (moved.x - into.x) * 0.92),
                         static_cast<float>(into.y + (moved.y - into.y) * 0.92),
                         static_cast<float>(into.z + (moved.z - into.z) * 0.92)};
    ball.vel = ball.vel + (slower - moved);
}

// decomp: handle_ball_rotational_kinematics
void spin_ball(const World& world, Ball& ball, const BallBody& body) {
    const bool in_goal = ball.state == BallState::goal;
    const bool floating = in_goal && !ball.rising;
    const bool two = body.game == Game::two;
    const bool rolls = in_goal || two ? body.hit_speed < 0 : body.touched;
    if (!rolls) {
        if (floating) {
            ball.vel = {static_cast<float>(ball.vel.x * 0.95),
                        static_cast<float>(ball.vel.y * 0.95),
                        static_cast<float>(ball.vel.z * 0.95)};
            if (ball.spin.w > 0.99971997737884521f) {
                ball.spin = {0, 0, 0, 1};
            } else {
                ball.spin.w /= 0.95f;
                ball.spin.x *= 0.95f;
                ball.spin.y *= 0.95f;
                ball.spin.z *= 0.95f;
            }
        }
        return;
    }
    Vec3 moved = ball.pos - ball.prev_pos;
    if ((!in_goal || two) && body.hit_group > 0) {
        moved = moved - carried(world, ball, body);
    }
    const Vec3 normal = transform_vector(world.groups[body.hit_group].transform, body.hit_normal);
    Mtx turned = identity();
    rotate_y(turned, ball.rot.y);
    rotate_x(turned, ball.rot.x);
    rotate_z(turned, ball.rot.z);
    const Vec3 to_floor = inverse_vector(turned, (-normal) * body.radius);
    Vec3 axis = cross(to_floor, inverse_vector(turned, -moved));
    if (floating) {
        drag_along(ball, moved, body.hit_normal);
    }
    if (length(axis) != 0) {
        const float amount = normalize(axis);
        const float radians =
            (amount * 2.0f) / (body.radius * body.radius * 3.14159265358979323846f);
        ball.spin = quat_from_axis(axis, to_angle(radians * 10430.3779296875));
    }
}

// decomp: update_ball_ape_transform
void turn_ball(Ball& ball) {
    Mtx spin = to_mtx(ball.spin);
    normalize_axes(spin);
    ball.transform = multiply(ball.transform, spin);
    ball.transform.m[0][3] = ball.pos.x;
    ball.transform.m[1][3] = ball.pos.y;
    ball.transform.m[2][3] = ball.pos.z;
    ball.rot = to_angles(ball.transform);
}

void roll_ball(World& world, const Stage& stage, Ball& ball) {
    roll_ball_body(world, stage, ball);
}

static BallBody roll_ball_body(World& world, const Stage& stage, Ball& ball, bool how_to) {
    const BallBody body = move_ball(world, stage, ball, how_to);
    spin_ball(world, ball, body);
    turn_ball(ball);
    ball.steps += 1;
    return body;
}

BallBody roll_ball_body(World& world, const Stage& stage, Ball& ball) {
    return roll_ball_body(world, stage, ball, false);
}

// decomp: ev_ball_main
static void step_ball(World& world, const Stage& stage, Ball& ball, bool how_to) {
    ball.prev_transform = ball.transform;
    ball.was_on_ground = ball.on_ground;
    ball.on_ground = 0;
    ball.hit_speed = 0;
    if (ball.state_steps < 0xFFFF && (ball.fell_out || ball.state == BallState::goal)) {
        ball.state_steps += 1;
    }
    switch (ball.state) {
    case BallState::waiting:
        break;
    case BallState::drop_in:
        start_drop(ball, stage, drop_in_steps - 1);
        break;
    case BallState::goal:
        if (ball.state_steps == 1) {
            ball.spin = {0, 0, 0, 1};
        }
        // the how-to's monkey cheers on (its goal motion 4): the script lifts it at 90
        if (ball.state_steps == rise_steps && !how_to) {
            ball.rising = 1;
            add_cue(world, CueKind::goal_rise, ball.player, 0, ball.pos);
        }
        roll_ball_body(world, stage, ball, how_to);
        break;
    case BallState::play:
        roll_ball_body(world, stage, ball, how_to);
        break;
    }
    ball.heading = find_heading(ball);
}

void step_ball(World& world, const Stage& stage, Ball& ball) {
    step_ball(world, stage, ball, false);
}

void step_how_to_ball(World& world, const Stage& stage, Ball& ball) {
    step_ball(world, stage, ball, true);
}
