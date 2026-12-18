// Monkey Boat's water: the stage's WAVE_GRID models, which the stage's own lists never draw, moved by
// the waves and the whirlpools' dips, their two layers slid and bent by TAR_IND_MAP_B; under them the
// same grids 0.02 lower show the reflection at 0x40. decomp2: boat_wave.c, rend_efc_mirror.c's boat
#include "view/boat_view.hpp"

#include "math/mtx.hpp"
#include "view/draw.hpp"
#include "view/stage2_mirror.hpp"
#include "view/stage_view.hpp"

#include <cmath>
#include <cstdio>

static constexpr int water_dragon_route = 140;
static constexpr int most_dips = 6; // the whirlpools a surface carries (the world keeps 8)

// decomp2: fn_14_12C7C
void load_boat_water(BoatView& view, const StageView& stage) {
    if (view.water_stage == stage.stage) {
        return;
    }
    view.grids.clear();
    for (int i = 1;; ++i) {
        char name[64];
        std::snprintf(name, sizeof name, "WAVE_GRID%02d_NODISP_vtx", i);
        PlaceModel found = find_model(stage, name);
        if (found.id < 0) {
            std::snprintf(name, sizeof name, "WAVE_GRID%d_vtx", i);
            found = find_model(stage, name);
        }
        if (found.id < 0) {
            break;
        }
        view.grids.push_back({found.id, found.centre, found.radius});
    }
    if (view.grids.empty()) {
        return; // its models may not be in yet
    }
    view.water_stage = stage.stage;
    // decomp2: fn_14_12F3C: Water Dragon Route's 19th grid has neither the bend nor the reflection
    if (stage.stage == water_dragon_route && view.grids.size() > 18) {
        view.grids[18].unbent = view.grids[18].unmirrored = true;
    }
    static constexpr const char* fall_names[3] = {"FALL01", "FALL02", "FALL03"};
    for (int i = 0; i < 3; ++i) {
        const PlaceModel found =
            stage.stage == water_dragon_route ? find_model(stage, fall_names[i]) : PlaceModel{};
        view.falls[static_cast<std::size_t>(i)] = {found.id, found.centre, found.radius, true, true};
    }
}

float boat_wave_frames(const World& world, float part) {
    return static_cast<float>(world.stage_time) - 1 + part;
}

// decomp2: fn_14_12F3C's scroll speeds down the pictures: the two layers', then the bend's
static void layer_speeds(int stage, float speeds[3]) {
    switch (stage) {
    case 139:
        speeds[0] = speeds[1] = 0.007f;
        speeds[2] = 0.002f;
        break;
    case water_dragon_route:
        speeds[0] = speeds[1] = 0.01f;
        speeds[2] = 0.003f;
        break;
    default:
        speeds[0] = speeds[1] = 0.00375f;
        speeds[2] = 0.001f;
        break;
    }
}

static float wrapped(float x) {
    return x - std::floor(x);
}

// one look of the grids: the water's (bent or not, `look` 0 or 1), the falls' (2), or the mirror's
static int add_water_surface(const BoatView& view, const World& last, const World& world, float part, bool mirror,
                             int look, Scene& scene) {
    if (static_cast<int>(scene.surfaces.size()) >= max_surfaces) {
        return -1;
    }
    const float frames = boat_wave_frames(world, part);
    Surface& surface = scene.surfaces.emplace_back();
    surface.kind = mirror ? SurfaceKind::boat_mirror : SurfaceKind::boat_water;
    surface.pictures[0] = view.whirl_bend;
    if (mirror) {
        // decomp2: draw_wavy_mirror_surface: the bend slides 0.002 a frame (globalAnimTimer)
        surface.layers[0][0] = wrapped(0.002f * (static_cast<float>(world.tick) - 1 + part));
        surface.layers[0][1] = wavy_mirror_alpha(view.water_stage);
    } else {
        // decomp2: fn_14_13144's scrolls; fn_14_14334: the bend at 4 x (uv + its scroll)
        float speeds[3];
        layer_speeds(view.water_stage, speeds);
        surface.layers[0][0] = wrapped(0.002f * frames);
        surface.layers[0][1] = wrapped(speeds[0] * frames);
        surface.layers[0][2] = wrapped(-0.002f * frames);
        surface.layers[0][3] = wrapped(speeds[1] * frames);
        surface.layers[1][1] = wrapped(4 * speeds[2] * frames);
    }
    surface.layers[1][2] = std::fmod(frames, 128.0f) * 512; // (frame & 0x7F) << 9
    surface.layers[1][3] = static_cast<float>(look);
    float dips[most_dips][3];
    const int count = boat_whirl_dips(last, world, part, dips, most_dips);
    surface.layers[2][0] = static_cast<float>(count);
    float* rows[most_dips] = {surface.place.m[0], surface.place.m[1], surface.bend_place.m[0],
                              surface.bend_place.m[1], surface.bend_rows[0], surface.bend_rows[1]};
    for (int i = 0; i < count; ++i) {
        rows[i][0] = dips[i][0];
        rows[i][1] = dips[i][1];
        rows[i][2] = dips[i][2];
    }
    return static_cast<int>(scene.surfaces.size()) - 1;
}

// decomp2: fn_14_136D4 (the water), fn_14_13AB0 (the mirror's grids), fn_14_14720 (which are seen)
void draw_boat_water(const BoatView& view, const World& last, const World& world, float part, bool mirror,
                     Scene& scene) {
    if (view.grids.empty() || view.whirl_bend == no_texture) {
        return;
    }
    const Vec3 eye = inverse_point(scene.camera, {0, 0, 0});
    const bool under_falls = view.water_stage == water_dragon_route && eye.y < -3;
    const float reach = under_falls ? 22500.0f : 19600.0f;
    int surfaces[2] = {-1, -1};
    for (const BoatWaterGrid& grid : view.grids) {
        const Vec3 d = grid.centre - eye;
        if (dot(d, d) - grid.radius * grid.radius > reach || (mirror && grid.unmirrored)) {
            continue;
        }
        const int look = grid.unbent ? 1 : 0;
        if (surfaces[look] < 0) {
            surfaces[look] = add_water_surface(view, last, world, part, mirror, look, scene);
        }
        ModelDraw& draw = add_model(scene, grid.model, translation({0, mirror ? -0.02f : 0.0f, 0}), Sort::none);
        draw.surface = surfaces[look];
        draw.light_mask = 1; // the stage's light
        draw.blends = mirror; // GX_BM_BLEND, whatever the grids' own blend
    }
    if (mirror || !under_falls) {
        return;
    }
    // decomp2: fn_14_136D4's falls under Water Dragon Route's water, slid without the bend (fn_14_14644)
    int falls = -1;
    for (const BoatWaterGrid& fall : view.falls) {
        if (fall.model < 0) {
            continue;
        }
        if (falls < 0) {
            falls = add_water_surface(view, last, world, part, false, 2, scene);
        }
        ModelDraw& draw = add_model(scene, fall.model, identity(), Sort::none);
        draw.surface = falls;
        draw.light_mask = 1;
    }
}
