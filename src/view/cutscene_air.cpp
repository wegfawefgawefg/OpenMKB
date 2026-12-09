// The winds round the scene's apes: bananas blown off them and dust kicked up under them, toward a
// point or into the vacuum's mouth. decomp2: scnplay_fx.c fn_1_144914, fn_1_144F94
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "view/cutscene.hpp"

// decomp2: softFxNames
enum : int {
    fx_vacuum_wind = 5,
    fx_wind = 6,
};

// common's banana bunch. decomp2: commonGma->modelEntries[65]
static constexpr int banana_bunch_model = 65;
// common's stand-in when the object's model is nowhere. decomp2: commonGma->modelEntries[90]
static constexpr int stand_in_model = 90;

// where the apes on now are. decomp2: get_ape_by_idx, ape->pos
static std::vector<Vec3> ape_places(const Cutscene& cutscene, float frame) {
    std::vector<Vec3> places;
    const SceneDef& def = cutscene_scene(cutscene);
    for (std::size_t i = 0; i < cutscene.objects.size() && i < def.objects.size(); ++i) {
        if (cutscene.objects[i].ape >= 0 && (cutscene.objects[i].flags & 1) != 0) {
            places.push_back(pose_scene_joint(cutscene.file, def.objects[i], 0, frame).pos);
        }
    }
    return places;
}

// a banana blown off an ape toward `to`. decomp2: ET_TMP001 as the winds make it
static void blow_banana(Cutscene& cutscene, Vec3 ape, Vec3 to) {
    const PlaceModel model = common_model(cutscene, banana_bunch_model);
    if (model.id < 0) {
        return;
    }
    CutsceneParticle banana;
    banana.type = 1;
    banana.model = model.id;
    banana.centre = model.centre;
    banana.radius = model.radius;
    banana.timer = 300;
    banana.countdown = 60;
    Mtx turn = identity();
    rotate_y(turn, cutscene_random(cutscene) & 0x7FFF);
    rotate_x(turn, cutscene_random(cutscene) & 0x7FFF);
    const Vec3 way = transform_vector(turn, {0, 0, -1});
    banana.pos = ape + way * 0.25f;
    banana.vel.x = 0.08f * (way.x * cutscene_random_part(cutscene));
    banana.vel.y = 0.08f * (way.y * cutscene_random_part(cutscene));
    banana.vel.z = 0.08f * (way.z * cutscene_random_part(cutscene));
    banana.rot[0] = cutscene_random(cutscene) & 0x7FFF;
    banana.rot[1] = cutscene_random(cutscene) & 0x7FFF;
    banana.rot[2] = cutscene_random(cutscene) & 0x7FFF;
    banana.spin_x = static_cast<int>(6144.0f * (cutscene_random_part(cutscene) - 0.5f));
    banana.spin_y = static_cast<int>(8192.0f * (cutscene_random_part(cutscene) - 0.5f));
    banana.spin = static_cast<int>(4096.0f * (cutscene_random_part(cutscene) - 0.5f));
    banana.scale.y = 0.25f + 0.75f * cutscene_random_part(cutscene);
    banana.grow = to;
    banana.grow_speed.x = 0.01f + 0.01f * cutscene_random_part(cutscene);
    add_cutscene_particle(cutscene, banana);
}

// dust kicked up under an ape toward `to`, `strength` as much. decomp2: ET_TMP002 as the winds make it
static void kick_dust(Cutscene& cutscene, const PlaceModel& smoke, Vec3 ape, Vec3 to, float strength, float spin,
                      float life, float grow) {
    CutsceneParticle dust;
    dust.type = 2;
    dust.model = smoke.id;
    dust.radius = smoke.radius;
    dust.timer = static_cast<int>(60.0f * (0.3f + life * (strength * cutscene_random_part(cutscene))));
    dust.countdown = 60;
    dust.pos = ape;
    FloorHit hit{};
    if (cutscene_floor_under(cutscene, ape, hit)) {
        dust.pos = hit.pos;
    }
    dust.vel.x = 0.1f * (cutscene_random_part(cutscene) - 0.5f);
    dust.vel.y = 0.01f * cutscene_random_part(cutscene);
    dust.vel.z = 0.1f * (cutscene_random_part(cutscene) - 0.5f);
    dust.rot[2] = cutscene_random(cutscene) & 0x7FFF;
    dust.spin = static_cast<int>(spin * (cutscene_random_part(cutscene) - 0.5f));
    dust.scale.y = strength * (1 + grow * cutscene_random_part(cutscene));
    dust.grow = to;
    dust.grow_speed.x = 0.005f + 0.005f * cutscene_random_part(cutscene);
    add_cutscene_particle(cutscene, dust);
}

// decomp2: fn_1_144964: every step, a banana off each ape and dust under it, toward (5, 25, 5)
static void wind(Cutscene& cutscene, float frame) {
    const std::vector<Vec3> apes = ape_places(cutscene, frame);
    const Vec3 to = {5, 25, 5};
    for (const Vec3 ape : apes) {
        blow_banana(cutscene, ape, to);
    }
    const PlaceModel smoke = find_scene_model(cutscene, "STORM_SMOKE");
    if (smoke.id < 0) {
        return;
    }
    for (const Vec3 ape : apes) {
        kick_dust(cutscene, smoke, ape, to, 1, 6144, 1, 2);
    }
}

// decomp2: fn_1_144FFC: dust into the vacuum's mouth, rising over 75 steps; after 108, the
// bananas too
static void vacuum_wind(Cutscene& cutscene, CutsceneFx& fx, float frame) {
    if (fx.target < 0) {
        return;
    }
    PlaceModel model = find_scene_model(cutscene, cutscene_scene(cutscene).objects[static_cast<std::size_t>(fx.target)].name);
    if (model.id < 0) {
        model = common_model(cutscene, stand_in_model);
    }
    const Vec3 mouth = transform_point(cutscene_joint_place(cutscene, fx.target, frame), model.centre);
    fx.timer += 1;
    const float t = static_cast<float>(fx.timer);
    const float strength = t > 75 ? 1 : 1 - sine(static_cast<int>(16384.0f + 16384.0f * t / 75.0f));
    const std::vector<Vec3> apes = ape_places(cutscene, frame);
    if (t > 108) {
        for (const Vec3 ape : apes) {
            blow_banana(cutscene, ape, mouth);
        }
    }
    const PlaceModel smoke = find_scene_model(cutscene, "STORM_SMOKE");
    if (smoke.id < 0) {
        return;
    }
    for (const Vec3 ape : apes) {
        kick_dust(cutscene, smoke, ape, mouth, strength, 4096, 1.5f, 4);
    }
}

bool step_cutscene_air(Cutscene& cutscene, CutsceneFx& fx, float frame) {
    switch (fx.kind) {
    case fx_wind:
        wind(cutscene, frame);
        return true;
    case fx_vacuum_wind:
        vacuum_wind(cutscene, fx, frame);
        return true;
    default:
        return false;
    }
}
