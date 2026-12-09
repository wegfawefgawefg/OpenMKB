// The camera before Extra or Master: round and round the ball, swinging up and down and in and out.
#include "view/extra_view.hpp"
#include "world/step.hpp"

#include <cmath>

// decomp: camera_func_51
bool extra_intro_camera(const World& world, int player, float alpha, Mtx& camera) {
    if (world.screen != Screen::stage || world.end != StageEnd::extra_intro) {
        return false;
    }
    const Ball* ball = find_ball(world, player);
    if (!ball) {
        return false;
    }
    // its clock counts the steps really taken from 1
    const float timer = static_cast<float>(world.end_steps) + alpha;
    const float swing = std::cos(timer * 128 * (6.28318531f / 65536));
    const int yaw = static_cast<int>(timer * 256);
    const int pitch = static_cast<int>(swing * 4096);
    const Vec3 look_at = ball->pos + Vec3{0, 0.4f, 0};
    Mtx at = translation(look_at);
    rotate_y(at, yaw);
    rotate_x(at, pitch);
    const Vec3 eye = transform_point(at, {0, 0, swing * 1.5f + 3.5f});
    camera = identity();
    rotate_x(camera, -pitch);
    rotate_y(camera, -yaw);
    translate(camera, -eye);
    return true;
}
