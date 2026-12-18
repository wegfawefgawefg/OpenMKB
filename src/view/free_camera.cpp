// The free camera: this machine's own eye, flown anywhere (free_camera.hpp).
#include "view/free_camera.hpp"

#include "math/mtx.hpp"
#include "render/frame.hpp"

#include <algorithm>
#include <cmath>

static constexpr float walk_speed = 12;  // units a second
static constexpr float fast_speed = 70;  // with fast held
static constexpr float ease_rate = 10;   // how quickly it reaches the speed it's pushed to, a second
static constexpr float most_pitch = 1.55f; // radians up or down: never quite straight, so the turn stays sane
static constexpr float wide_far = 400000; // its far plane: a stage seen from well outside it stays whole
static constexpr float to_radians = 3.14159265f / 180;
static constexpr float roll_ease_rate = 4; // the game camera's roll, taken on entry, goes level this quickly

static float dot3(Vec3 a, Vec3 b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

static Vec3 forward_of(const FreeCamera& free) {
    const float level = std::cos(free.pitch);
    return {-std::sin(free.yaw) * level, std::sin(free.pitch), -std::cos(free.yaw) * level};
}

static Vec3 right_of(const FreeCamera& free) {
    return {std::cos(free.yaw), 0, -std::sin(free.yaw)};
}

// eye, yaw and pitch from the game's camera; its roll is left behind
static void take_game(FreeCamera& free) {
    if (!free.seen_game) {
        return;
    }
    free.eye = inverse_point(free.game, {0, 0, 0});
    Vec3 forward = {-free.game.m[2][0], -free.game.m[2][1], -free.game.m[2][2]};
    const float size = std::sqrt(dot3(forward, forward));
    if (size > 0) {
        forward = forward * (1 / size);
    }
    free.yaw = std::atan2(-forward.x, -forward.z);
    free.pitch = std::clamp(std::asin(std::clamp(forward.y, -1.0f, 1.0f)), -most_pitch, most_pitch);
    // its roll (a fly-in's spin): kept at first so entering doesn't jump, then eased level
    const Vec3 right = right_of(free);
    const Vec3 ahead = forward_of(free);
    const Vec3 up = {right.y * ahead.z - right.z * ahead.y, right.z * ahead.x - right.x * ahead.z,
                     right.x * ahead.y - right.y * ahead.x};
    const Vec3 game_right = {free.game.m[0][0], free.game.m[0][1], free.game.m[0][2]};
    free.roll = std::atan2(dot3(game_right, up), dot3(game_right, right));
    free.fov_y = free.game_fov_y;
    free.velocity = {0, 0, 0};
}

void free_camera_start(FreeCamera& free) {
    free.on = true;
    free.scene_paused = false;
    free.hud_hidden = false;
    free.mouse_x = free.mouse_y = 0;
    take_game(free);
}

void free_camera_reset(FreeCamera& free) {
    take_game(free);
}

void fly_free_camera(FreeCamera& free, const FreeControls& controls, float seconds) {
    if (!free.on) {
        return;
    }
    free.roll *= std::exp(-roll_ease_rate * seconds);
    free.yaw += controls.turn_side * to_radians;
    free.pitch = std::clamp(free.pitch + controls.turn_up * to_radians, -most_pitch, most_pitch);
    // along where it looks, across it level, and straight up
    const Vec3 forward = forward_of(free);
    const Vec3 right = right_of(free);
    const float speed = controls.fast ? fast_speed : walk_speed;
    const Vec3 wanted = (forward * controls.forward + right * controls.right + Vec3{0, 1, 0} * controls.up) * speed;
    const float ease = 1 - std::exp(-ease_rate * seconds);
    free.velocity = free.velocity + (wanted - free.velocity) * ease;
    free.eye = free.eye + free.velocity * seconds;
}

Mtx free_camera_matrix(const FreeCamera& free) {
    const Vec3 forward = forward_of(free);
    const Vec3 level = right_of(free);
    const Vec3 level_up = {level.y * forward.z - level.z * forward.y, level.z * forward.x - level.x * forward.z,
                           level.x * forward.y - level.y * forward.x};
    // turned about where it looks by the roll left from the game's camera
    const float c = std::cos(free.roll), s = std::sin(free.roll);
    const Vec3 right = level * c + level_up * s;
    const Vec3 up = level_up * c - level * s;
    const Vec3 back = -forward;
    Mtx m;
    const Vec3 rows[3] = {right, up, back};
    for (int i = 0; i < 3; ++i) {
        m.m[i][0] = rows[i].x;
        m.m[i][1] = rows[i].y;
        m.m[i][2] = rows[i].z;
        m.m[i][3] = -dot3(rows[i], free.eye);
    }
    return m;
}

void free_camera_take(FreeCamera& free, Scene& scene) {
    if (!free.on) {
        free.game = scene.camera;
        free.game_fov_y = scene.fov_y;
        free.seen_game = true;
        return;
    }
    scene.camera = free_camera_matrix(free);
    scene.fov_y = free.fov_y;
    scene.far_z = std::max(scene.far_z, wide_far);
}
