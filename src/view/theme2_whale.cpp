// Inside the whale: the water's swell, the balls it rides, the light through the mouth, the balls'
// blue. decomp2: bg_whale.c
#include "view/theme2_whale.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "render/renderer.hpp"
#include "view/ball.hpp"
#include "view/draw.hpp"
#include "view/stage2_view.hpp"
#include "world/course.hpp"

#include <algorithm>
#include <cmath>

static int any_angle(std::uint32_t& seed) {
    return static_cast<int>(roll(seed) * 32768);
}

static int short_angle(float value) {
    return static_cast<std::int16_t>(static_cast<int>(value));
}

static Mtx object_place(Vec3 pos, Angles rot, Vec3 size) {
    Mtx m = placed(pos, rot);
    scale(m, size);
    return m;
}

static Vec3 lerp(Vec3 a, Vec3 b, float part) {
    return a + (b - a) * part;
}

static Mtx between(const Mtx& from, const Mtx& to, float part) {
    Mtx out;
    for (int row = 0; row < 3; ++row) {
        for (int column = 0; column < 4; ++column) {
            out.m[row][column] = from.m[row][column] + (to.m[row][column] - from.m[row][column]) * part;
        }
    }
    return out;
}

// decomp2: whale_light_init
static void start_light(WhaleView& whale, bool story) {
    whale.open = 0;
    whale.ambient_open = {0.4f, 0.4f, 0.4f};
    whale.ambient_shut = story ? Vec3{0.3f, 0.4f, 0.45f} : Vec3{0.25f, 0.3f, 0.4f};
    whale.ambient = whale.last_ambient = story ? Vec3{0.3f, 0.4f, 0.45f} : Vec3{0.0625f, 0.075f, 0.1f};
    whale.light_open = {1, 1, 1};
    whale.light_shut = whale.light = whale.last_light = {0.55f, 0.7f, 0.8f};
}

// each bone's rest, its child and the sines it bobs on. decomp2: whale_wave_init_bones
static void start_bones(WhaleView& whale, const PlaceModel& model, const std::vector<Mtx>& rest_inverse,
                        const std::vector<int>& parents) {
    std::uint32_t& seed = whale.seed;
    whale.bone_count = std::min(static_cast<int>(rest_inverse.size()), whale_bones);
    const float phase_scale = 32768 * (1 + 2 * roll(seed));
    for (int i = 0; i < whale.bone_count; ++i) {
        WhaleBone& bone = whale.bones[i];
        bone = {};
        whale.rest_inverse[i] = rest_inverse[i];
        Mtx rest = inverse(rest_inverse[i]);
        bone.rest_pos = {rest.m[0][3], rest.m[1][3], rest.m[2][3]};
        rest.m[0][3] = rest.m[1][3] = rest.m[2][3] = 0;
        bone.rest_turn = rest;
        bone.pos = bone.rest_pos;
        const float depth = bone.rest_pos.z / model.radius;
        bone.amp = {20 * (1 + roll(seed)), 20 * (1 + roll(seed)), 20 * (1 + roll(seed))};
        bone.phase[0] = any_angle(seed);
        bone.phase[1] = short_angle(depth * phase_scale);
        bone.phase[2] = any_angle(seed);
        for (int& speed : bone.phase_speed) {
            speed = static_cast<int>(218.45334f * (0.8f + 0.2f * roll(seed)));
        }
        bone.turn_amp = 4096 * (roll(seed) - 0.5f);
        bone.turn_phase = any_angle(seed);
        bone.turn_speed = static_cast<int>(218.45334f * (0.8f + 0.2f * roll(seed)));
        bone.scale_amp = 0.4f * (roll(seed) - 0.5f);
        bone.scale_phase = any_angle(seed);
        bone.scale_speed = static_cast<int>(218.45334f * (0.8f + 0.2f * roll(seed)));
        whale.poses[i] = whale.last_poses[i] = inverse(rest_inverse[i]);
    }
    for (int i = 0; i < whale.bone_count && i < static_cast<int>(parents.size()); ++i) {
        const int up = parents[i];
        if (up < 0 || up >= whale.bone_count) {
            continue;
        }
        WhaleBone& parent = whale.bones[up];
        parent.child = i;
        Vec3 d = whale.bones[i].pos - parent.pos;
        parent.length = normalize(d);
        if (parent.length > 0) {
            parent.rest_dir = d;
            parent.tip = false;
        }
    }
}

void start_whale(WhaleView& whale, const StageView& base, const Stage& stage,
                 const std::map<std::string, std::vector<Mtx>>& skins,
                 const std::map<std::string, std::vector<int>>& bone_parents, const Renderer& renderer) {
    whale = {};
    whale.seed = stage.id * 7919u + 32;
    whale.pattern_picture = renderer_model_texture(renderer, find_model(base, "WHA_WAVE_PAT_C").id);
    whale.shine_picture = renderer_model_texture(renderer, find_model(base, "WHA_WAVE_SPEC_A").id);
    whale.light_picture = renderer_model_texture(renderer, find_model(base, "WHA_LIGHTMAP_A").id);
    whale.light_bend = renderer_model_texture(renderer, find_model(base, "WHA_WAVE_PAT_B").id);
    // decomp2: whale_obj_find_proc's reflObjs, every name of theirs not a light map's
    static constexpr const char* mirrored[] = {"WHA_BODY_",   "WHA_BONE_A", "WHA_HARABONE_A", "WHA_SEBONE_A",
                                               "WHA_SKY_",    "WHA_MOUTH_"};
    for (const bool foreground : {false, true}) {
        const std::vector<BackgroundObject>& list = foreground ? stage.foreground : stage.background;
        for (std::size_t i = 0; i < list.size(); ++i) {
            const std::string& name = list[i].model;
            const auto at = static_cast<std::uint16_t>(i);
            if (name == "WHA_WAVE_A_skin" && skins.contains(name)) {
                whale.has_wave = true;
                whale.wave_foreground = foreground;
                whale.wave = at;
            } else if (name.starts_with("WAVE_BALL_") && whale.ball_count < static_cast<int>(whale.balls.size())) {
                WhaleBall& ball = whale.balls[whale.ball_count++];
                ball = WhaleBall{};
                ball.object = at;
                ball.foreground = foreground;
            } else if (name == "WHA_MOUTH_A") {
                whale.has_mouth = true;
                whale.mouth_foreground = foreground;
                whale.mouth = at;
            }
            bool shown = name == "WHA_CAP_A";
            for (const char* prefix : mirrored) {
                shown = shown || name.starts_with(prefix);
            }
            const ModelId model = find_model(base, name).id;
            if (shown && !name.ends_with("_ltmp") && model >= 0 &&
                whale.mirrored_count < static_cast<int>(whale.mirrored.size())) {
                whale.mirrored[whale.mirrored_count++] = {foreground, at, model};
            }
        }
    }
    start_light(whale, false);
    start_whale_water(whale);
    if (whale.has_wave) {
        const std::string& name = (whale.wave_foreground ? stage.foreground : stage.background)[whale.wave].model;
        const auto parents = bone_parents.find(name);
        whale.wave_model = find_model(base, name);
        start_bones(whale, find_model(base, name), skins.at(name),
                    parents != bone_parents.end() ? parents->second : std::vector<int>{});
    }
}

// lighter as the mouth opens, on slow springs. decomp2: whale_light_tick
static void step_light(WhaleView& whale, const Stage& stage, float seconds) {
    whale.last_ambient = whale.ambient;
    whale.last_light = whale.light;
    if (!whale.has_mouth) {
        return;
    }
    const BackgroundObject& mouth = (whale.mouth_foreground ? stage.foreground : stage.background)[whale.mouth];
    const BackgroundPose2 pose = pose_background2(mouth, seconds);
    if (!(mouth.flags & 1)) {
        return;
    }
    const float high = -50 * pose.size.y, low = -450 * pose.size.y;
    const float t = std::clamp((pose.pos.y - low) / (high - low), 0.0f, 1.0f);
    whale.open = t;
    const Vec3 ambient = whale.ambient_open * t + whale.ambient_shut * (1 - t);
    whale.ambient = whale.ambient + (ambient - whale.ambient) * 0.01f;
    const Vec3 light = whale.light_open * t + whale.light_shut * (1 - t);
    // each channel compares with red
    const bool up = light.x > whale.light.x;
    whale.light.x += (up ? 0.007f : 0.015f) * (light.x - whale.light.x);
    whale.light.y += (light.x > whale.light.y ? 0.007f : 0.015f) * (light.y - whale.light.y);
    whale.light.z += (light.x > whale.light.z ? 0.008f : 0.012f) * (light.z - whale.light.z);
}

// where the balls are in the water's space. decomp2: whale_balls_tick
static void step_balls(WhaleView& whale, const Stage& stage, const BackgroundObject& wave, float seconds) {
    const Mtx to_water = inverse(object_place(wave.pos, wave.rot, wave.scale));
    const float shrink = 1 / std::max(std::max(wave.scale.x, wave.scale.y), wave.scale.z);
    for (int i = 0; i < whale.ball_count; ++i) {
        WhaleBall& ball = whale.balls[i];
        const BackgroundObject& object = (ball.foreground ? stage.foreground : stage.background)[ball.object];
        if (!(object.flags & 1)) {
            continue;
        }
        const BackgroundPose2 pose = pose_background2(object, seconds);
        ball.place = multiply(to_water, object_place(pose.pos, pose.rot, pose.size));
        scale(ball.place, {200, 200, 200});
        ball.inverse = inverse(ball.place);
        ball.pos = pose.pos; // the original's: in the world, though the bones are in the water's space
        ball.radius = shrink * 200 * std::max(std::max(pose.size.x, pose.size.y), pose.size.z);
    }
}

// each bone bobs toward its sines and over the balls; then turned toward its child, about its own up.
// decomp2: whale_wave_bones_tick
static void step_bones(WhaleView& whale, const Stage& stage) {
    for (int i = 0; i < whale.bone_count; ++i) {
        WhaleBone& bone = whale.bones[i];
        if (bone.tip) {
            continue;
        }
        for (int axis = 0; axis < 3; ++axis) {
            bone.phase[axis] = static_cast<std::int16_t>(bone.phase[axis] + bone.phase_speed[axis]);
        }
        bone.turn_phase = static_cast<std::int16_t>(bone.turn_phase + bone.turn_speed);
        bone.scale_phase = static_cast<std::int16_t>(bone.scale_phase + bone.scale_speed);
        Vec3 pos = {bone.rest_pos.x + bone.amp.x * sine(bone.phase[0]),
                    bone.rest_pos.y + bone.amp.y * sine(bone.phase[1]),
                    bone.rest_pos.z + bone.amp.z * sine(bone.phase[2])};
        Vec3 up = {0, 1, 0};
        for (int j = 0; j < whale.ball_count; ++j) {
            const WhaleBall& ball = whale.balls[j];
            const BackgroundObject& object = (ball.foreground ? stage.foreground : stage.background)[ball.object];
            if (!(object.flags & 1) || distance(pos, ball.pos) > ball.radius) {
                continue;
            }
            Vec3 p = transform_point(ball.inverse, pos);
            if (normalize(p) < 1) {
                pos = transform_point(ball.place, p);
                up = transform_vector(ball.place, p);
                normalize(up);
            }
        }
        bone.vel.x += 0.02f * (0.18f * (pos.x - bone.pos.x) - bone.vel.x);
        bone.vel.y += 0.02f * (0.1f * (pos.y - bone.pos.y) - bone.vel.y);
        bone.vel.z += 0.02f * (0.18f * (pos.z - bone.pos.z) - bone.vel.z);
        bone.pos = bone.pos + bone.vel;
        bone.scale = 1 + bone.scale_amp * sine(bone.scale_phase);
        bone.turn_x = short_angle(bone.turn_amp * sine(bone.turn_phase));
        Mtx turn = identity();
        rotate_x(turn, bone.turn_x);
        const Vec3 aim = transform_vector(turn, up);
        bone.up_vel.y += 0.05f * (0.05f * (aim.y - bone.up.y) - bone.up_vel.y);
        bone.up_vel.z += 0.05f * (0.05f * (aim.z - bone.up.z) - bone.up_vel.z);
        bone.up.y += bone.up_vel.y;
        bone.up.z += bone.up_vel.z;
        normalize(bone.up);
    }
    for (int i = 0; i < whale.bone_count; ++i) {
        const WhaleBone& bone = whale.bones[i];
        whale.last_poses[i] = whale.poses[i];
        Mtx pose = bone.rest_turn;
        if (!bone.tip) {
            Vec3 dir = whale.bones[bone.child].pos - bone.pos;
            const float length = normalize(dir);
            Vec3 up = bone.up - dir * dot(dir, bone.up);
            normalize(up);
            pose = multiply(multiply(to_mtx(quat_between({0, 1, 0}, up)), to_mtx(quat_between(bone.rest_dir, dir))),
                            bone.rest_turn);
            scale(pose, {length / bone.length, 1, 1});
            scale(pose, {bone.scale, bone.scale, bone.scale});
        }
        pose.m[0][3] = bone.pos.x;
        pose.m[1][3] = bone.pos.y;
        pose.m[2][3] = bone.pos.z;
        whale.poses[i] = pose;
    }
}

void step_whale(WhaleView& whale, const Stage& stage, const World& world, std::uint32_t clock) {
    whale.still = whale.steps > 0 && clock == whale.tick;
    whale.tick = clock;
    whale.steps += 1;
    if (!whale.begun) {
        whale.begun = true;
        start_light(whale, world.run.course == Course::story);
    }
    if (whale.still) { // decomp2: is_game_paused_and_in_view_stage
        return;
    }
    const float seconds = static_cast<float>(clock) / 60;
    step_light(whale, stage, seconds);
    const BackgroundObject* wave =
        whale.has_wave ? &(whale.wave_foreground ? stage.foreground : stage.background)[whale.wave] : nullptr;
    if (wave && (wave->flags & 1)) {
        step_whale_layers(whale);
        step_balls(whale, stage, *wave, seconds);
        step_bones(whale, stage);
    }
    step_whale_caustics(whale);
}

void light_whale(const WhaleView& whale, float part, Scene& scene) {
    if (!whale.has_mouth) {
        return;
    }
    part = whale.still ? 1 : part;
    const Vec3 ambient = lerp(whale.last_ambient, whale.ambient, part);
    scene.ambient = {ambient.x, ambient.y, ambient.z, 1};
    if (!scene.lights.empty()) {
        const Vec3 light = lerp(whale.last_light, whale.light, part);
        scene.lights[0].colour = {light.x, light.y, light.z, 1};
    }
}

void draw_whale_object(const WhaleView& whale, const BackgroundObject& object, bool foreground,
                       std::size_t index, float part, ModelDraw& draw, Scene& scene) {
    if (object.model.ends_with("_ltmp")) {
        draw_whale_light_map(whale, part, draw, scene);
        return;
    }
    if (!whale.has_wave || whale.wave_foreground != foreground || whale.wave != index) {
        return;
    }
    part = whale.still ? 1 : part;
    draw.sort = Sort::all;
    draw.sort_whole = true;
    draw.first_bone = static_cast<int>(scene.bones.size());
    for (int i = 0; i < whale.bone_count; ++i) {
        scene.bones.push_back(multiply(between(whale.last_poses[i], whale.poses[i], part), whale.rest_inverse[i]));
    }
}

// decomp2: bg_whale_init's ball_set_shell_color
void tint_whale_balls(const Ball2Models& balls, std::size_t from, Scene& scene) {
    for (std::size_t m = from; m < scene.models.size(); ++m) {
        if (is_ball2(balls, scene.models[m].model)) {
            set_ball2_shell(scene, scene.models[m], {0x5B / 255.0f, 0x9C / 255.0f, 0xC1 / 255.0f, 1});
        }
    }
}
