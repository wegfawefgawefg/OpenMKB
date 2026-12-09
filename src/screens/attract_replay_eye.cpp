// The replays' camera 48 (both games): an eye held still in the anim group of the goal the run went
// into, near it, at a random zoom, the look chasing the ball until the eye's own motion turns; and
// game 2's focus blur while it plays (drawn by view/focus_blur.cpp).
#include "screens/attract_replay.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "stage/stage.hpp"
#include "world/step.hpp"

#include <algorithm>
#include <cmath>

static constexpr int original_fov = 0x2AAA; // sub28.unk32: DEGREES_TO_S16(60)
static constexpr std::uint16_t flag_goal = 1 << 0;

static float random_float(ReplayShelf& shelf) {
    return static_cast<float>(next_replay_random(shelf)) / 32767.0f; // RAND_FLOAT
}

static Angle to_angle(float value) {
    return static_cast<Angle>(static_cast<int>(value));
}

// the eye's space: its group's, moved to the goal and squared with the world
static Mtx eye_space(const World& world, const ReplayEye& eye, bool before) {
    const GroupPose& pose = world.groups[static_cast<std::size_t>(eye.group)];
    const Mtx& group = before ? pose.prev_transform : pose.transform;
    if (eye.goal < 0) {
        return group;
    }
    return translation(transform_point(group, eye.goal_pos));
}

// decomp: mathutil_vec_dot_normalized_safe
static float dot_normalized_safe(Vec3 a, Vec3 b) {
    if (sum_of_squares(a) * sum_of_squares(b) <= tiny) {
        return 0;
    }
    return dot_normalized(a, b);
}

// the stage's goals in one list, as its stage file's own (each group's goals are a run of it)
static bool find_goal(const Stage& stage, int index, Vec3& pos) {
    for (const AnimGroup& group : stage.groups) {
        if (index < static_cast<int>(group.goals.size())) {
            pos = group.goals[static_cast<std::size_t>(index)].pos;
            return true;
        }
        index -= static_cast<int>(group.goals.size());
    }
    return false;
}

// decomp: camera_func_48
void start_fixed_eye(AttractReplay& replay, ReplayShelf& shelf, const BuiltinReplay& recorded, const Stage& stage,
                     const World& world, PlayCamera& camera, const Ball& ball) {
    camera = {};
    camera.state = CameraState::fall_out;
    ReplayEye& eye = replay.eye;
    eye = {};
    Vec3 goal_pos;
    const int groups = std::min(static_cast<int>(stage.groups.size()), static_cast<int>(max_groups));
    const bool goal = (recorded.flags & flag_goal) && recorded.goal >= 0 && recorded.goal_group >= 0 &&
                      recorded.goal_group < groups && find_goal(stage, recorded.goal, goal_pos);
    Vec3 at;
    if (!goal) {
        // no goal: anywhere 20 to 40 from the world's middle
        at.x = static_cast<float>(random_float(shelf) - 0.5);
        at.y = 0.25f;
        at.z = static_cast<float>(random_float(shelf) - 0.5);
        at = with_length(at, static_cast<float>(random_float(shelf) * 20.0 + 20.0));
    } else {
        // 20 to 60 from the goal, as far as the ball is, and up
        eye.group = recorded.goal_group;
        eye.goal = recorded.goal;
        eye.goal_pos = goal_pos;
        at = goal_pos;
        const Vec3 ball_local = inverse_point(world.groups[static_cast<std::size_t>(eye.group)].transform, ball.pos);
        const float away = std::clamp(distance(at, ball_local), 20.0f, 60.0f);
        Vec3 off;
        off.x = static_cast<float>(random_float(shelf) - 0.5);
        off.y = 0.0001f;
        off.z = static_cast<float>(random_float(shelf) - 0.5);
        off = with_length(off, away);
        off.y = static_cast<float>(away * (random_float(shelf) * 0.5 + 0.5));
        if (eye.group != 0) {
            at = off;
        } else {
            at.x = static_cast<float>(off.x + (at.x + ball_local.x) * 0.5 - at.x);
            at.y = static_cast<float>(off.y + (at.y + ball_local.y) * 0.5 - at.y);
            at.z = static_cast<float>(off.z + (at.z + ball_local.z) * 0.5 - at.z);
        }
    }
    eye.eye = at;

    // a zoom, and the ball framed off the middle by up to half of it
    Mtx space = eye_space(world, eye, false);
    const float fov = static_cast<float>(original_fov) * (random_float(shelf) + 0.1f);
    rotate_y(space, to_angle(fov * (random_float(shelf) - 0.5f)));
    rotate_x(space, to_angle(fov * (random_float(shelf) - 0.5f)));
    eye.look = inverse_point(space, ball.pos);
    eye.look_vel = inverse_vector(space, ball.vel);

    space = eye_space(world, eye, false);
    camera.eye = transform_point(space, eye.eye);
    camera.look_at = transform_point(space, eye.look);
    eye.settle = static_cast<int>((random_float(shelf) + 0.5f) * 15.0f);
    const Vec3 moved = camera.eye - transform_point(eye_space(world, eye, true), eye.eye);
    camera.eye_vel = moved;
    eye.motion = moved;
    eye.held = true;
    eye.fov = static_cast<std::int16_t>(static_cast<int>(fov));
    replay.camera = ReplayCamera::fixed;
    follow_fixed_eye(eye, world, camera, ball);
}

// decomp: camera_func_49
void follow_fixed_eye(ReplayEye& eye, const World& world, PlayCamera& camera, const Ball& ball) {
    const Vec3 ahead = {static_cast<float>(ball.pos.x + ball.vel.x * 12.0),
                        static_cast<float>(ball.pos.y + ball.vel.y * 12.0),
                        static_cast<float>(ball.pos.z + ball.vel.z * 12.0)};
    if (eye.held) {
        // the eye rides its space; the look chases the ball a little ahead, in that space
        const Mtx space = eye_space(world, eye, false);
        Vec3 was = camera.eye;
        camera.eye = transform_point(space, eye.eye);
        camera.eye_vel = camera.eye - was;
        Vec3& vel = eye.look_vel;
        vel = {static_cast<float>(vel.x * 0.92), static_cast<float>(vel.y * 0.92), static_cast<float>(vel.z * 0.92)};
        const Vec3 to = inverse_point(space, ahead);
        // the original takes the new x off all three
        vel.x = static_cast<float>(vel.x + (to.x - eye.look.x - vel.x) * 0.01);
        vel.y = static_cast<float>(vel.y + (to.y - eye.look.y - vel.x) * 0.01);
        vel.z = static_cast<float>(vel.z + (to.z - eye.look.z - vel.x) * 0.01);
        eye.look = eye.look + vel;
        was = camera.look_at;
        camera.look_at = transform_point(space, eye.look);
        eye.look_world_vel = camera.look_at - was;
        // let go once the space's motion turns away from how it started
        const Vec3 moved = transform_point(space, eye.eye) - transform_point(eye_space(world, eye, true), eye.eye);
        if (eye.settle > 0) {
            eye.settle -= 1;
            eye.motion = moved;
        } else if (dot_normalized_safe(moved, eye.motion) < 0.4f) {
            eye.held = false;
        }
    } else {
        // let go: the eye coasts to a stop, the look still chases
        camera.eye_vel = {camera.eye_vel.x * 0.96f, camera.eye_vel.y * 0.92f, camera.eye_vel.z * 0.96f};
        camera.eye = camera.eye + camera.eye_vel;
        Vec3& vel = eye.look_world_vel;
        vel = {static_cast<float>(vel.x * 0.92), static_cast<float>(vel.y * 0.92), static_cast<float>(vel.z * 0.92)};
        vel.x = static_cast<float>(vel.x + (ahead.x - camera.look_at.x - vel.x) * 0.01);
        vel.y = static_cast<float>(vel.y + (ahead.y - camera.look_at.y - vel.x) * 0.01);
        vel.z = static_cast<float>(vel.z + (ahead.z - camera.look_at.z - vel.x) * 0.01);
        camera.look_at = camera.look_at + vel;
    }
    face(camera, camera.look_at - camera.eye);
}

static float tan_half(int fov) {
    const int half = fov >> 1;
    return sine(half) / cosine(half);
}

// decomp2: rend_efc_focus_main: blurred by how fast the zoom and the distance to the look change, on
// for a camera 48 until a draw of 0.95 or more turns it off for the rest of it
void step_replay_focus(ReplayFocus& focus, ReplayShelf& shelf, bool fixed, int fov, const PlayCamera& camera) {
    if (!fixed) {
        focus.off = true;
        focus.waiting = true;
    } else if (!focus.waiting) {
        focus.off = true;
    } else if (random_float(shelf) < 0.95f) {
        focus.off = false;
    } else {
        focus.waiting = false;
        focus.off = true;
    }
    focus.blur = static_cast<float>(512.0 * std::fabs(tan_half(focus.fov) - tan_half(fov)));
    focus.fov = fov;
    const float dist = distance(camera.eye, camera.look_at);
    const float delta = focus.dist - dist;
    focus.blur = static_cast<float>(focus.blur + 64.0 * std::fabs(focus.dist_delta - delta));
    focus.dist = dist;
    focus.dist_delta += (delta - focus.dist_delta) * 0.2f;
    focus.blur -= 0.25f;
}
