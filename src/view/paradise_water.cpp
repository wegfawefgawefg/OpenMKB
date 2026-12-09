// The water under the floating islands of master and the ending: the island's own water model
// flattened 20 below it, a sparkle picture laid by where its normals face, bent by the clouds' picture.
// decomp: bg_master.c, bg_end.c, effect_bgmst_water_draw, effect_bgend_water_draw
#include "view/background.hpp"

#include "math/mtx.hpp"
#include "render/renderer.hpp"
#include "view/draw.hpp"
#include "view/stage_view.hpp"

#include <cmath>

static bool is_ending(const StageView& view) {
    return static_cast<Place>(view.background) == Place::ending;
}

// decomp: bg_master_init, bg_end_init (model_find_proc)
void start_paradise_water(StageView& view, const Renderer& renderer) {
    Background& place = view.place;
    const bool ending = is_ending(view);
    const std::string head = ending ? "END_" : "MST_";
    place.paradise_water = find_model(view, head + "YOUSAI_WATER_C");
    const PlaceModel sparkle = find_model(view, head + "YOUSAI_WATER_SPEC");
    place.sparkle_picture = sparkle.id >= 0 ? renderer_model_texture(renderer, sparkle.id) : no_texture;
    place.cloud_picture = no_texture;
    for (const auto& [name, model] : view.models) {
        if (name.rfind(head + "STG_CLOUD_", 0) == 0 && model.id >= 0) {
            place.cloud_picture = renderer_model_texture(renderer, model.id);
        }
    }
    place.water_clock = static_cast<std::uint32_t>(roll(place.seed) * 32767);
    for (float& step : place.bend_step) {
        step = 0.0055555557f * (0.8f + 0.4f * roll(place.seed));
    }
    for (float& size : place.bend_size) {
        size = 5 * (1 + roll(place.seed));
    }
    const float sparkle_speed = ending ? 0.0027777778f : 0.0013888889f;
    for (float& step : place.sparkle_step) {
        step = sparkle_speed * (0.9f + 0.2f * roll(place.seed));
    }
}

// decomp: bg_master_main, bg_end_main, ev_background_main's u_otherSeed
void step_paradise_water(Background& place) {
    if (place.paradise_water.id < 0) {
        return;
    }
    place.water_clock += 1;
    for (int i = 0; i < 2; ++i) {
        place.bend_at[i] += place.bend_step[i];
        place.sparkle_at[i] += place.sparkle_step[i];
    }
}

// decomp: effect_bgmst_water_draw, effect_bgend_water_draw, bg_master_envmap_water, bg_end_envmap_water
void draw_paradise_water(const StageView& view, const BackgroundObject& object, const Mtx& base, float part,
                         Scene& scene) {
    const Background& place = view.place;
    if (place.paradise_water.id < 0 || place.sparkle_picture == no_texture || place.cloud_picture == no_texture ||
        !(object.flags & 1) || static_cast<int>(scene.surfaces.size()) >= max_surfaces) {
        return;
    }
    const bool ending = is_ending(view);
    Mtx island = multiply(base, placed(object.pos, object.rot));
    scale(island, object.scale);

    // the clock a step on, as the slides; between steps by `part`
    const float clock = static_cast<float>(place.water_clock) - 1 + part;
    const float turn = clock * 6.2831855f / 256; // u_otherSeed << 8, a 16-bit angle
    const float wobble = 1 + (ending ? 0.005f : 0.05f) * std::sin(turn);
    const float reach = ending ? 0.5f : 0.8f;
    const float spread = ending ? 12.0f : 6.0f;

    const int index = static_cast<int>(scene.surfaces.size());
    Surface& surface = scene.surfaces.emplace_back();
    surface.kind = SurfaceKind::paradise_water;
    surface.pictures[0] = place.sparkle_picture;
    surface.pictures[1] = place.cloud_picture;
    const Mtx seen = multiply(scene.camera, island); // the normals in the eye's space
    for (int row = 0; row < 2; ++row) {
        for (int column = 0; column < 3; ++column) {
            surface.place.m[row][column] = spread * seen.m[row][column];
        }
        surface.place.m[row][3] = place.sparkle_at[row] + place.sparkle_step[row] * (part - 1);
        surface.layers[0][row] = place.bend_size[row] * wobble;
        surface.layers[0][2 + row] = place.bend_at[row] + place.bend_step[row] * (part - 1);
    }
    surface.bend_rows[0][1] = reach * std::sin(turn);
    surface.bend_rows[1][2] = reach * std::cos(turn);

    ModelDraw& draw = add_model(scene, place.paradise_water.id, multiply(island, translation({0, -20, 0})), Sort::none);
    draw.surface = index;
}
