#include "view/stage_view.hpp"

#include "math/mtx.hpp"
#include "view/draw.hpp"

#include <cmath>

static Mtx between(const Mtx& from, const Mtx& to, float part) {
    Mtx out;
    for (int row = 0; row < 3; ++row) {
        for (int column = 0; column < 4; ++column) {
            out.m[row][column] =
                from.m[row][column] + (to.m[row][column] - from.m[row][column]) * part;
        }
    }
    return out;
}

// decomp: rend_efc_mirror_enable, update_mirror_plane
void find_mirror(const StageView& view, const Stage& stage, const World& world, Vec3 eye, Vec3& pos,
                 Vec3& normal) {
    pos = {0, 0, 0};
    normal = {0, 1, 0};
    switch (stage.id) {
    case 48:
    case 92:
        return;
    case 103: // the mirror turns
        pos = transform_point(world.groups[1].transform, {0, 0, 0});
        normal = transform_vector(world.groups[1].transform, {0, 1, 0});
        return;
    case 110: // two, one over the other
        pos.y = eye.y >= -9 ? -9.0f : -43.0f;
        return;
    }
    for (const std::string& name : stage.mirrors) {
        const PlaceModel model = find_model(view, name);
        if (model.id >= 0) {
            pos.y = model.centre.y;
            return;
        }
    }
}

static int add_surface(Scene& scene, SurfaceKind kind, float bend) {
    if (static_cast<int>(scene.surfaces.size()) >= max_surfaces) {
        return -1;
    }
    Surface& surface = scene.surfaces.emplace_back();
    surface.kind = kind;
    surface.bend = bend;
    return static_cast<int>(scene.surfaces.size()) - 1;
}

// the floor of Bonus Wave. decomp: draw_dynamic_stage_parts, u_bonus_wave_warp_callback_1
static void draw_wave(const StageView& view, const World& world, float part, Scene& scene) {
    const PlaceModel model = find_model(view, "SHAPE_STAGE134");
    if (model.id < 0) {
        return;
    }
    const bool moving = world.phase != StagePhase::ready;
    const float steps = static_cast<float>(world.stage_time) + (moving ? part : 0);
    ModelDraw& floor = add_model(scene, model.id, world.groups[0].transform, Sort::none);
    floor.surface = add_surface(scene, SurfaceKind::wave, steps);
    floor.shadows = true;
    if (!scene.mirrored) {
        ModelDraw& mirror = add_model(scene, model.id, world.groups[0].transform, Sort::none);
        mirror.surface = add_surface(scene, SurfaceKind::wave_mirror, steps);
    }
}

// decomp: stage_draw
static void draw_group(const StageView& view, const Stage& stage, std::size_t index,
                       const Mtx& place, int water, Scene& scene) {
    const AnimGroup& group = stage.groups[index];
    for (const StageGoal& goal : group.goals) {
        const PlaceModel model = view.goals[static_cast<int>(goal.kind)];
        if (model.id >= 0) {
            add_model(scene, model.id, multiply(place, placed(goal.pos, goal.rot)),
                      Sort::translucent)
                .shadows = true;
        }
    }
    for (const StageModel& one : group.models) {
        const PlaceModel model = find_model(view, one.name);
        const bool drawn = (one.flags & 3) == 1 && (!scene.mirrored || (one.flags & 4));
        if (drawn && model.id >= 0) {
            ModelDraw& draw = add_model(scene, model.id, place, Sort::none);
            draw.surface = water;
            draw.shadows = true;
        }
    }
    if (!group.models.empty()) {
        return;
    }
    for (const std::string& name : group.naomi_models) {
        const PlaceModel model = find_model(view, name);
        if (model.id >= 0) {
            add_model(scene, model.id, place, Sort::translucent).shadows = true;
        }
    }
}

// what Blur Bridge's planks pull out behind them. decomp: draw_blur_bridge_accordions
static void draw_blurs(const StageView& view, const Stage& stage, const World& world,
                       Scene& scene) {
    const PlaceModel model = find_model(view, "MOT_STAGE101_BLUR");
    const auto start = static_cast<float>(stage.loop_start);
    const float loop = static_cast<float>(stage.loop_end) - start;
    if (model.id < 0 || loop <= 0) {
        return;
    }
    float seconds = static_cast<float>(world.stage_time) / 60 + start;
    seconds -= loop * std::floor(seconds / loop);
    seconds += start - 0.5f;
    for (std::size_t i = 1; i < stage.groups.size(); ++i) {
        const std::vector<Keyframe>& keys = stage.groups[i].motion.pos_x;
        if (stage.groups[i].models.empty() || keys.empty()) {
            continue;
        }
        const Vec3 pos = world.groups[i].pos;
        const float before = interpolate(keys, seconds);
        const float side = before < pos.x ? -1.0f : 1.0f;
        Mtx at = translation({0.5f * (before + pos.x) + side, pos.y, pos.z});
        rotate_y(at, side > 0 ? 0x8000 : 0);
        scale(at, {0.5f * std::abs(before - pos.x), 1, 1});
        add_model(scene, model.id, at, Sort::translucent);
    }
}

// the sign turning over the start. decomp: stage_draw
float ready_steps_seen(const World& last, const World& world, float part) {
    const auto now = static_cast<float>(world.ready_steps);
    if (last.phase != StagePhase::ready || last.ready_steps < world.ready_steps) {
        return now + 1 - part; // a fresh start
    }
    return static_cast<float>(last.ready_steps) + (now - static_cast<float>(last.ready_steps)) * part;
}

static void draw_start(const StageView& view, const Stage& stage, const World& last, const World& world,
                       float part, Scene& scene) {
    const PlaceModel sign = find_model(view, "START_SIGN");
    const int left = world.ready_steps;
    if (sign.id < 0 || world.phase != StagePhase::ready || left <= 60 || world.end == StageEnd::ending ||
        world.end == StageEnd::name_entry || (stage.game == Game::one && stage.id == ending_stage)) {
        return;
    }
    Mtx at = translation(stage.start);
    rotate_y(at, static_cast<int>((ready_steps_seen(last, world, part) - 1) * 512));
    const bool faded = left < 120;
    ModelDraw& draw = add_model(scene, sign.id, at, faded ? Sort::all : Sort::translucent);
    draw.colour.a = faded ? static_cast<float>(left - 60) / 60 : 1;
}

// decomp: stage_draw, background_draw, rend_efc_mirror_draw
std::size_t draw_stage(const StageView& view, const Stage& stage, const World& last, const World& world,
                       const Mtx& untilt, float part, Scene& scene) {
    scene.clear_colour = view.sky;
    scene.ambient = view.ambient;
    scene.lights = view.lights;
    scene.fog = view.fog;

    draw_background(view, stage, world, untilt, part, scene);
    const std::size_t stage_from = scene.models.size();

    const int water = add_water_light(view, untilt, true, scene);
    for (std::size_t i = 0; i < stage.groups.size() && !view.hidden; ++i) {
        const Mtx place = between(last.groups[i].transform, world.groups[i].transform, part);
        draw_group(view, stage, i, place, water, scene);
    }
    if (stage.id == 101 && !view.hidden) {
        draw_blurs(view, stage, world, scene);
    }
    if (stage.id == 92) {
        draw_wave(view, world, part, scene);
    }
    if (!view.hidden) {
        draw_start(view, stage, last, world, part, scene);
    }

    // the mirrors, over all of it
    if (!view.has_mirror || scene.mirrored) {
        return stage_from;
    }
    const int mirror = add_surface(scene, SurfaceKind::mirror, 0);
    for (std::size_t i = 0; i < stage.groups.size(); ++i) {
        const Mtx place = between(last.groups[i].transform, world.groups[i].transform, part);
        for (const std::string& name : stage.groups[i].wavy_mirrors) {
            const PlaceModel model = find_model(view, name);
            if (model.id >= 0) {
                ModelDraw& draw = add_model(scene, model.id, place, Sort::none);
                draw.surface = mirror;
                draw.shadows = true;
            }
        }
    }
    return stage_from;
}
