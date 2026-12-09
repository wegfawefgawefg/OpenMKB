// The jungle's waterfalls, river and splashes: their pictures ripple, bent by themselves.
#include "math/mtx.hpp"
#include "render/renderer.hpp"
#include "view/draw.hpp"
#include "view/stage2_view.hpp"

#include <cmath>

static constexpr int jungle_theme = 19; // bg_jun2
static constexpr std::size_t most_waters = 16;

static bool is_water(const std::string& name, bool& edge) {
    edge = name.starts_with("JUN_SPLA_EDGE_");
    return edge || name.starts_with("JUN_WATER0");
}

// decomp2: jun2_waters_init
static void start_water(JungleWater& water, Scroll scroll, std::uint32_t& seed) {
    water.start[0] = roll(seed);
    water.start[1] = roll(seed);
    if (scroll.x != 0 || scroll.y != 0) {
        const float x = roll(seed), x_side = roll(seed), y = roll(seed), y_side = roll(seed);
        water.speed[0] = scroll.x * (0.1f + 0.3f * x) / 60 + 0.008333334f * scroll.y * (x_side - 0.5f);
        water.speed[1] = scroll.y * (0.1f + 0.3f * y) / 60 + 0.008333334f * scroll.x * (y_side - 0.5f);
    } else {
        water.speed[0] = 0.0016666667f * (roll(seed) - 0.5f);
        water.speed[1] = 0.0033333334f * (0.8f + 0.4f * roll(seed));
    }
    water.size[0] = 2 * (1 + roll(seed));
    water.size[1] = 2 * (1 + roll(seed));
    water.bend[0] = 0.5f * (0.8f + 0.4f * roll(seed));
    water.bend[1] = 0.5f * (0.8f + 0.4f * roll(seed));
}

void start_jungle_waters(Stage2View& view, const Stage& stage, const Renderer& renderer) {
    view.waters.clear();
    if (view.theme != jungle_theme) {
        return;
    }
    std::uint32_t seed = stage.id * 7919u + 1;
    for (const bool foreground : {false, true}) {
        const std::vector<BackgroundObject>& list = foreground ? stage.foreground : stage.background;
        for (std::size_t i = 0; i < list.size() && view.waters.size() < most_waters; ++i) {
            JungleWater water;
            if (!is_water(list[i].model, water.edge)) {
                continue;
            }
            water.foreground = foreground;
            water.object = i;
            const PlaceModel model = find_model(view.base, list[i].model);
            water.see_through = model.translucent;
            water.picture = renderer_model_texture(renderer, model.id);
            start_water(water, list[i].scroll, seed);
            view.waters.push_back(water);
        }
    }
}

// decomp2: jun2_waters_tick, jun2_envmap_water
static void add_ripple(const JungleWater& water, float seconds, ModelDraw& draw, Scene& scene) {
    if (water.picture < 0 || static_cast<int>(scene.surfaces.size()) >= max_surfaces) {
        return;
    }
    const float steps = seconds * 60;
    Vec3 at = {water.start[0] + water.speed[0] * steps, water.start[1] + water.speed[1] * steps, 0};
    at.x -= std::floor(at.x);
    at.y -= std::floor(at.y);
    Surface& surface = scene.surfaces.emplace_back();
    surface.kind = SurfaceKind::ripple;
    surface.pictures[0] = water.picture;
    surface.bend_place = identity();
    scale(surface.bend_place, {water.size[0], water.size[1], 1});
    translate(surface.bend_place, at);
    surface.place = {};
    surface.place.m[0][0] = water.bend[0];
    surface.place.m[1][1] = water.bend[1];
    draw.surface = static_cast<int>(scene.surfaces.size()) - 1;
}

void draw_jungle_water(const Stage2View& view, bool foreground, std::size_t object, float seconds,
                       ModelDraw& draw, Scene& scene) {
    const JungleWater* water = nullptr;
    for (const JungleWater& one : view.waters) {
        if (one.foreground == foreground && one.object == object) {
            water = &one;
        }
    }
    if (water == nullptr) {
        return;
    }
    // one screen or more: the original's player count
    const bool split = scene.rect[2] < 1 || scene.rect[3] < 1;
    if (!water->see_through) {
        draw.sort = Sort::none;
        if (!split) {
            add_ripple(*water, seconds, draw, scene);
        }
        return;
    }
    // into the order table whole, drawn without writing depth
    draw.sort = Sort::all;
    draw.sort_whole = true;
    draw.depth_write = false;
    if (!water->edge || split) {
        add_ripple(*water, seconds, draw, scene);
    }
}
