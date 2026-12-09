// The boiling pot's wind, leaves and their shadows, soup, vapour and fires. decomp2: bg_pot.c
#include "view/theme2_pot.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "render/renderer.hpp"
#include "view/draw.hpp"
#include "world/course.hpp"

#include <algorithm>
#include <cmath>

static int any_angle(std::uint32_t& seed) {
    return static_cast<int>(roll(seed) * 32768);
}

static bool heads(std::uint32_t& seed) {
    return roll(seed) < 0.5f;
}

static const BackgroundObject& object_at(const Stage& stage, PotAt at) {
    return (at.foreground ? stage.foreground : stage.background)[at.object];
}

static bool is(PotAt at, bool foreground, std::size_t index) {
    return at.foreground == foreground && at.object == index;
}

// the object's place in the world, turned only or scaled too
static Mtx turned(const BackgroundObject& object) {
    return placed(object.pos, object.rot);
}

static Mtx object_place(const BackgroundObject& object) {
    Mtx m = placed(object.pos, object.rot);
    scale(m, object.scale);
    return m;
}

static PlaceModel find_prefix(const StageView& base, const std::string& prefix) {
    for (const auto& [name, model] : base.models) {
        if (name.starts_with(prefix)) {
            return model;
        }
    }
    return {};
}

// what of the background is the pot's. decomp2: pot_model_find_proc, pot_obj_find_proc
static void find_parts(PotView& pot, const StageView& base, const Stage& stage,
                       const std::map<std::string, std::vector<Mtx>>& skins, const Renderer& renderer) {
    pot.ring_model = find_prefix(base, "POD_RENZ_FREA_").id;
    pot.ring_radius = find_prefix(base, "POD_RENZ_FREA_").radius;
    pot.foam = find_model(base, "POD_POD_AWA_A");
    pot.soup = find_model(base, "POD_POD_SUIMEN_A");
    pot.steam_picture = renderer_model_texture(renderer, find_model(base, "POD_YUGE_A").id);
    pot.spark_model = find_model(base, "POD_FIRE_POWDER_A").id;
    pot.vapour_picture = renderer_model_texture(renderer, find_prefix(base, "POD_SUIJOKI_").id);
    for (const auto& [name, model] : base.models) {
        if (name.starts_with("POD_SHADOWMAKE_") && pot.layer_count < static_cast<int>(pot.layers.size())) {
            pot.layers[pot.layer_count++].picture = renderer_model_texture(renderer, model.id);
        }
    }
    for (const bool foreground : {false, true}) {
        const std::vector<BackgroundObject>& list = foreground ? stage.foreground : stage.background;
        for (std::size_t i = 0; i < list.size(); ++i) {
            const std::string& name = list[i].model;
            const PotAt at = {foreground, static_cast<std::uint16_t>(i), list[i].flags, object_place(list[i])};
            if (name.starts_with("POD_SUN_")) {
                pot.has_sun = true;
                pot.sun = at;
                pot.sun_centre = find_model(base, name).centre;
                pot.sun_radius = find_model(base, name).radius;
            } else if (name.starts_with("POD_LEAVES_") && skins.contains(name)) {
                pot.has_leaves = true;
                pot.leaves = at;
            } else if (name == "POD_POD_A" && pot.pod_count < static_cast<int>(pot.pods.size())) {
                pot.pods[pot.pod_count++].at = at;
            } else if (name.starts_with("POD_FIRE_") && pot.fire_count < static_cast<int>(pot.fires.size())) {
                pot.fire_models[pot.fire_count] = find_model(base, name).id;
                LavaFire& fire = pot.fires[pot.fire_count++];
                fire.foreground = foreground;
                fire.object = at.object;
            }
        }
    }
}

// a spiral of four turns round the sun. decomp2: pot_flare_init
static void start_flare(PotView& pot, const StageView& base, const Stage& stage) {
    if (!pot.has_sun) {
        return;
    }
    const float radius = find_model(base, object_at(stage, pot.sun).model).radius;
    for (int k = 0; k < pot_rings; ++k) {
        const int i = pot_rings - k;
        Mtx turn = identity();
        rotate_z(turn, static_cast<int>(65536.0f * (4.0f * static_cast<float>(i) / 20)) & 0xFFFF);
        pot.rings[k] = transform_vector(turn, {0.3f * radius * static_cast<float>(i) / 20, 0, 0});
    }
}

// decomp2: pot_leaves_init
static void start_leaves(PotView& pot, const Stage& stage, const std::map<std::string, std::vector<Mtx>>& skins) {
    if (!pot.has_leaves) {
        return;
    }
    const std::vector<Mtx>& rest_inverse = skins.at(object_at(stage, pot.leaves).model);
    pot.bone_count = std::min(static_cast<int>(rest_inverse.size()), pot_leaf_bones);
    std::uint32_t& seed = pot.seed;
    for (int i = 0; i < pot.bone_count; ++i) {
        pot.rest_inverse[i] = rest_inverse[i];
        pot.rest[i] = inverse(rest_inverse[i]);
        PotLeafBone& bone = pot.bones[i];
        bone.pos = {roll(seed) - 0.5f, roll(seed) - 0.5f, roll(seed) - 0.5f};
        bone.last = bone.pos;
        bone.vel = {roll(seed) - 0.5f, roll(seed) - 0.5f, roll(seed) - 0.5f};
        for (int& phase : bone.phase) {
            phase = any_angle(seed);
        }
        for (int& speed : bone.phase_speed) {
            speed = static_cast<int>(1638.4f * (0.5f + roll(seed)));
        }
        bone.amp.x = 0.02f * (1 + roll(seed));
        bone.amp.y = 0.1f * (1 + roll(seed));
        bone.amp.z = 0.1f * (1 + roll(seed));
    }
}

// up from the soup's middle at first, in a column. decomp2: pot_vapour_init
static void start_vapour(PotView& pot, PotPod& pod, const BackgroundObject& object) {
    Mtx m = object_place(object);
    translate(m, pot.soup.centre);
    for (int k = 0; k < pot_puffs; ++k) {
        PotPuff& puff = pod.puffs[k];
        const float t = 0.0625f * static_cast<float>(pot_puffs - k);
        puff.timer = static_cast<int>(90 + 180 * (1 - t));
        puff.size = puff.last_size = 179.2f;
        puff.end_size = puff.size * (0.2f + 0.8f * roll(pot.seed));
        puff.pos = puff.last = transform_point(m, {0, 512 * t, 0});
        puff.vel = {roll(pot.seed) - 0.5f, roll(pot.seed) - 0.5f, roll(pot.seed) - 0.5f};
        puff.turn = puff.last_turn = any_angle(pot.seed);
        puff.spin = 128 * (roll(pot.seed) - 0.5f);
        puff.alpha = puff.last_alpha = 1;
        puff.born = true;
    }
}

// a darker colour for the soup at the end of the clock. decomp2: pot_pods_init
static void start_pods(PotView& pot, const Stage& stage) {
    std::uint32_t& seed = pot.seed;
    for (int i = 0; i < pot.pod_count; ++i) {
        PotPod& pod = pot.pods[i];
        pod.foam = pod.last_foam = roll(seed);
        pod.foam_speed = (0.5f + 0.5f * roll(seed)) / 60;
        pod.squash = pod.last_squash = 1;
        pod.soup = pod.last_soup = {1, 1, 1};
        pod.bright = pod.last_bright = 0;
        Vec3& end = pod.soup_end;
        end.z = 0.1f + 0.5f * roll(seed);
        end.y = end.z + 0.5f * (1 - end.z) * (0.5f + 0.5f * roll(seed));
        end.x = end.y + 0.5f * (1 - end.y) * (0.5f + 0.5f * roll(seed));
        pod.bright_end = 0.2f * (3 - (end.z + (end.x + end.y))) * (0.25f + 0.75f * roll(seed));
        start_vapour(pot, pod, object_at(stage, pod.at));
    }
}

// decomp2: pot_steam_init
static void start_steam(PotSteam& steam, std::uint32_t& seed) {
    steam = {};
    steam.pos[0] = steam.last_pos[0] = roll(seed);
    steam.pos[1] = steam.last_pos[1] = roll(seed);
    roll(seed); // its z, never used
    steam.vel_y = 0.025f;
    steam.bend_scale[0] = 0.2f + 0.2f * roll(seed);
    steam.bend_scale[1] = 0.2f + 0.2f * roll(seed);
    if (heads(seed)) {
        steam.bend_scale[0] *= -1;
    }
    if (heads(seed)) {
        steam.bend_scale[1] *= -1;
    }
    steam.bend_speed[0] = -(0.4f + 0.25f * roll(seed));
    steam.bend_speed[1] = -(0.4f + 0.25f * roll(seed));
    steam.size[0] = 1 + 0.2f * roll(seed);
    steam.size[1] = 1 + 0.2f * roll(seed);
    for (int c = 0; c < 4; ++c) {
        steam.alpha[c] = steam.last_alpha[c] = 255;
    }
}

// decomp2: pot_shadow_init
static void start_shadows(PotView& pot) {
    std::uint32_t& seed = pot.seed;
    for (int i = 0; i < pot.layer_count; ++i) {
        PotShadowLayer& layer = pot.layers[i];
        layer.pos[0] = roll(seed) - 0.5f;
        layer.pos[1] = roll(seed) - 0.5f;
        layer.swing = {0.2f * (roll(seed) - 0.5f), 0.2f * (roll(seed) - 0.5f), 0};
        layer.last_swing = layer.swing;
        layer.scale[0] = heads(seed) ? -1.0f : 1.0f;
        layer.scale[1] = heads(seed) ? -1.0f : 1.0f;
        layer.wind = 0.2f * roll(seed);
        layer.wind_vel = 0.2f * (roll(seed) - 0.5f);
        layer.wind_spring = 0.01f * (1 + 4 * roll(seed));
        for (int& phase : layer.phase) {
            phase = any_angle(seed);
        }
        for (int& speed : layer.phase_speed) {
            speed = static_cast<int>(2184.5334f * (roll(seed) - 0.5f));
        }
        layer.amp = {0.001f * (1 + roll(seed)), 0.001f * (1 + roll(seed)), 0.001f * (1 + roll(seed))};
    }
}

void start_pot(PotView& pot, const StageView& base, const Stage& stage,
               const std::map<std::string, std::vector<Mtx>>& skins, const Renderer& renderer) {
    const std::uint32_t seed = stage.id * 7919u + 21;
    pot = {};
    pot.seed = seed;
    // decomp2: bg_pot_init's vapourMode: these show it only in the passes with polydisp flag 1
    for (const int quiet : {0x27, 0xF2, 0xF3, 0xF7, 0xF9, 0x10B, 0x10C}) {
        pot.vapour = pot.vapour && stage.id != quiet;
    }
    find_parts(pot, base, stage, skins, renderer);
    PotWind& wind = pot.wind;
    wind.on = heads(pot.seed);
    wind.timer = static_cast<int>(240 * roll(pot.seed));
    wind.now = {2 * (roll(pot.seed) - 0.5f), 0.1f * (roll(pot.seed) - 0.5f), 2 * (roll(pot.seed) - 0.5f)};
    Mtx turn = identity();
    rotate_y(turn, any_angle(pot.seed));
    rotate_x(turn, static_cast<int>(roll(pot.seed) * 512) - 0x100);
    wind.dir = transform_vector(turn, {0, 0, -1});
    start_flare(pot, base, stage);
    start_leaves(pot, stage, skins);
    start_pods(pot, stage);
    for (PotSteam& steam : pot.steams) {
        start_steam(steam, pot.seed);
    }
    for (int i = 0; i < pot.fire_count; ++i) {
        start_lava_fire(pot.fires[i], pot.seed);
    }
    start_shadows(pot);
}

// each bone springs back and swings with the wind. decomp2: pot_leaves_tick
static void step_leaves(PotView& pot, const Stage& stage) {
    if (!pot.has_leaves) {
        return;
    }
    const Vec3 wind = inverse_vector(turned(object_at(stage, pot.leaves)), pot.wind.now);
    const float strength = length(wind);
    for (int i = 0; i < pot.bone_count; ++i) {
        PotLeafBone& bone = pot.bones[i];
        bone.last = bone.pos;
        bone.vel = bone.vel + (wind - bone.vel) * 0.02f;
        float swing[3];
        for (int axis = 0; axis < 3; ++axis) {
            bone.phase[axis] = static_cast<std::int16_t>(bone.phase[axis] +
                                                         static_cast<std::int16_t>(static_cast<float>(bone.phase_speed[axis]) * strength));
        }
        swing[0] = strength * bone.amp.x * sine(bone.phase[0]);
        swing[1] = strength * bone.amp.y * sine(bone.phase[1]);
        swing[2] = strength * bone.amp.z * sine(bone.phase[2]);
        bone.vel = bone.vel + Vec3{swing[0], swing[1], swing[2]};
        bone.vel = bone.vel - bone.pos * 0.02f;
        bone.pos = bone.pos + bone.vel;
    }
}

// rise, drift with the wind, grow, spin, fade; new ones from the soup. decomp2: pot_vapour_tick
static void step_vapour(PotView& pot, PotPod& pod, const BackgroundObject& object) {
    std::uint32_t& seed = pot.seed;
    const float radius = pot.soup.radius;
    const Vec3 wind = transform_vector(turned(object), pot.wind.now);
    Mtx m = object_place(object);
    translate(m, pot.soup.centre);
    const Vec3 up = with_length(transform_vector(m, {0, 1, 0}), 0.016f);
    for (PotPuff& puff : pod.puffs) {
        puff.born = puff.timer == 0;
        if (puff.timer == 0) {
            puff.timer = static_cast<int>(180 * (1 + roll(seed)));
            puff.size = 1.4f * radius;
            puff.end_size = puff.size * (0.2f + 0.8f * roll(seed));
            Mtx spun = m;
            rotate_y(spun, any_angle(seed));
            puff.pos = transform_point(spun, {radius * (0.5f * (roll(seed) - 0.5f)), 0, 0});
            puff.vel = {roll(seed) - 0.5f, roll(seed) - 0.5f, roll(seed) - 0.5f};
            puff.vel.x += up.x * (5 + 5 * roll(seed));
            puff.vel.y += up.y * (5 + 5 * roll(seed));
            puff.vel.z += up.z * (5 + 5 * roll(seed));
            puff.turn = any_angle(seed);
            puff.spin = 512 * (roll(seed) - 0.5f);
            puff.alpha = 0;
        }
        puff.last = puff.pos;
        puff.last_size = puff.size;
        puff.last_turn = puff.turn;
        puff.last_alpha = puff.alpha;
        puff.vel = puff.vel + up;
        puff.vel = puff.vel + (wind - puff.vel) * 0.005f;
        puff.pos = puff.pos + puff.vel;
        puff.spin = static_cast<float>(static_cast<std::int16_t>(0.998f * puff.spin));
        puff.turn = static_cast<std::int16_t>(puff.turn + static_cast<int>(puff.spin));
        if (static_cast<float>(puff.timer) > 24) {
            puff.size += 0.01f * (puff.end_size - puff.size);
        } else {
            puff.size = square_root(1.03f * (puff.size * puff.size));
        }
        if (static_cast<float>(puff.timer) > 30) {
            puff.alpha += 0.05f * (1 - puff.alpha);
        } else {
            puff.alpha *= 1 - 1 / static_cast<float>(puff.timer + 1);
        }
        puff.timer -= 1;
    }
}

// the soup darkens and the foam squashes as the clock runs out. decomp2: pot_pods_tick
static void step_pods(PotView& pot, const Stage& stage, const World& world) {
    const int full = floor_clock(world.run);
    float heat = 0, pull = 0;
    if (world.screen == Screen::stage && full > 0) {
        heat = 1 - static_cast<float>(world.clock) / static_cast<float>(full);
        pull = world.clock < full ? 1 / static_cast<float>(full) : 0;
    }
    for (int i = 0; i < pot.pod_count; ++i) {
        PotPod& pod = pot.pods[i];
        pod.last_foam = pod.foam;
        pod.last_squash = pod.squash;
        pod.last_soup = pod.soup;
        pod.last_bright = pod.bright;
        pod.foam += pod.foam_speed;
        pod.squash += 0.2f * ((1 - 0.7f * heat) - pod.squash);
        pod.soup = pod.soup + (pod.soup_end - pod.soup) * pull;
        pod.bright += pull * (pod.bright_end - pod.bright);
        step_vapour(pot, pod, object_at(stage, pod.at));
    }
}

// decomp2: pot_shadow_tick
static void step_shadows(PotView& pot) {
    const float strength = length(pot.wind.now);
    for (int i = 0; i < pot.layer_count; ++i) {
        PotShadowLayer& layer = pot.layers[i];
        layer.last_swing = layer.swing;
        layer.wind_vel += layer.wind_spring * (0.05f * (strength - layer.wind) - layer.wind_vel);
        layer.wind += layer.wind_vel;
        const float w = layer.wind;
        for (int axis = 0; axis < 3; ++axis) {
            layer.phase[axis] = static_cast<std::int16_t>(layer.phase[axis] +
                                                          static_cast<std::int16_t>(static_cast<float>(layer.phase_speed[axis]) * w));
        }
        layer.swing.x += w * layer.amp.x * sine(layer.phase[0]);
        layer.swing.y += w * layer.amp.y * sine(layer.phase[1]);
        layer.swing.z += w * layer.amp.z * sine(layer.phase[2]);
    }
}

// on and off at random, blowing toward the way picked at load. decomp2: bg_pot_tick
static void step_wind(PotWind& wind, std::uint32_t& seed) {
    wind.timer -= 1;
    if (wind.timer < 0) {
        wind.timer = static_cast<int>(240 * roll(seed));
        wind.on = !wind.on;
        if (wind.on) {
            const float f = 0.25f + 0.75f * roll(seed);
            wind.target.x = f * (wind.dir.x + (0.2f * roll(seed) - 0.1f));
            wind.target.y = f * (wind.dir.y + (0.2f * roll(seed) - 0.1f));
            wind.target.z = f * (wind.dir.z + (0.2f * roll(seed) - 0.1f));
        } else {
            wind.target = {0, 0, 0};
        }
    }
    wind.vel = wind.vel + ((wind.target - wind.now) * 0.1f - wind.vel) * 0.01f;
    wind.now = wind.now + wind.vel;
}

void step_pot(PotView& pot, const Stage& stage, const World& world, std::uint32_t clock) {
    pot.still = pot.steps > 0 && clock == pot.tick;
    pot.tick = clock;
    pot.steps += 1;
    if (!pot.begun) {
        pot.begun = true;
        if (world.run.course == Course::story) { // decomp2: pot_steam_init on story courses
            for (PotSteam& steam : pot.steams) {
                std::fill(std::begin(steam.alpha), std::end(steam.alpha), 0.0f);
                std::fill(std::begin(steam.last_alpha), std::end(steam.last_alpha), 0.0f);
            }
        }
    }
    if (pot.still) { // decomp2: is_game_paused_and_in_view_stage
        return;
    }
    step_wind(pot.wind, pot.seed);
    step_leaves(pot, stage);
    step_pods(pot, stage, world);
    for (int i = 0; i < pot.fire_count; ++i) {
        LavaFire& fire = pot.fires[i];
        const BackgroundObject& object = (fire.foreground ? stage.foreground : stage.background)[fire.object];
        for (int n = step_lava_fire(fire, pot.seed); n > 0; --n) {
            throw_lava_spark(pot.sparks, pot.seed, object, 0.6f);
        }
    }
    step_lava_sparks(pot.sparks, pot.seed);
    step_shadows(pot);
}

// the leaves' shadows multiplied in, from above. decomp2: pot_light_assign, pot_envmap
static int add_shadows(const PotView& pot, const Mtx& untilt, float part, Scene& scene) {
    if (pot.layer_count == 0 || static_cast<int>(scene.surfaces.size()) >= max_surfaces) {
        return -1;
    }
    Surface& surface = scene.surfaces.emplace_back();
    surface.kind = SurfaceKind::leaf_shadow;
    Mtx from_above = identity();
    rotate_x(from_above, 0x3800);
    scale(from_above, {0.0015f, 0.0015f, 0.0015f});
    surface.place = multiply(from_above, inverse(untilt));
    for (int i = 0; i < 3; ++i) {
        if (i >= pot.layer_count) {
            surface.layers[i][0] = surface.layers[i][1] = 0; // white
            continue;
        }
        const PotShadowLayer& layer = pot.layers[i];
        const Vec3 swing = layer.last_swing + (layer.swing - layer.last_swing) * part;
        surface.pictures[i] = layer.picture;
        surface.layers[i][0] = layer.scale[0];
        surface.layers[i][1] = layer.scale[1];
        surface.layers[i][2] = layer.pos[0] + swing.x;
        surface.layers[i][3] = layer.pos[1] + swing.y;
    }
    return static_cast<int>(scene.surfaces.size()) - 1;
}

// each bone moved by its own swing. decomp2: pot_leaves_deferred_draw
static void pose_leaves(const PotView& pot, float part, ModelDraw& draw, Scene& scene) {
    draw.first_bone = static_cast<int>(scene.bones.size());
    for (int i = 0; i < pot.bone_count; ++i) {
        const PotLeafBone& bone = pot.bones[i];
        Mtx pose = pot.rest[i];
        translate(pose, bone.last + (bone.pos - bone.last) * part);
        scene.bones.push_back(multiply(pose, pot.rest_inverse[i]));
    }
}

bool draw_pot_object(const PotView& pot, const BackgroundObject& object, bool foreground, std::size_t index,
                     const Mtx& untilt, float part, ModelDraw& draw, Scene& scene) {
    part = pot.still ? 1 : part;
    for (int i = 0; i < pot.fire_count; ++i) {
        if (pot.fires[i].foreground == foreground && pot.fires[i].object == index) {
            return false; // its flames are drawn in its place
        }
    }
    if (pot.has_leaves && is(pot.leaves, foreground, index)) {
        draw.sort = Sort::all;
        draw.sort_whole = true;
        pose_leaves(pot, part, draw, scene);
        return true;
    }
    // decomp2: pot_obj_find_proc's flag 0x01000000: the rock, stove, table, tent, glasses, firewood,
    // pots and trees
    const std::string& name = object.model;
    bool shaded = name == "POD_ROCK_A" || name == "POD_KAMADO_A" || name == "POD_TABLE_A";
    for (const char* prefix : {"POD_TENT_", "POD_GLASS_", "POD_MAKI_", "POD_TUBO_", "POD_TREE_"}) {
        shaded = shaded || name.starts_with(prefix);
    }
    if (shaded) {
        draw.surface = add_shadows(pot, foreground ? identity() : untilt, part, scene);
    }
    return true;
}

// the foam, slid and squashed, and the soup tinted over it, in the pot's place. decomp2: pot_pod_deferred_draw
static void draw_pod(const PotView& pot, const PotPod& pod, const Mtx& place, float part, Scene& scene) {
    if (pot.soup.id < 0) {
        return;
    }
    // both sort at the soup's middle, the foam first
    const Vec3 middle = transform_point(scene.camera, transform_point(place, pot.soup.centre));
    const auto away = [&](const PlaceModel& model) {
        Vec3 at = transform_point(scene.camera, transform_point(place, model.centre));
        at.z = std::min(at.z, 0.0f);
        return length(at);
    };
    ModelDraw& soup = add_model(scene, pot.soup.id, place, Sort::all);
    soup.sort_whole = true;
    soup.depth_write = false;
    const Vec3 tint = pod.last_soup + (pod.soup - pod.last_soup) * part;
    soup.colour = {tint.x, tint.y, tint.z, 1};
    soup.add = {0, 0, 0, pod.last_bright + (pod.bright - pod.last_bright) * part};
    if (pot.foam.id < 0) {
        return;
    }
    ModelDraw& foam = add_model(scene, pot.foam.id, place, Sort::all);
    foam.sort_whole = true;
    foam.depth_write = false;
    const float slid = pod.last_foam + (pod.foam - pod.last_foam) * part;
    foam.uv_scroll[1] = slid - std::floor(slid);
    foam.uv_scale_v = pod.last_squash + (pod.squash - pod.last_squash) * part;
    Vec3 soup_at = middle;
    soup_at.z = std::min(soup_at.z, 0.0f);
    foam.sort_offset = length(soup_at) - away(pot.foam);
}

void draw_pot_things(const PotView& pot, const Stage& stage, const Mtx& untilt, float part, Scene& scene) {
    part = pot.still ? 1 : part;
    for (int i = 0; i < pot.pod_count; ++i) {
        const PotPod& pod = pot.pods[i];
        const BackgroundObject& object = object_at(stage, pod.at);
        if (object.flags & 1) {
            draw_pod(pot, pod, multiply(pod.at.foreground ? identity() : untilt, object_place(object)), part, scene);
        }
    }
    for (int i = 0; i < pot.fire_count; ++i) {
        const LavaFire& fire = pot.fires[i];
        const BackgroundObject& object = (fire.foreground ? stage.foreground : stage.background)[fire.object];
        const ModelId model = pot.fire_models[i];
        if ((object.flags & 1) && model >= 0) {
            draw_lava_flames(model, fire, multiply(fire.foreground ? identity() : untilt, object_place(object)),
                             part, scene);
        }
    }
    draw_lava_sparks(pot.sparks, pot.spark_model, untilt, part, scene);
}
