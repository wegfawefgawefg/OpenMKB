// A photograph: the screen copied once in grey drops onto the screen in a pale border, tinted sepia
// as it darkens, tilting as it falls and bouncing off the glass. decomp2: scnplay_fx.c PHOTOGRAPH
// (fn_1_14DAE0 ..). And a still: the screen copied once in grey over the whole screen, slowly
// zooming in, tinted from orange to dark brown. decomp2: MONOTONE (fn_1_14E49C ..)
#include "math/mtx.hpp"
#include "view/cutscene.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

// decomp2: softFxNames
enum : int {
    fx_photograph = 39,
    fx_monotone = 41,
};

// decomp2: fn_1_14DB54: at the screen, sepia
static void start_photo(CutsceneFx& fx) {
    fx.frames = 0;
    fx.pos = {0, 0, -1};
    fx.last_pos = fx.pos;
    fx.vel = {0, 0, 0};
    fx.tint = {192, 144, 48};
    fx.last_tint = fx.tint;
}

// decomp2: fn_1_14DC78: falls back toward -1.2, bouncing there; the tint darkens
static void step_photo(Cutscene& cutscene, CutsceneFx& fx) {
    fx.last_pos = fx.pos;
    fx.last_tint = fx.tint;
    fx.vel.z += -0.00025f;
    fx.vel.z *= 0.99f;
    fx.pos.z += fx.vel.z;
    if (fx.pos.z < -1.2f) {
        fx.pos.z = -1.2f;
        if (fx.vel.z < 0) {
            fx.vel.z *= -(0.4f + 0.1f * cutscene_random_part(cutscene));
        }
    }
    fx.tint.x += 0.08f * (64 - fx.tint.x);
    fx.tint.y += 0.09f * (48 - fx.tint.y);
    fx.tint.z += 0.1f * (16 - fx.tint.z);
    fx.frames = std::min(fx.frames + 1, 0x10000);
}

// decomp2: fn_1_14E510: at the screen's size, orange. pos.x is the zoom, vel.x its speed
static void start_mono(CutsceneFx& fx) {
    fx.frames = 0;
    fx.pos = {1, 0, 0};
    fx.last_pos = fx.pos;
    fx.vel = {0, 0, 0};
    fx.tint = {192, 128, 0};
    fx.last_tint = fx.tint;
}

// decomp2: fn_1_14E62C: the zoom speeds up toward 1/300 a step; the tint darkens to brown
static void step_mono(CutsceneFx& fx) {
    fx.last_pos = fx.pos;
    fx.last_tint = fx.tint;
    fx.vel.x = fx.vel.x + 0.05f * (0.0033333334f - fx.vel.x);
    fx.pos.x = fx.pos.x + fx.vel.x;
    fx.tint.x = fx.tint.x + 0.08f * (48.0f - fx.tint.x);
    fx.tint.y = fx.tint.y + 0.09f * (32.0f - fx.tint.y);
    fx.tint.z = fx.tint.z + 0.1f * -fx.tint.z;
    fx.frames = std::min(fx.frames + 1, 0x10000);
}

bool start_cutscene_photo(CutsceneFx& fx) {
    if (fx.kind == fx_monotone) {
        start_mono(fx);
        return true;
    }
    if (fx.kind != fx_photograph) {
        return false;
    }
    start_photo(fx);
    return true;
}

bool step_cutscene_photo(Cutscene& cutscene, CutsceneFx& fx) {
    if (fx.kind == fx_monotone) {
        step_mono(fx);
        return true;
    }
    if (fx.kind != fx_photograph) {
        return false;
    }
    step_photo(cutscene, fx);
    return true;
}

// the copy, `grow` times the screen at its place, the colour (0-255) added to its grey
static void add_print(Scene& scene, const Mtx& place, float half_x, float half_y, Vec3 colour) {
    Quad& quad = scene.quads.emplace_back();
    quad.texture = screen_whole;
    quad.grey = true;
    quad.grey_adds = true;
    quad.blend = SpriteBlend::alpha;
    quad.depth_test = false;
    const float corners[4][2] = {{-half_x, half_y}, {half_x, half_y}, {half_x, -half_y}, {-half_x, -half_y}};
    for (int k = 0; k < 4; ++k) {
        quad.corners[k] = transform_point(place, {corners[k][0], corners[k][1], 0});
    }
    const auto byte = [](float v) { return std::floor(std::clamp(v, 0.0f, 255.0f)) / 255; };
    quad.colour = {byte(colour.x), byte(colour.y), byte(colour.z), 1.0f};
}

// decomp2: fn_1_14E6F0 (pass 8), fn_1_14EABC: copied the first time, then over the whole screen at -1
// from the eye, `zoom` times its size, opaque. Approximate: the original's copy is half size and only
// moves common model 97's film grain (1 - grain + tint, the grain shifted by the copy's brightness
// through an indirect stage); ours is the copy's grey plus the tint
static void draw_mono(const Cutscene& cutscene, const CutsceneFx& fx, float part, Scene& scene) {
    scene.keep_whole = scene.keep_whole || fx.frames > 1;
    const float zoom = fx.last_pos.x + (fx.pos.x - fx.last_pos.x) * part;
    const Vec3 tint = fx.last_tint + (fx.tint - fx.last_tint) * part;
    const float tall = std::tan(scene.fov_y * 3.14159265f / 360), wide = tall * cutscene.aspect;
    add_print(scene, translation({0, 0, -1}), zoom * wide, zoom * tall, tint);
}

// decomp2: fn_1_14DDB0 (pass 8), fn_1_14DDDC: copied the first time; the border, then the picture
// over it, as big as the screen at -1 from the eye, turned by how far it has fallen
void draw_cutscene_photo(const Cutscene& cutscene, const CutsceneFx& fx, float part, Scene& scene) {
    if (fx.kind == fx_monotone) {
        draw_mono(cutscene, fx, part, scene);
        return;
    }
    if (fx.kind != fx_photograph) {
        return;
    }
    scene.keep_whole = scene.keep_whole || fx.frames > 1;
    const Vec3 pos = fx.last_pos + (fx.pos - fx.last_pos) * part;
    const Vec3 tint = fx.last_tint + (fx.tint - fx.last_tint) * part;
    Mtx place = translation(pos);
    rotate_z(place, static_cast<std::int16_t>(static_cast<int>(2048.0f * ((-1.0f - pos.z) / 0.20000005f))));
    const float tall = std::tan(scene.fov_y * 3.14159265f / 360), wide = tall * cutscene.aspect;
    add_print(scene, place, 1.05f * wide, 1.05f * tall, {192, 176, 128});
    add_print(scene, place, wide, tall, tint);
}
