// The volcano's lava, fall and fires. decomp2: bg_lava.c, effect.c's BGBTMFIRE_PTCL
#include "view/theme2_lava.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "render/renderer.hpp"
#include "view/draw.hpp"

#include <algorithm>
#include <cmath>

static constexpr float spark_red = 0.85f, spark_green = 0.48f, spark_blue = 0.3f;

static int any_angle(std::uint32_t& seed) {
    return static_cast<int>(roll(seed) * 32768);
}

static float remainder(float value) {
    return value - std::floor(value);
}

static PlaceModel find_prefix(const StageView& base, const std::string& prefix) {
    for (const auto& [name, model] : base.models) {
        if (name.starts_with(prefix)) {
            return model;
        }
    }
    return {};
}

// decomp2: bg_lava_init's scrolls, lava_falls_init
static void start_scroll(LavaScroll& scroll, std::uint32_t& seed) {
    scroll.picture = roll(seed);
    scroll.picture_speed = -0.0020833334f * (0.9f + 0.2f * roll(seed));
    scroll.bend = roll(seed);
    scroll.bend_speed = -0.004166667f * (0.9f + 0.2f * roll(seed));
}

// the bones' rest places, and two waves spread along them. decomp2: lava_fall_init_bones
static void start_fall(LavaFall& fall, const std::vector<Mtx>& rest_inverse, std::uint32_t& seed) {
    fall.bone_count = std::min(static_cast<int>(rest_inverse.size()), lava_fall_bones);
    int sway = any_angle(seed), wave = any_angle(seed);
    for (int i = 0; i < fall.bone_count; ++i) {
        LavaFallBone& bone = fall.bones[i];
        fall.rest_inverse[i] = rest_inverse[i];
        bone.rest = inverse(rest_inverse[i]);
        bone.sway = sway;
        bone.sway_speed = static_cast<int>(384 * (1 + roll(seed)));
        bone.wave = wave;
        bone.wave_speed = static_cast<int>(24 * (1 + roll(seed)));
        sway += 0x10000 / fall.bone_count;
        wave += 0x10000 / fall.bone_count;
    }
}

// decomp2: lava_fires_init
void start_lava_fire(LavaFire& fire, std::uint32_t& seed) {
    fire.spark_due = roll(seed);
    for (int j = 0; j < 4; ++j) {
        LavaFlame& flame = fire.flames[j];
        flame.t = flame.last_t = static_cast<float>(4 - j) / 4;
        flame.speed = 1.0f / 18;
        flame.end_width = 1 + 0.5f * roll(seed);
        flame.width = flame.last_width = 0;
        flame.height = 0.75f + 0.5f * roll(seed);
        flame.turn_y = any_angle(seed);
        flame.turn_z = static_cast<int>(roll(seed) * 4096) - 0x800;
    }
}

// decomp2: lava_glows_init, lava_embers_init
static void start_eyes(LavaEyes& eyes, std::uint32_t& seed) {
    eyes = {};
    eyes.u = eyes.last_u = roll(seed);
    eyes.u_vel = 0.0016666667f * roll(seed);
    Mtx turn = identity();
    rotate_y(turn, any_angle(seed));
    rotate_x(turn, any_angle(seed));
    eyes.axis = transform_vector(turn, {0, 0, -1});
    eyes.angle = any_angle(seed);
    eyes.angle_speed = static_cast<int>(roll(seed) * 32768) & 0x20F;
    for (LavaEmber& ember : eyes.embers) {
        ember.pos = {8 * roll(seed), 8 * roll(seed), 8 * roll(seed)};
        ember.base_radius = ember.radius = 0.02f * (1 + roll(seed));
        ember.life = static_cast<int>(15 * roll(seed));
    }
}

// what of the background is the volcano's. decomp2: lava_obj_find_proc
static void find_objects(LavaView& lava, const StageView& base, const Stage& stage,
                         const std::map<std::string, std::vector<Mtx>>& skins) {
    for (const bool foreground : {false, true}) {
        const std::vector<BackgroundObject>& list = foreground ? stage.foreground : stage.background;
        for (std::size_t i = 0; i < list.size(); ++i) {
            const std::string& name = list[i].model;
            if (find_model(base, name).id < 0) {
                continue;
            }
            const LavaScroll at = {foreground, static_cast<std::uint16_t>(i)};
            // every name it matches: a fountain is two surfaces
            for (const char* prefix : {"LAV_LAVABASE_", "LAV_LAVA_", "LAV_LAVA_FUNSUI_"}) {
                if (name.starts_with(prefix) && lava.scroll_count < static_cast<int>(lava.scrolls.size())) {
                    lava.scrolls[lava.scroll_count++] = at;
                }
            }
            const auto skin = skins.find(name);
            if (name.starts_with("LAV_DRAGON_LAVA_") && skin != skins.end() &&
                lava.fall_count < static_cast<int>(lava.falls.size())) {
                lava.falls[lava.fall_count++].scroll = at;
            }
            if (name.starts_with("LAV_FIRE_") && lava.fire_count < static_cast<int>(lava.fires.size())) {
                LavaFire& fire = lava.fires[lava.fire_count++];
                fire.foreground = foreground;
                fire.object = at.object;
            }
        }
    }
}

void start_lava(LavaView& lava, const StageView& base, const Stage& stage,
                const std::map<std::string, std::vector<Mtx>>& skins, const Renderer& renderer) {
    lava.seed = stage.id * 7919u + 17;
    lava.begun = false;
    lava.scroll_count = lava.fall_count = lava.fire_count = 0;
    // decomp2: lava_model_find_proc
    lava.glow_picture = renderer_model_texture(renderer, find_model(base, "LAV_YOUGAN_LIGHT_A").id);
    lava.ember_picture = renderer_model_texture(renderer, find_model(base, "LAV_FIRE_POWDER_A").id);
    lava.spark_model = find_model(base, "LAV_FIRE_POWDER_B").id;
    lava.bend_picture = renderer_model_texture(renderer, find_model(base, "LAV_YOUGAN_INDMAP_A").id);
    lava.flame_model = find_prefix(base, "LAV_FIRE_A").id;
    lava.fire_glow = find_prefix(base, "LAV_FIRE_GROW_");
    find_objects(lava, base, stage, skins);
    std::uint32_t& seed = lava.seed;
    for (int i = 0; i < lava.scroll_count; ++i) {
        start_scroll(lava.scrolls[i], seed);
    }
    for (int i = 0; i < lava.fall_count; ++i) {
        LavaFall& fall = lava.falls[i];
        start_scroll(fall.scroll, seed);
        const std::vector<BackgroundObject>& list = fall.scroll.foreground ? stage.foreground : stage.background;
        start_fall(fall, skins.at(list[fall.scroll.object].model), seed);
    }
    for (int i = 0; i < lava.fire_count; ++i) {
        start_lava_fire(lava.fires[i], seed);
    }
    for (LavaEyes& eyes : lava.eyes) {
        start_eyes(eyes, seed);
    }
    for (LavaSpark& spark : lava.sparks) {
        spark.steps = 0;
    }
}

static void step_scroll(LavaScroll& scroll) {
    scroll.picture = remainder(scroll.picture + scroll.picture_speed);
    scroll.bend = remainder(scroll.bend + scroll.bend_speed);
}

// decomp2: lava_fires_tick's spark, effect_bgbtmfire_ptcl_init
void throw_lava_spark(std::array<LavaSpark, lava_sparks>& sparks, std::uint32_t& seed,
                      const BackgroundObject& object, float size) {
    for (LavaSpark& spark : sparks) {
        if (spark.steps > 0) {
            continue;
        }
        spark.steps = static_cast<int>(120 * (0.25f + roll(seed)));
        spark.pos = spark.last = object.pos;
        spark.end_size = size * object.scale.x * (1 + roll(seed));
        spark.size = spark.last_size = 0;
        spark.vel = {object.scale.x * (roll(seed) - 0.5f), object.scale.y * (0.5f + roll(seed)),
                     object.scale.z * (roll(seed) - 0.5f)};
        spark.turn = spark.last_turn = any_angle(seed);
        spark.spin = 2048 * (roll(seed) - 0.5f);
        spark.colour = {spark_red, spark_green, spark_blue, 1};
        return;
    }
}

// decomp2: lava_fires_tick
int step_lava_fire(LavaFire& fire, std::uint32_t& seed) {
    fire.last_glow = fire.glow;
    fire.glow = 0.95f + 0.1f * roll(seed);
    for (LavaFlame& flame : fire.flames) {
        flame.last_t = flame.t;
        flame.last_width = flame.width;
        flame.t += flame.speed;
        flame.width += 0.5f * (flame.end_width - flame.width);
        if (flame.t > 1) {
            flame.t -= std::floor(flame.t);
            flame.end_width = 1 + 0.5f * roll(seed);
            flame.width = 0;
            flame.height = 0.75f + 0.5f * roll(seed);
            flame.turn_y = any_angle(seed);
            flame.turn_z = static_cast<int>(3072 * (roll(seed) - 0.5f));
        }
    }
    int sparks = 0;
    fire.spark_due += 1.0f / 30;
    while (fire.spark_due > 1) {
        sparks += 1;
        fire.spark_due -= 1;
    }
    return sparks;
}

// rises, jitters, grows and flickers; reddens as it goes. decomp2: effect_bgbtmfire_ptcl_main
static void step_spark(LavaSpark& spark, std::uint32_t& seed) {
    spark.last = spark.pos;
    spark.last_size = spark.size;
    spark.last_turn = spark.turn;
    spark.vel.y += 0.024f;
    spark.vel = spark.vel * 0.99f;
    const float jitter = length(spark.vel);
    spark.pos.x += spark.vel.x + jitter * (roll(seed) - 0.5f);
    spark.pos.y += spark.vel.y + jitter * (roll(seed) - 0.5f);
    spark.pos.z += spark.vel.z + jitter * (roll(seed) - 0.5f);
    spark.spin *= 0.98f;
    spark.turn += static_cast<int>(spark.spin);
    spark.size += 0.1f * (spark.end_size - spark.size);
    spark.flicker = 0.1f + 0.9f * roll(seed);
    if (spark.steps < 15) {
        float t = static_cast<float>(spark.steps) / static_cast<float>(spark.steps + 1);
        spark.colour.r *= t;
        t *= t;
        spark.colour.g *= t;
        spark.colour.b *= t;
    }
    spark.steps -= 1;
}

void step_lava(LavaView& lava, const Stage& stage) {
    for (int i = 0; i < lava.scroll_count; ++i) {
        step_scroll(lava.scrolls[i]);
    }
    for (int i = 0; i < lava.fall_count; ++i) {
        LavaFall& fall = lava.falls[i];
        step_scroll(fall.scroll);
        for (int j = 0; j < fall.bone_count; ++j) {
            LavaFallBone& bone = fall.bones[j];
            bone.sway = (bone.sway + bone.sway_speed) & 0xFFFF;
            bone.wave = (bone.wave + bone.wave_speed) & 0xFFFF;
        }
    }
    for (int i = 0; i < lava.fire_count; ++i) {
        LavaFire& fire = lava.fires[i];
        const std::vector<BackgroundObject>& list = fire.foreground ? stage.foreground : stage.background;
        for (int n = step_lava_fire(fire, lava.seed); n > 0; --n) {
            throw_lava_spark(lava.sparks, lava.seed, list[fire.object], 4);
        }
    }
    step_lava_sparks(lava.sparks, lava.seed);
}

void step_lava_sparks(std::array<LavaSpark, lava_sparks>& sparks, std::uint32_t& seed) {
    for (LavaSpark& spark : sparks) {
        if (spark.steps > 0) {
            step_spark(spark, seed);
        }
    }
}

// the bend over a surface's picture, part of a step on. decomp2: lava_envmap_scroll
static int add_bends(const LavaView& lava, const LavaScroll& scroll, float part, Scene& scene) {
    if (lava.bend_picture < 0 || static_cast<int>(scene.surfaces.size()) >= max_surfaces) {
        return -1;
    }
    const float bend = scroll.bend + scroll.bend_speed * part;
    Surface& surface = scene.surfaces.emplace_back();
    surface.kind = SurfaceKind::two_bends;
    surface.pictures[0] = lava.bend_picture;
    surface.place = {};
    surface.place.m[0][1] = 0.6f;
    surface.place.m[1][2] = 0.6f;
    surface.place.m[1][3] = remainder(bend);
    surface.bend_place = {};
    surface.bend_place.m[0][1] = 0.1f;
    surface.bend_place.m[1][2] = 0.7f;
    surface.bend_place.m[0][3] = remainder(0.2f * bend);
    surface.bend_place.m[1][3] = remainder(1.2f * bend);
    return static_cast<int>(scene.surfaces.size()) - 1;
}

static void slide_lava(const LavaView& lava, const LavaScroll& scroll, float part, ModelDraw& draw,
                       Scene& scene) {
    draw.uv_scroll[0] = 0;
    draw.uv_scroll[1] = remainder(scroll.picture + scroll.picture_speed * part);
    draw.sort = Sort::none;
    draw.surface = add_bends(lava, scroll, part, scene);
}

// each bone swells and turns on two waves. decomp2: lava_draw_falls
static void pose_fall(const LavaFall& fall, float part, ModelDraw& draw, Scene& scene) {
    draw.first_bone = static_cast<int>(scene.bones.size());
    for (int i = 0; i < fall.bone_count; ++i) {
        const LavaFallBone& bone = fall.bones[i];
        const float a = sine(bone.sway + static_cast<int>(static_cast<float>(bone.sway_speed) * part));
        const float b = sine(bone.wave + static_cast<int>(static_cast<float>(bone.wave_speed) * part));
        Mtx pose = bone.rest;
        const float swell = 1.15f + 0.15f * (a + b);
        scale(pose, {swell, swell, swell});
        rotate_y(pose, static_cast<int>(768 * (a - b)));
        rotate_x(pose, static_cast<int>(1280 * (a + b)));
        scene.bones.push_back(multiply(pose, fall.rest_inverse[i]));
    }
}

bool draw_lava_object(const LavaView& lava, bool foreground, std::size_t object, float part,
                      ModelDraw& draw, Scene& scene) {
    for (int i = 0; i < lava.fire_count; ++i) {
        if (lava.fires[i].foreground == foreground && lava.fires[i].object == object) {
            return false; // its flames are drawn in its place
        }
    }
    // the original's loop has only its first fall drawn so; any other is drawn as it is
    if (lava.fall_count > 0 && lava.falls[0].scroll.foreground == foreground &&
        lava.falls[0].scroll.object == object) {
        slide_lava(lava, lava.falls[0].scroll, part, draw, scene);
        pose_fall(lava.falls[0], part, draw, scene);
        return true;
    }
    const ModelDraw* first = nullptr;
    ModelDraw as_drawn;
    for (int i = 0; i < lava.scroll_count; ++i) {
        const LavaScroll& scroll = lava.scrolls[i];
        if (scroll.foreground != foreground || scroll.object != object) {
            continue;
        }
        if (first == nullptr) {
            slide_lava(lava, scroll, part, draw, scene);
            as_drawn = draw;
            first = &as_drawn;
        } else { // once more, with its own drift
            ModelDraw again = as_drawn;
            slide_lava(lava, scroll, part, again, scene);
            scene.models.push_back(again);
        }
    }
    return true;
}

// the fire's place in the world, as drawn
static Mtx fire_place(const BackgroundObject& object, bool foreground, const Mtx& untilt) {
    Mtx place = multiply(foreground ? identity() : untilt, placed(object.pos, object.rot));
    scale(place, object.scale);
    return place;
}

static ModelDraw& add_glowing(Scene& scene, ModelId model, const Mtx& transform) {
    ModelDraw& draw = add_model(scene, model, transform, Sort::all);
    draw.sort_whole = true;
    draw.depth_write = false;
    return draw;
}

void draw_lava_flames(ModelId flame_model, const LavaFire& fire, const Mtx& place, float part, Scene& scene) {
    for (const LavaFlame& flame : fire.flames) {
        const bool wrapped = flame.t < flame.last_t;
        const float t = wrapped ? flame.t : flame.last_t + (flame.t - flame.last_t) * part;
        const float width = wrapped ? flame.width : flame.last_width + (flame.width - flame.last_width) * part;
        if (t <= 0 || flame_model < 0) {
            continue;
        }
        Mtx m = place;
        rotate_z(m, flame.turn_z);
        rotate_y(m, flame.turn_y);
        scale(m, {width * (1 - t), flame.height * t, 1});
        add_glowing(scene, flame_model, m).colour.a = t > 0.5f ? 1 - 2 * (t - 0.5f) : 1;
    }
}

// four flames growing and fading in turn, and a glow facing the camera. decomp2: lava_fire_deferred_draw
static void draw_fire(const LavaView& lava, const LavaFire& fire, const Mtx& place, const Mtx& eye,
                      float part, Scene& scene) {
    draw_lava_flames(lava.flame_model, fire, place, part, scene);
    if (lava.fire_glow.id < 0) {
        return;
    }
    // square to the camera; pulled toward it by its size where it would be cut
    const float glow = fire.last_glow + (fire.glow - fire.last_glow) * part;
    Vec3 pos = transform_point(scene.camera, transform_point(place, {0, 0, 0}));
    float size = glow;
    const float radius = lava.fire_glow.radius;
    if (pos.z > -(0.1f + radius)) {
        const float f = (pos.z + radius) / pos.z;
        pos.x *= f;
        pos.y *= f;
        pos.z += radius;
        size *= f;
    }
    Mtx m = multiply(eye, translation(pos));
    scale(m, {size, size, size});
    add_glowing(scene, lava.fire_glow.id, m);
}

// decomp2: effect_bgbtmfire_ptcl_draw
static void draw_spark(ModelId model, const LavaSpark& spark, const Mtx& untilt, const Mtx& eye,
                       float part, Scene& scene) {
    const Vec3 pos = transform_point(untilt, spark.last + (spark.pos - spark.last) * part);
    const auto turned = static_cast<std::int16_t>(spark.turn - spark.last_turn);
    const float size = (spark.last_size + (spark.size - spark.last_size) * part) * (0.8f + 0.2f * spark.flicker);
    Mtx m = multiply(eye, translation(transform_point(scene.camera, pos)));
    rotate_z(m, spark.last_turn + static_cast<int>(static_cast<float>(turned) * part));
    scale(m, {size, size, size});
    ModelDraw& draw = add_glowing(scene, model, m);
    draw.colour = {spark.colour.r * spark.flicker, spark.colour.g * spark.flicker,
                   spark.colour.b * spark.flicker, 1};
}

void draw_lava_fires(const LavaView& lava, const Stage& stage, const Mtx& untilt, float part,
                     Scene& scene) {
    const Mtx eye = inverse(scene.camera); // the camera's space to the world
    for (int i = 0; i < lava.fire_count; ++i) {
        const LavaFire& fire = lava.fires[i];
        const BackgroundObject& object = (fire.foreground ? stage.foreground : stage.background)[fire.object];
        if (object.flags & 1) {
            draw_fire(lava, fire, fire_place(object, fire.foreground, untilt), eye, part, scene);
        }
    }
    draw_lava_sparks(lava.sparks, lava.spark_model, untilt, part, scene);
}

void draw_lava_sparks(const std::array<LavaSpark, lava_sparks>& sparks, ModelId model, const Mtx& untilt,
                      float part, Scene& scene) {
    if (model < 0) {
        return;
    }
    const Mtx eye = inverse(scene.camera); // the camera's space to the world
    for (const LavaSpark& spark : sparks) {
        if (spark.steps > 0) {
            draw_spark(model, spark, untilt, eye, part, scene);
        }
    }
}
