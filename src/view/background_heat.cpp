// The sand's heat haze: each frame the view as drawn is laid back over itself, pushed about by a
// drifting picture, the more the further away. decomp: bg_sand.c (bg_sand_heat_*)
#include "view/background.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "render/renderer.hpp"
#include "view/draw.hpp"
#include "view/stage_view.hpp"

#include <cmath>

// decomp: bg_sand_init
void start_heat(StageView& view, const Renderer& renderer) {
    Background& place = view.place;
    const PlaceModel picture = find_model(view, "SND_KAGE_LOW_MAP_A");
    place.heat_picture = picture.id >= 0 ? renderer_model_texture(renderer, picture.id) : no_texture;
    place.heat_size[0] = 6 + (roll(place.seed) - 0.5f);
    place.heat_size[1] = 4 + (roll(place.seed) - 0.5f);
    place.heat_at[0] = place.heat_at[1] = 0;
    place.heat_was[0] = place.heat_was[1] = 0;
    Vec3 drift = {roll(place.seed) - 0.5f, 1, roll(place.seed) - 0.5f};
    normalize(drift);
    place.heat_drift = drift * (0.02f + 0.01f * (roll(place.seed) - 0.5f));
    Mtx turn = identity();
    rotate_z(turn, static_cast<int>(roll(place.seed) * 32767));
    const Vec3 bend = transform_vector(turn, {0, 0.45f + 0.1f * roll(place.seed), 0});
    const float wide = place.heat_size[0] / 6, high = place.heat_size[1] / 4;
    place.heat_bend[0] = bend.x * wide * wide;
    place.heat_bend[1] = bend.y * high * high;
}

// decomp: bg_sand_main
void step_heat(Background& place) {
    if (place.heat_picture == no_texture) {
        return;
    }
    place.heat_drift.y += 0.001f * (0.03f - place.heat_drift.y);
    place.heat_was[0] = place.heat_at[0];
    place.heat_was[1] = place.heat_at[1];
    place.heat_at[0] += place.heat_drift.x;
    place.heat_at[1] += place.heat_drift.y;
}

// the way the camera looks as GX's 16-bit angles. decomp: mathutil_vec_to_euler_xy
static std::int16_t angle_of(float y, float x) {
    const float turns = std::atan2(y, x) / 6.2831855f;
    return static_cast<std::int16_t>(static_cast<std::int32_t>(std::lround(turns * 65536)));
}

// decomp: bg_sand_heat_draw. Only over a whole window: the original leaves it out when the screen is shared
void draw_heat(const StageView& view, float aspect, float part, Scene& scene) {
    const Background& place = view.place;
    if (place.heat_picture == no_texture || scene.mirrored || scene.rect[2] < 1 || scene.rect[3] < 1) {
        return;
    }
    // where the eye looks moves the picture with it
    const Vec3 look = {-scene.camera.m[2][0], -scene.camera.m[2][1], -scene.camera.m[2][2]};
    const std::int16_t pitch = angle_of(look.y, std::sqrt(look.x * look.x + look.z * look.z));
    const std::int16_t yaw = angle_of(-look.x, -look.z);
    const float per = 180 / scene.fov_y; // 32768 over the fov's 16-bit angle
    const float across = -per * place.heat_size[0] / aspect;
    const float down = per * place.heat_size[1];
    const float at_x = place.heat_was[0] + (place.heat_at[0] - place.heat_was[0]) * part;
    const float at_y = place.heat_was[1] + (place.heat_at[1] - place.heat_was[1]) * part;
    const float from[2] = {at_x + static_cast<float>(yaw) / 65536 * across,
                           at_y + static_cast<float>(pitch) / 65536 * down};

    Quad& quad = scene.quads.emplace_back();
    quad.texture = screen_whole;
    quad.bend = place.heat_picture;
    quad.whole_view = true;
    quad.depth_test = false;
    quad.depth_fade = true;
    quad.blend = SpriteBlend::alpha;
    quad.repeat_u = quad.repeat_v = true; // the bend's
    quad.colour = {1, 1, 1, 0.625f};      // GX_TEV_KASEL_5_8
    static constexpr float corners[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
    for (int i = 0; i < 4; ++i) {
        quad.uv[i][0] = scene.rect[0] + corners[i][0] * scene.rect[2];
        quad.uv[i][1] = scene.rect[1] + corners[i][1] * scene.rect[3];
        quad.bend_uv[i][0] = from[0] + corners[i][0] * place.heat_size[0];
        quad.bend_uv[i][1] = from[1] + corners[i][1] * place.heat_size[1];
    }
    // GX's indirect rows (bend x, 0; 0, bend y) at 2^-4, in texels of the 640x448 copy
    quad.bend_rows[0][0] = place.heat_bend[0] / 16 / 640;
    quad.bend_rows[1][1] = place.heat_bend[1] / 16 / 448;
}
