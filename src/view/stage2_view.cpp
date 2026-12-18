#include "view/stage2_view.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "view/boat_view.hpp"
#include "view/draw.hpp"
#include "view/theme2_base.hpp"
#include "view/effects.hpp"

#include <algorithm>
#include <cmath>

// Scene::lights, in order
static constexpr std::uint32_t stage_light = 1;
static constexpr std::uint32_t background_light = 2;

static ModelDraw& add_lit(Scene& scene, ModelId model, const Mtx& transform, Sort sort) {
    ModelDraw& draw = add_model(scene, model, transform, sort);
    draw.light_mask = stage_light;
    return draw;
}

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

static float remainder(float value) {
    return value - std::floor(value);
}

static void slide(ModelDraw& draw, Scroll scroll, float seconds) {
    draw.uv_scroll[0] = remainder(scroll.x * seconds);
    draw.uv_scroll[1] = remainder(scroll.y * seconds);
}

static void follow(const std::vector<Keyframe>& keys, float seconds, float& value) {
    if (!keys.empty()) {
        value = interpolate(keys, seconds);
    }
}

static void follow_turn(const std::vector<Keyframe>& keys, float seconds, Angle& value) {
    if (!keys.empty()) {
        value = degrees(interpolate(keys, seconds));
    }
}

// decomp2: animate_bg_objects
BackgroundPose2 pose_background2(const BackgroundObject& object, float seconds) {
    const BackgroundMotion& motion = object.motion;
    BackgroundPose2 pose = {true, object.pos, object.rot, object.scale, object.translucency};
    Vec3& pos = pose.pos;
    Vec3& size = pose.size;
    Angles& rot = pose.rot;
    float& translucency = pose.translucency;
    const float loop = motion.loop_end - motion.loop_start;
    if (loop > 0) {
        seconds += motion.loop_start;
        if (object.motion_flags & 1) {
            seconds = std::min(seconds, motion.loop_end);
        } else {
            seconds -= loop * std::floor(seconds / loop);
            seconds += motion.loop_start;
        }
        if (!motion.visible.empty() && interpolate(motion.visible, seconds) < 0.5f) {
            pose.shown = false;
        }
        follow(motion.translucency, seconds, translucency);
        follow(motion.scale_x, seconds, size.x);
        follow(motion.scale_y, seconds, size.y);
        follow(motion.scale_z, seconds, size.z);
        follow_turn(motion.rot_x, seconds, rot.x);
        follow_turn(motion.rot_y, seconds, rot.y);
        follow_turn(motion.rot_z, seconds, rot.z);
        follow(motion.pos_x, seconds, pos.x);
        follow(motion.pos_y, seconds, pos.y);
        follow(motion.pos_z, seconds, pos.z);
    }
    return pose;
}

// decomp2: draw_bg_objects
static void draw_object(const Stage2View& view, const Stage& stage, const BackgroundObject& object, bool foreground,
                        std::size_t index, const Mtx& base, const Mtx& untilt, float seconds, float part,
                        Scene& scene) {
    const ModelId model = find_model(view.base, object.model).id;
    // WAVE_BALLs aren't seen: they are where the whale's water swells
    if (model < 0 || !(object.flags & 1) || object.model.starts_with("WAVE_BALL")) {
        return;
    }
    const float now = seconds;
    const BackgroundPose2 pose = pose_background2(object, seconds);
    const float translucency = pose.translucency;
    if (!pose.shown || translucency >= 1) {
        return;
    }
    Mtx place = multiply(base, placed(pose.pos, pose.rot));
    scale(place, pose.size);
    const bool faded = translucency > 0.001f;
    ModelDraw& draw = add_lit(scene, model, place, faded ? Sort::all : Sort::translucent);
    draw.sort_whole = true; // decomp2: avdisp_draw_model_unculled_sort_auto queues it by its middle
    draw.colour.a = faded ? 1 - translucency : 1;
    draw.light_mask = view.background_has_sun ? background_light : stage_light;
    slide(draw, object.scroll, now);
    if (view.theme == lava_theme) { // it may add more after it
        if (!draw_lava_object(view.lava, foreground, index, part, draw, scene)) {
            scene.models.pop_back();
        }
        return;
    }
    if (sea_world(view.theme)) {
        draw_sea_object(view.sea, object, foreground, index, base, part, draw, scene);
        return;
    }
    if (view.theme == whale_theme) {
        draw_whale_object(view.whale, object, foreground, index, part, draw, scene);
        return;
    }
    if (view.theme == space_theme) {
        draw_space_object(view.space, stage, untilt, foreground, index, now, part, draw, scene);
        return;
    }
    if (gear_world(view.theme)) {
        draw_gear_object(view.gear, stage, untilt, foreground, index, now, part, draw, scene);
        return;
    }
    if (bubble_world(view.theme)) {
        draw_bubble_object(view.bubble, foreground, index, part, draw, scene);
        return;
    }
    if (view.theme == bonus_theme) {
        if (!draw_bonus_object(view.bonus, foreground, index, draw)) {
            scene.models.pop_back();
        }
        return;
    }
    if (view.theme == pot_theme) {
        if (!draw_pot_object(view.pot, object, foreground, index, base, part, draw, scene)) {
            scene.models.pop_back();
        }
        return;
    }
    draw_jungle_water(view, foreground, index, now, draw, scene);
}

static void draw_background(const Stage2View& view, const Stage& stage, const Mtx& untilt,
                            float seconds, float part, Scene& scene) {
    for (std::size_t i = 0; i < stage.background.size(); ++i) {
        draw_object(view, stage, stage.background[i], false, i, untilt, untilt, seconds, part, scene);
    }
    for (std::size_t i = 0; i < stage.foreground.size(); ++i) {
        draw_object(view, stage, stage.foreground[i], true, i, identity(), untilt, seconds, part, scene);
    }
    const std::size_t drawn = scene.models.size();
    if (view.theme == lava_theme) {
        draw_lava_fires(view.lava, stage, untilt, part, scene);
    }
    if (view.theme == pot_theme) {
        draw_pot_things(view.pot, stage, untilt, part, scene);
    }
    if (view.theme == space_theme) {
        draw_space_dome(view.space, stage, untilt, seconds, background_light, scene);
    }
    if (view.theme == bonus_theme) {
        draw_bonus_things(view.bonus, view.base, stage, untilt, seconds, scene);
    }
    if (bubble_world(view.theme)) {
        draw_bubbles(view.bubble, untilt, background_light, part, scene);
    }
    for (std::size_t m = drawn; m < scene.models.size(); ++m) {
        scene.models[m].light_mask = view.background_has_sun ? background_light : stage_light;
    }
}

void start_stage2_theme(Stage2View& view, const Stage& stage, const Renderer& renderer) {
    view.viewed = 0;
    start_jungle_waters(view, stage, renderer);
    if (view.theme == lava_theme) {
        start_lava(view.lava, view.base, stage, view.skins, renderer);
    }
    if (sea_world(view.theme)) {
        start_sea(view.sea, view.base, stage, view.skins, view.bone_parents, renderer);
    }
    if (view.theme == whale_theme) {
        start_whale(view.whale, view.base, stage, view.skins, view.bone_parents, renderer);
    }
    if (view.theme == park_theme) {
        start_park(view.park, view.base, stage);
    }
    if (view.theme == space_theme) {
        start_space(view.space, view.base, stage);
    }
    if (gear_world(view.theme)) {
        start_gear(view.gear, view.base, stage, renderer);
    }
    if (bubble_world(view.theme)) {
        start_bubble(view.bubble, view.base, stage, view.skins, view.bone_parents, renderer);
    }
    if (view.theme == bonus_theme && view.background_has_sun && !view.base.lights.empty()) {
        start_bonus(view.bonus, view.base, stage, view.background_sun, view.base.lights[0]);
    }
    if (view.theme == pot_theme) {
        start_pot(view.pot, view.base, stage, view.skins, renderer);
    }
}

std::uint32_t background_clock(const Stage2View& view, const World& world) {
    return world.tick + view.viewed;
}

void step_stage2_theme(Stage2View& view, const Stage& stage, const World& world, const Stage2Eyes& eyes,
                       bool shared) {
    const std::uint32_t clock = background_clock(view, world);
    if (shared) {
        int eye = 0;
        while (eye < stage2_viewers - 1 && !eyes.seen[eye]) {
            eye += 1;
        }
        step_wormholes(view.wormholes, stage, world, eyes.seen[eye], eyes.cameras[eye]);
    }
    if (sea_world(view.theme) && shared) {
        step_sea(view.sea, stage, world, clock, eyes);
    }
    if (view.theme == whale_theme && shared) {
        step_whale(view.whale, stage, world, clock);
    }
    if (view.theme == space_theme && shared) {
        step_space(view.space, clock);
    }
    if (gear_world(view.theme) && shared) {
        step_gear(view.gear, clock);
    }
    if (bubble_world(view.theme) && shared) {
        step_bubble(view.bubble, stage, world, clock);
    }
    if (bubble_world(view.theme) && !view.bubble.still) {
        for (int i = 0; i < stage2_viewers; ++i) {
            if (eyes.seen[i]) {
                step_spa_steam(view.bubble, i, stage, eyes.cameras[i]);
            }
        }
    }
    if (view.theme == bonus_theme) {
        if (shared) {
            step_bonus(view.bonus, stage, clock);
        }
        for (int i = 0; i < stage2_viewers; ++i) {
            if (eyes.seen[i]) {
                step_bonus_eyes(view.bonus, i, eyes.cameras[i], 16.0f / 9, eyes.probes);
            }
        }
    }
    if (view.theme == pot_theme) {
        if (shared) {
            step_pot(view.pot, stage, world, clock);
        }
        for (int i = 0; i < stage2_viewers; ++i) {
            if (eyes.seen[i]) {
                step_pot_eyes(view.pot, i, world, stage, eyes.cameras[i], eyes.probes);
            }
        }
    }
    if (view.theme != lava_theme) {
        return;
    }
    LavaView& lava = view.lava;
    if (!lava.begun) { // decomp2: lava_glows_init
        lava.begun = true;
        if (world.run.course == Course::story) {
            for (LavaEyes& one : lava.eyes) {
                one.bright = one.last_bright = one.bright2 = one.last_bright2 = 0.375f;
            }
        }
    }
    if (shared) {
        step_lava(lava, stage);
    }
    for (int i = 0; i < stage2_viewers; ++i) {
        if (eyes.seen[i]) {
            step_lava_eyes(lava.eyes[i], lava.seed, world, stage, eyes.cameras[i]);
        }
    }
}

void draw_stage2_air(const Stage2View& view, const EffectViewer& viewer, const Mtx& untilt, float part,
                     Scene& scene) {
    if (view.theme == lava_theme) {
        draw_lava_air(view.lava, viewer, untilt, part, scene);
    }
    if (sea_world(view.theme)) {
        draw_sea_air(view.sea, untilt, part, scene);
    }
    if (view.theme == pot_theme) {
        draw_pot_air(view.pot, viewer.player, viewer.aspect, untilt, part, scene);
    }
    if (bubble_world(view.theme)) {
        draw_spa_steam(view.bubble, viewer.player, part, scene);
    }
    if (view.theme == bonus_theme) {
        draw_bonus_air(view.bonus, viewer.player, viewer.aspect, untilt, part, scene);
    }
}

static_assert(spa_steams == stage2_viewers); // the bath's steam, one a viewer

// decomp2: stobj_button_draw
static void draw_switch(const Stage2View& view, const StageSwitch& one, const SwitchState& state,
                        std::uint32_t tick, const Mtx& group, Scene& scene) {
    const ModelId model = view.switches[static_cast<int>(one.mode)];
    if (model < 0) {
        return;
    }
    Mtx place = multiply(group, placed(one.pos, one.rot));
    translate(place, {0, state.down, 0});
    ModelDraw& draw = add_lit(scene, model, place, Sort::translucent);
    const float pulse = 0.1f * sine(static_cast<Angle>(tick << 10));
    const float glow = std::clamp(7.5f * (-0.02f - state.down) + pulse, 0.0f, 1.0f);
    draw.add = {glow, 0.8f * glow, 0.8f * glow, 0};
}

// faded near the camera. decomp2: g_draw_wormhole_models
static void draw_wormhole(const Stage2View& view, const StageWormhole& wormhole, const Mtx& group,
                          Scene& scene) {
    if (view.wormhole.id < 0) {
        return;
    }
    const Mtx place = multiply(group, placed(wormhole.pos, wormhole.rot));
    const float alpha = near_camera_alpha(scene.camera, place, view.wormhole);
    add_lit(scene, view.wormhole.id, place, alpha < 1 ? Sort::all : Sort::none).colour.a = alpha;
}

// decomp2: g_draw_stage_models, g_draw_goalpost_models
// boat: Monkey Boat's rules for what this view draws, or none
static void draw_group(const Stage2View& view, const AnimGroup& group, const Mtx& place,
                       float seconds, const BoatStageCut* boat, Scene& scene) {
    for (const StageGoal& goal : group.goals) {
        add_lit(scene, view.base.goals[static_cast<int>(goal.kind)].id,
                  multiply(place, placed(goal.pos, goal.rot)), Sort::translucent);
    }
    for (const StageModel& model : group.models) {
        const PlaceModel found = find_model(view.base, model.name);
        const ModelId id = found.id;
        if (id < 0 || (model.flags & 8) || (boat && boat_model_hidden(*boat, group.id, found.centre))) {
            continue;
        }
        const Sort sort = (model.flags & 0x10) ? Sort::all : Sort::none;
        ModelDraw& draw = add_lit(scene, id, place, sort);
        draw.shadows = true;
        slide(draw, group.scroll, seconds);
    }
    for (const ModelInstance& instance : group.instances) {
        const ModelId id = find_model(view.base, instance.name).id;
        if (id >= 0 && !(boat && boat_instance_hidden(*boat, group.id, instance.pos.y))) {
            Mtx at = multiply(place, placed(instance.pos, instance.rot));
            scale(at, instance.scale);
            add_lit(scene, id, at, Sort::none).shadows = true;
        }
    }
}

// stage 340's box the original draws by hand (348's shells: draw_stage348_shells). decomp2: g_handle_hardcoded_special_case_stages
static void draw_special(const Stage2View& view, int stage, const Mtx& place, int group,
                         Scene& scene) {
    if (view.first < 0) {
        return;
    }
    // the sides of a box, seen only from outside
    if (stage == 340 && group == 2) {
        struct Side {
            int model;
            Vec3 pos, normal;
        };
        static constexpr Side sides[] = {
            {3, {0, 0, 0}, {1, 0, 0}},   {7, {0, 3.75f, 0}, {0, 1, 0}},
            {8, {0, 0, 0}, {-1, 0, 0}},  {9, {0, -3.75f, 0}, {0, -1, 0}},
            {10, {0, 0, 5}, {0, 0, 1}},  {11, {0, 0, -5}, {0, 0, -1}},
            {12, {0, -3.75f, 0}, {0, -1, 0}},
        };
        const Vec3 eye = inverse_point(place, inverse_point(scene.camera, {0, 0, 0}));
        for (const Side& side : sides) {
            if (dot(eye - side.pos, side.normal) >= 0) {
                add_lit(scene, view.first + side.model, place, Sort::none);
            }
        }
    }
}

// the stage's light, white, shining back along its keyframes' way. decomp2: animate_stage_light
static void move_stage_light(const Stage& stage, float steps, Light& light) {
    if (stage.light_x.empty() && stage.light_y.empty() && stage.light_z.empty()) {
        return;
    }
    const float start = 60.0f * static_cast<float>(stage.loop_start);
    const float loop = 60.0f * static_cast<float>(stage.loop_end) - start;
    float seconds = steps; // without a loop the keys are read at the step count, as the original does
    if (loop > 0) {
        steps -= loop * static_cast<float>(static_cast<int>((steps - start) / loop));
        seconds = (steps + start) / 60;
    }
    const auto at = [seconds](const std::vector<Keyframe>& keys) {
        return keys.empty() ? 0.0f : interpolate(keys, seconds);
    };
    const Vec3 way = {at(stage.light_x), at(stage.light_y), at(stage.light_z)};
    const float size = std::sqrt(sum_of_squares(way));
    if (size <= 0) {
        return;
    }
    light.direction = way * (-1 / size);
    light.colour = {1, 1, 1, 1};
}

// decomp2: animate_stage_fog, on the groups' clock (steps). Without a loop the keys are read at the
// step count itself, as the original does
static void set_fog(const Stage& stage, float steps, Scene& scene) {
    const StageFog& fog = stage.fog;
    if (!fog.on || fog.kind < 2 || fog.kind == 3 || fog.kind > 7) {
        return;
    }
    const float start = 60.0f * static_cast<float>(stage.loop_start);
    const float loop = 60.0f * static_cast<float>(stage.loop_end) - start;
    float t = steps;
    if (loop > 0) {
        t -= loop * static_cast<float>(static_cast<int>((t - start) / loop));
        t = (t + start) / 60;
    }
    follow(fog.start, t, scene.fog.start);
    follow(fog.end, t, scene.fog.end);
    follow(fog.red, t, scene.fog.colour.r);
    follow(fog.green, t, scene.fog.colour.g);
    follow(fog.blue, t, scene.fog.colour.b);
    scene.fog.kind = static_cast<FogKind>(fog.kind);
    scene.fog.on = scene.fog.end > scene.fog.start;
    if (scene.fog.on) {
        scene.clear_colour = scene.fog.colour;
    }
}

std::size_t draw_stage2(const Stage2View& view, const Stage& stage, const World& last, const World& world,
                        const Mtx& untilt, float part, Scene& scene) {
    scene.clear_colour = view.base.sky;
    scene.ambient = view.base.ambient;
    scene.lights = view.base.lights;
    if (!scene.lights.empty()) {
        move_stage_light(stage, static_cast<float>(world.stage_time) + part, scene.lights.front());
    }
    // the background's own light group (6 and 7 in the original), its ambient where it has its own
    Colour background_ambient = scene.ambient;
    bool own_ambient = false;
    if (view.background_has_sun) {
        scene.lights.push_back(view.background_sun);
    }
    if (view.theme == whale_theme) {
        light_whale(view.whale, part, scene);
    }
    if (view.theme == base_theme && view.background_has_sun) {
        light_base(static_cast<float>(background_clock(view, world)) + part, scene.lights.back(), background_ambient);
        own_ambient = true;
    }
    if (view.theme == bonus_theme && view.background_has_sun && view.bonus.has_sky && scene.lights.size() >= 2) {
        light_bonus(view.bonus, part, scene.lights.front(), scene.lights.back(), background_ambient);
        own_ambient = true;
    }
    const float stage_seconds = (static_cast<float>(world.tick) + part) / 60;
    set_fog(stage, static_cast<float>(world.stage_time) + part, scene);
    const float seconds = (static_cast<float>(background_clock(view, world)) + part) / 60;
    const std::size_t background_from = scene.models.size();
    draw_background(view, stage, untilt, seconds, part, scene);
    for (std::size_t m = background_from; own_ambient && m < scene.models.size(); ++m) {
        scene.models[m].own_ambient = true;
        scene.models[m].ambient = background_ambient;
    }

    const std::size_t drawn = scene.models.size();
    if (view.background_only) {
        return drawn;
    }
    std::size_t switches = 0;
    BoatStageCut boat_cut{inverse_point(scene.camera, {0, 0, 0}), world.boat.course == 2};
    const BoatStageCut* boat = world.screen == Screen::boat ? &boat_cut : nullptr;
    for (std::size_t i = 0; i < stage.groups.size(); ++i) {
        const AnimGroup& group = stage.groups[i];
        Mtx place = between(last.groups[i].transform, world.groups[i].transform, part);
        if (boat) {
            place = multiply(translation({0, boat_group_lift(*boat, group.id), 0}), place);
        }
        draw_group(view, group, place, stage_seconds, boat, scene);
        draw_special(view, stage.id, place, static_cast<int>(i), scene);
        for (const StageSwitch& one : group.switches) {
            if (switches < world.switches.size()) {
                draw_switch(view, one, world.switches[switches++], world.tick, place, scene);
            }
        }
        for (const StageWormhole& wormhole : group.wormholes) {
            draw_wormhole(view, wormhole, place, scene);
        }
    }
    // the light through the waves on all of it. decomp2: g_draw_stage's stageEnvMapFunc
    const int waves = sea_world(view.theme) ? add_sea_caustics(view.sea, untilt, part, scene) : -1;
    for (std::size_t m = drawn; waves >= 0 && m < scene.models.size(); ++m) {
        if (scene.models[m].surface < 0) {
            scene.models[m].surface = waves;
        }
    }
    if (view.theme == park_theme) {
        draw_park_shadow(view.park, view.base, stage, seconds, scene);
    }
    if (view.theme == whale_theme) {
        draw_whale_water(view.whale, stage, untilt, seconds, part, scene);
    }
    return drawn;
}
