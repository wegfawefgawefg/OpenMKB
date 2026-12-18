// decomp2: mini_fight_11.c fight_hud_letterbox_*. As a round opens, two bars at the top and two at the
// bottom: the screen behind them in grey, brightened bluish, fading away 15 steps in; in a sudden
// death's count down, darkened blue instead.
#include "view/fight_view.hpp"

#include <algorithm>
#include <cmath>

// the bars' tops and bottoms on the 640x480 screen
static constexpr float bars[4][2] = {{0, 24}, {28, 32}, {448, 452}, {456, 480}};

struct Letterbox {
    float mul[4]; // 0 to 255
    float add[3];
};

static float ease(float from, float to, float rate, int steps) {
    return to + (from - to) * std::pow(1 - rate, static_cast<float>(steps));
}

// shown for `shown` steps from `start`, then hidden for `hidden` steps. decomp2: fight_hud_letterbox_main
static Letterbox run(const Letterbox& start, const float mul[4], const float add[3], int shown, int hidden) {
    static constexpr float add_rates[3] = {0.08f, 0.081f, 0.082f};
    Letterbox box{};
    for (int c = 0; c < 3; ++c) {
        box.mul[c] = ease(ease(start.mul[c], mul[c], 0.1f, shown), 255, 0.1f, hidden);
        box.add[c] = ease(ease(start.add[c], add[c], add_rates[c], shown), -1, add_rates[c], hidden);
    }
    box.mul[3] = ease(ease(start.mul[3], mul[3], 0.2f, shown), -1, 0.04f, hidden);
    return box;
}

// what the bars are this step, if any. decomp2: fight_round_init, fight_intro, fight_sudden_death_*
static bool letterbox_now(const Fight& fight, float steps, Letterbox& box) {
    static constexpr Letterbox opening = {{0, 0, 0, 0}, {384, 384, 384}};
    static constexpr float intro_mul[4] = {255, 255, 255, 255};
    static constexpr float intro_add[3] = {128, 128, 255};
    static constexpr float sudden_mul[4] = {76, 76, 112, 192};
    static constexpr float sudden_add[3] = {0, 0, 0};
    const int at = static_cast<int>(steps);
    if (fight.phase == FightPhase::intro) {
        box = run(opening, intro_mul, intro_add, std::min(at, 15), std::max(0, at - 15));
        return true;
    }
    if (fight.phase == FightPhase::sudden_countdown) {
        const Letterbox before = run(opening, intro_mul, intro_add, 15, 600);
        box = run(before, sudden_mul, sudden_add, std::min(at, 120), std::max(0, at - 120));
        return true;
    }
    return false;
}

void add_fight_letterbox(const World& world, float part, float aspect, Scene& scene) {
    const Fight& fight = world.fight;
    if (fight.game != Game::two) {
        return;
    }
    Letterbox box{};
    if (!letterbox_now(fight, static_cast<float>(fight.steps) + part, box) || box.mul[3] <= 0) {
        return;
    }
    const auto u8 = [](float v) { return std::clamp(v, 0.0f, 255.0f) / 255; };
    // in the camera's space, just past the near plane
    const float depth = scene.near_z * 2;
    const float half_h = depth * std::tan(scene.fov_y * 3.14159265f / 360);
    const float half_w = half_h * aspect;
    const auto camera_at = [&](float sx, float sy) {
        return Vec3{(sx / 320 - 1) * half_w, (1 - sy / 240) * half_h, -depth};
    };
    // the grey copy times the colour, plus what is added: one or the other is plain at any step
    const bool adds = box.add[0] > 0 || box.add[1] > 0 || box.add[2] > 0;
    for (const auto& bar : bars) {
        Quad& quad = scene.quads.emplace_back();
        quad.texture = screen_whole;
        quad.depth_test = false;
        quad.grey = true;
        quad.grey_adds = adds;
        quad.blend = SpriteBlend::alpha;
        quad.colour = adds ? Colour{u8(box.add[0]), u8(box.add[1]), u8(box.add[2]), u8(box.mul[3])}
                           : Colour{u8(box.mul[0]), u8(box.mul[1]), u8(box.mul[2]), u8(box.mul[3])};
        const float corners[4][2] = {{0, bar[0]}, {640, bar[0]}, {640, bar[1]}, {0, bar[1]}};
        for (int i = 0; i < 4; ++i) {
            quad.corners[i] = camera_at(corners[i][0], corners[i][1]);
            quad.uv[i][0] = scene.rect[0] + corners[i][0] / 640 * scene.rect[2];
            quad.uv[i][1] = scene.rect[1] + corners[i][1] / 480 * scene.rect[3];
        }
    }
}
