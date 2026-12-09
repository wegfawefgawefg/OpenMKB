// The light gun in an ape's right hand (or a model of its own), and its shots: a glow at the
// barrel's tip and a beam of pieces scrolling out of it. decomp2: scnplay_fx.c fn_1_14ED48 ..
// fn_1_14F4C8
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "view/cutscene.hpp"
#include "view/draw.hpp"

#include <algorithm>
#include <cfloat>

// decomp2: softFxNames
enum : int {
    fx_gun = 23,
    fx_gun_shot = 24,
};

static constexpr float gun_scale = 0.1f;
static constexpr int hand_joint = 12;
static constexpr Vec3 muzzle = {2.0600002f, 0.47f, -0.10999998f};
static constexpr Vec3 ape_tip = {2.2f, 0.83f, 0}; // past the muzzle, in the gun's space

// where the gun is: on an ape, its hand turned and made small; else its object's place. `part`
// of the step for the hand's pose; false with nothing to follow
static bool gun_place(const Cutscene& cutscene, const CutsceneFx& fx, float frame, float part, Mtx& place) {
    if (fx.target < 0) {
        return false;
    }
    const CutsceneObject& owner = cutscene.objects[static_cast<std::size_t>(fx.target)];
    if (owner.ape < 0) {
        place = cutscene_joint_place(cutscene, fx.target, frame);
        return true;
    }
    Mtx ape_at;
    if (!cutscene_ape_place(cutscene, fx.target, frame, ape_at)) {
        return false;
    }
    place = ape_bone_place(cutscene.apes[static_cast<std::size_t>(owner.ape)], ape_at, hand_joint, part);
    // decomp2: sceneId 5 (the motion set) holds it straight, the rest tilted
    const int tilt = cutscene_scene(cutscene).ape_scene == 5 ? 0 : 0x2A00;
    rotate_x(place, tilt);
    scale(place, {gun_scale, gun_scale, gun_scale});
    return true;
}

// decomp2: fn_1_14EFE8: the tip and the barrel's way this step, and the shots' size
static void track_gun(Cutscene& cutscene, CutsceneFx& fx, float frame) {
    Mtx place;
    if (!gun_place(cutscene, fx, frame, 1, place)) {
        return;
    }
    const CutsceneObject& owner = cutscene.objects[static_cast<std::size_t>(fx.target)];
    if (owner.ape >= 0) {
        float size = 1;
        Mtx unused;
        cutscene_ape_place(cutscene, fx.target, frame, unused, &size);
        fx.size = 0.15f * size;
    } else {
        const SceneObject& def = cutscene_scene(cutscene).objects[static_cast<std::size_t>(fx.target)];
        fx.size = pose_scene_joint(cutscene.file, def, 0, frame).size.x;
    }
    translate(place, muzzle);
    fx.last_pos = fx.pos;
    fx.last_aim = fx.aim;
    fx.pos = transform_point(place, owner.ape >= 0 ? ape_tip : Vec3{0, 0, 0});
    fx.aim = transform_vector(place, {1, 0, 0});
    normalize(fx.aim);
}

bool start_cutscene_gun(Cutscene& cutscene, CutsceneFx& fx, float frame) {
    if (fx.kind == fx_gun) { // decomp2: fn_1_14EDB0
        fx.model = find_scene_model(cutscene, "GUN").id;
        track_gun(cutscene, fx, frame);
        fx.last_pos = fx.pos;
        fx.last_aim = fx.aim;
        return true;
    }
    if (fx.kind == fx_gun_shot) { // decomp2: fn_1_14F3A0: the stage's beam and glow, else efcmdl's 2
        const ModelId fallback = cutscene.effect_first >= 0 ? cutscene.effect_first + 2 : -1;
        fx.model = find_scene_model(cutscene, "GUN_BEAM").id;
        if (fx.model < 0) {
            fx.model = find_scene_model(cutscene, "GUN_BIGBEAM").id;
        }
        fx.light = find_scene_model(cutscene, "GUN_LIGHT01").id;
        if (fx.light < 0) {
            fx.light = find_scene_model(cutscene, "GUN_BIGLIGHT01").id;
        }
        fx.model = fx.model < 0 ? fallback : fx.model;
        fx.light = fx.light < 0 ? fallback : fx.light;
        fx.frames = 0;
        fx.ramp = fx.last_ramp = 0;
        return true;
    }
    return false;
}

bool step_cutscene_gun(Cutscene& cutscene, CutsceneFx& fx, float frame) {
    if (fx.kind == fx_gun) {
        track_gun(cutscene, fx, frame);
        return true;
    }
    if (fx.kind == fx_gun_shot) { // decomp2: fn_1_14F488
        fx.last_ramp = fx.ramp;
        fx.ramp += 0.2f * (1 - fx.ramp);
        fx.frames += 1;
        return true;
    }
    return false;
}

// a model's radius among the scene's, 1 if not found
static float radius_of(const Cutscene& cutscene, ModelId model) {
    for (const PlaceModel& place : cutscene.effect_models) {
        if (place.id == model) {
            return std::max(place.radius, 1e-6f);
        }
    }
    for (const char* name : {"GUN_BEAM", "GUN_BIGBEAM", "GUN_LIGHT01", "GUN_BIGLIGHT01"}) {
        const PlaceModel place = find_scene_model(cutscene, name);
        if (place.id == model) {
            return std::max(place.radius, 1e-6f);
        }
    }
    return 1;
}

// decomp2: fn_1_14F4C8: from every gun's tip, a glow pulled toward the eye (smaller every other
// frame) and a beam 48 sizes out along the barrel, its pieces a size apart scrolling out a sixteenth
// of one a frame, each turned an eighth more, tapering over the last 2.5 at the tip
static void draw_shots(const Cutscene& cutscene, const CutsceneFx& shot, float frame, float part, Scene& scene) {
    const float grow = shot.last_ramp + (shot.ramp - shot.last_ramp) * part;
    const float light_radius = radius_of(cutscene, shot.light), beam_radius = radius_of(cutscene, shot.model);
    // a shot on a model goes to it at its size; else straight out of each barrel
    const bool to_model = shot.target >= 0 && cutscene.objects[static_cast<std::size_t>(shot.target)].ape < 0;
    Vec3 target = {0, 0, 0};
    float target_size = 0;
    if (to_model) {
        target = transform_point(cutscene_joint_place(cutscene, shot.target, frame), {0, 0, 0});
        const SceneObject& def = cutscene_scene(cutscene).objects[static_cast<std::size_t>(shot.target)];
        target_size = pose_scene_joint(cutscene.file, def, 0, frame).size.x;
    }
    for (const CutsceneFx& gun : cutscene.effects) {
        if (gun.kind != fx_gun || (!to_model && gun.size <= FLT_EPSILON)) {
            continue;
        }
        const float size = to_model ? target_size : gun.size;
        const Vec3 start = gun.last_pos + (gun.pos - gun.last_pos) * part;
        Vec3 aim = gun.last_aim + (gun.aim - gun.last_aim) * part;
        normalize(aim);
        const Vec3 end = to_model ? target : start + aim * (48 * size);
        if (shot.light >= 0) {
            const float r = grow * size;
            Vec3 seen = transform_point(scene.camera, start);
            float s = r / light_radius;
            if (seen.z < -(0.1f + r)) {
                const float f = (seen.z + r) / seen.z;
                seen = {seen.x * f, seen.y * f, seen.z + r};
                s *= f;
            }
            if (shot.frames & 1) {
                s *= 0.8f;
            }
            Mtx place = translation(seen);
            scale(place, {s, s, s});
            add_view_model(scene, shot.light, place);
        }
        if (shot.model < 0) {
            continue;
        }
        const float total = distance(start, end);
        const float f = 0.0625f * static_cast<float>(shot.frames & 0xF);
        float d = total - size * f;
        int angle = static_cast<int>(16384.0f * f);
        const float taper_from = total - 2.5f * size;
        const float piece = grow * size / beam_radius;
        while (d > size) {
            const float t = d / total, u = 1 - t;
            float s = piece;
            if (d > taper_from) {
                s *= sine(static_cast<std::int16_t>(static_cast<int>(16384.0f * ((d - taper_from) / (total - taper_from))) + 0x4000));
            }
            Mtx place = translation(transform_point(scene.camera, start * t + end * u));
            scale(place, {s, s, s});
            rotate_z(place, angle);
            add_view_model(scene, shot.model, place);
            d -= size;
            angle += 0x2000;
        }
    }
}

void draw_cutscene_guns(const Cutscene& cutscene, float frame, float part, Scene& scene) {
    for (const CutsceneFx& fx : cutscene.effects) {
        if (fx.kind == fx_gun && fx.model >= 0) { // decomp2: fn_1_14F244
            Mtx place;
            if (gun_place(cutscene, fx, frame, part, place)) {
                translate(place, muzzle);
                add_model(scene, fx.model, place, Sort::translucent);
            }
        } else if (fx.kind == fx_gun_shot) {
            draw_shots(cutscene, fx, frame, part, scene);
        }
    }
}
