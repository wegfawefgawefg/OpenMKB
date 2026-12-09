// The light that ripples over things under water, the sea's top, and Saturn's clouds.
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "render/renderer.hpp"
#include "view/draw.hpp"
#include "view/stage_view.hpp"

enum WaterPicture {
    stage_light,
    place_light,
    light_by_side, // how much falls on what faces which way
    top_picture,
    top_bend,
    saturn_bend,
};

void start_water_light(StageView& view, const Renderer& renderer) {
    static constexpr const char* names[6] = {
        "WAT_LIGHTMAP_STAGE",   "WAT_LIGHTMAP", "WAT_LIGHTMAP_GRAD", "WAT_SANSYO_TEX_WATER",
        "WAT_SUIMEN_TEST_LOW_CONT", "SPA_DOSEI_IND_MAP"};
    for (int i = 0; i < 6; ++i) {
        view.place.pictures[i] = renderer_model_texture(renderer, find_model(view, names[i]).id);
    }
}

// decomp: bg_water_main
void step_water_light(Background& place) {
    for (Vec3& at : place.ripple_at) {
        at.x += 0.0333f;
        at.z += &at == &place.ripple_at[0] ? 0.031f : -0.035f;
    }
    place.ripple_turn[0] = static_cast<Angle>(place.ripple_turn[0] + 0x3F);
    place.ripple_turn[1] = static_cast<Angle>(place.ripple_turn[1] + 0x61);
}

// decomp: bg_water_add_caustics_tev
int add_water_light(const StageView& view, const Mtx& base, bool on_stage, Scene& scene) {
    const Background& place = view.place;
    const TextureId picture = place.pictures[on_stage ? stage_light : place_light];
    if (view.background != static_cast<int>(Place::water) || picture < 0 ||
        static_cast<int>(scene.surfaces.size()) >= max_surfaces) {
        return -1;
    }
    Surface& surface = scene.surfaces.emplace_back();
    surface.kind = SurfaceKind::caustics;
    surface.pictures[0] = picture;
    surface.pictures[1] = place.pictures[light_by_side];
    surface.bend = on_stage ? 0.8f : 0.6f;

    Mtx turned = identity();
    rotate_y(turned, 0x1000);
    rotate_x(turned, 0x3800);
    surface.light = transform_vector(base, {turned.m[2][0], turned.m[2][1], turned.m[2][2]});
    const Mtx level = inverse(base);
    const float size = 0.125f * (1 + 0.1f * sine(place.ripple_turn[0]));
    Mtx at = identity();
    scale(at, {size, size, size});
    at = multiply(at, turned);
    translate(at, place.ripple_at[0]);
    surface.place = multiply(at, level);

    const float bend_size = 0.078125f * (1 + 0.1f * sine(place.ripple_turn[1]));
    at = identity();
    scale(at, {bend_size, bend_size, bend_size});
    at = multiply(at, turned);
    rotate_z(at, 0x1000);
    translate(at, place.ripple_at[1]);
    surface.bend_place = multiply(at, level);
    return static_cast<int>(scene.surfaces.size()) - 1;
}

// decomp: bg_water_envmap_surface
int add_water_top(const StageView& view, const Mtx& place, Scene& scene) {
    const Background& background = view.place;
    if (background.pictures[top_picture] < 0 ||
        static_cast<int>(scene.surfaces.size()) >= max_surfaces) {
        return -1;
    }
    Surface& surface = scene.surfaces.emplace_back();
    surface.kind = SurfaceKind::water_top;
    surface.pictures[0] = background.pictures[top_picture];
    surface.pictures[1] = background.pictures[top_bend];
    surface.bend = 1.2f;
    const auto steps = static_cast<int>(background.steps);
    const auto t = static_cast<float>(steps);
    const Mtx level = inverse(place);

    Mtx at = identity();
    rotate_x(at, 0x4000);
    rotate_y(at, steps);
    translate(at, {t / 2160, t / 2160, -t / 5280});
    const float size = 1 / (214 + 20 * sine(steps << 6));
    scale(at, {size, size, size});
    surface.place = multiply(at, level);

    at = identity();
    rotate_x(at, 0x4000);
    rotate_y(at, 0x400);
    translate(at, {t / 360, t / 360, t / 360});
    const float bend_size = 0.005f * (1 + 0.25f * sine(steps << 5));
    scale(at, {bend_size, bend_size, bend_size});
    surface.bend_place = multiply(at, level);
    return static_cast<int>(scene.surfaces.size()) - 1;
}

// decomp: bg_space_envmap_saturn
int add_wobble(const StageView& view, Scene& scene) {
    if (view.place.pictures[saturn_bend] < 0 ||
        static_cast<int>(scene.surfaces.size()) >= max_surfaces) {
        return -1;
    }
    Surface& surface = scene.surfaces.emplace_back();
    surface.kind = SurfaceKind::warp;
    surface.pictures[0] = view.place.pictures[saturn_bend];
    surface.bend = 0.04f;
    surface.place = identity();
    const float t = static_cast<float>(view.place.steps);
    surface.bend_place = translation({t / 2400, t / 3600, 0});
    scale(surface.bend_place, {2, 2, 2});
    return static_cast<int>(scene.surfaces.size()) - 1;
}
