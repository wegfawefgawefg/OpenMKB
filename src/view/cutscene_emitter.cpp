// The shared emitter of the scenes' soft effects: it follows its object and puts out particles by
// how the object moved. decomp2: scnplay_fx.c fn_1_1461B0 .. fn_1_14BCFC
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "view/cutscene.hpp"

// decomp2: softFxNames
enum : int {
    fx_bombody = 9,
    fx_bigexp = 13,
    fx_planefall = 14,
    fx_bath_steam = 27,
    fx_bath_shine = 28,
    fx_charaexp = 30,
    fx_volcano_smoke = 44,
    fx_big_beam = 45,
    fx_small_beam = 46,
};

// efcmdl.gma's
static constexpr int smoke_model = 24;
static constexpr int steam_model = 26;

// decomp2: lbl_1_data_70344: the joints the bath's steam and sparkles come from, one a frame
static constexpr int bath_joints[15] = {3, 1, 5, 6, 9, 10, 13, 15, 16, 18, 19, 20, 21, 23, 24};

// decomp2: lbl_1_data_70364: the joints sparks burst from
static constexpr int burst_joints[6] = {3, 1, 5, 6, 9, 10};

bool is_emitter_fx(int kind) {
    switch (kind) {
    case 9:
    case 10:
    case 11:
    case 12:
    case 13:
    case 14:
    case 20:
    case 22:
    case 27:
    case 28:
    case 29:
    case 30:
    case 31:
    case 32:
    case 34:
    case 37:
    case 38:
    case 40:
    case 44:
    case 45:
    case 46:
        return true;
    default:
        return false;
    }
}

// where the emitter is: an ape's place, else its object's (or the model's middle). decomp2: fn_1_1463A8
static Vec3 emitter_point(const Cutscene& cutscene, const CutsceneFx& fx, float frame) {
    if (fx.target < 0) {
        return {0, 0, 0};
    }
    const SceneObject& def = cutscene_scene(cutscene).objects[static_cast<std::size_t>(fx.target)];
    if (cutscene.objects[static_cast<std::size_t>(fx.target)].ape >= 0) {
        return pose_scene_joint(cutscene.file, def, 0, frame).pos;
    }
    Vec3 centre = {0, 0, 0};
    if (fx.from_centre) {
        const PlaceModel model = find_scene_model(cutscene, def.name);
        if (model.id >= 0) {
            centre = model.centre;
        }
    }
    return transform_point(cutscene_joint_place(cutscene, fx.target, frame), centre);
}

// decomp2: fn_1_146218
void start_emitter_fx(Cutscene& cutscene, CutsceneFx& fx, float frame) {
    fx.from_centre = fx.kind == fx_bigexp || fx.kind == fx_planefall;
    fx.pos = emitter_point(cutscene, fx, frame);
    fx.started = false;
    fx.state = 0;
    fx.timer = 0;
}

// decomp2: fn_1_146678: one glow on the object, turning (BOMBODY)
static void bomb_glow(Cutscene& cutscene, CutsceneFx& fx) {
    if (fx.state != 0 || fx.target < 0) {
        return;
    }
    fx.state = 1;
    CutsceneParticle glow;
    glow.type = 4;
    glow.follow = fx.target;
    glow.bound_to = fx.owner;
    glow.grow = {0, 5.5f, 0};
    glow.spin_y = 0x444;
    glow.scale.x = 5;
    glow.tint = {1.6f, 0.85f, 0.8f};
    add_cutscene_particle(cutscene, glow);
}

// decomp2: fn_1_149930: now and then a spark stuck to one of six joints of the ape
static void burst_sparks(Cutscene& cutscene, CutsceneFx& fx, float frame) {
    if (fx.target < 0 || cutscene.objects[static_cast<std::size_t>(fx.target)].ape < 0) {
        return;
    }
    Mtx place;
    float size = 1;
    if (!cutscene_ape_place(cutscene, fx.target, frame, place, &size)) {
        return;
    }
    fx.state = 1;
    if ((cutscene_random(cutscene) & 3) != 0) {
        return;
    }
    CutsceneParticle spark;
    spark.type = 16;
    spark.timer = static_cast<int>(60.0f * (0.25f + 0.5f * cutscene_random_part(cutscene)));
    spark.follow = fx.target;
    spark.joint = burst_joints[(cutscene_random(cutscene) & 0x7FFF) % 6];
    Mtx turn = identity();
    rotate_y(turn, (cutscene_random(cutscene) & 0x7FFF) - 0x7FFF);
    rotate_x(turn, (cutscene_random(cutscene) & 0x7FFF) - 0x7FFF);
    spark.grow = transform_vector(turn, {0, 0, 0.2f});
    spark.scale = {0, size * (0.2f + 0.2f * cutscene_random_part(cutscene)), size};
    const float f = cutscene_random_part(cutscene);
    spark.tint = {1, 0.6f + 0.2f * f, 0.2f + 0.2f * f};
    add_cutscene_particle(cutscene, spark);
}

// where this frame's joint of the bath's list is on the ape, and its size. decomp2: globalAnimTimer % 15
static bool bath_joint(const Cutscene& cutscene, const CutsceneFx& fx, float frame, Vec3& at, float& size) {
    Mtx place;
    if (fx.target < 0 || !cutscene_ape_place(cutscene, fx.target, frame, place, &size)) {
        return false;
    }
    const Ape& ape = cutscene.apes[static_cast<std::size_t>(cutscene.objects[static_cast<std::size_t>(fx.target)].ape)];
    at = transform_point(ape_bone_place(ape, place, bath_joints[cutscene.age % 15], 1), {0, 0, 0});
    return true;
}

// decomp2: fn_1_148A24: a puff of steam off one joint a frame (BATHUP_STEAM)
static void bath_steam(Cutscene& cutscene, CutsceneFx& fx, float frame) {
    Vec3 at;
    float size = 1;
    if (cutscene.effect_first < 0 || !bath_joint(cutscene, fx, frame, at, size)) {
        return;
    }
    CutsceneParticle puff;
    puff.type = 13;
    puff.model = cutscene.effect_first + steam_model;
    puff.timer = static_cast<int>(60.0f * (0.5f + 0.5f * cutscene_random_part(cutscene)));
    puff.pos = at;
    puff.vel = fx.vel;
    puff.scale.x = size * (0.25f + 0.5f * cutscene_random_part(cutscene));
    puff.scale.y = puff.scale.x * (0.016666668f * cutscene_random_part(cutscene));
    puff.scale.z = size;
    add_cutscene_particle(cutscene, puff);
}

// decomp2: fn_1_148CA0: a sparkle near one joint a frame, in a pale colour of its own (BATHUP_SHINE)
static void bath_shine(Cutscene& cutscene, CutsceneFx& fx, float frame) {
    Vec3 at;
    float size = 1;
    if (!bath_joint(cutscene, fx, frame, at, size)) {
        return;
    }
    CutsceneParticle shine;
    shine.type = 14;
    shine.timer = static_cast<int>(60.0f * (0.25f + 0.25f * cutscene_random_part(cutscene)));
    const float spread = 0.5f * size;
    shine.pos = at;
    shine.pos.x += spread * (cutscene_random_part(cutscene) - 0.5f);
    shine.pos.y += spread * (cutscene_random_part(cutscene) - 0.5f);
    shine.pos.z += spread * (cutscene_random_part(cutscene) - 0.5f);
    shine.scale = {0, size * (0.005f + 0.025f * cutscene_random_part(cutscene)), 0.5f * size};
    shine.grow = {1, 0.3f + 0.2f * cutscene_random_part(cutscene), 1};
    shine.tint.x = 0.25f + 0.75f * cutscene_random_part(cutscene);
    shine.tint.y = 0.25f + 0.75f * cutscene_random_part(cutscene);
    shine.tint.z = 0.25f + 0.75f * cutscene_random_part(cutscene);
    add_cutscene_particle(cutscene, shine);
}

float cutscene_emitter_size(const Cutscene& cutscene, const CutsceneFx& fx, float frame) {
    if (fx.target < 0) {
        return 1;
    }
    Mtx place;
    float size = 1;
    if (cutscene_ape_place(cutscene, fx.target, frame, place, &size)) {
        return size;
    }
    const SceneObject& def = cutscene_scene(cutscene).objects[static_cast<std::size_t>(fx.target)];
    return pose_scene_joint(cutscene.file, def, 0, frame).size.x;
}

// decomp2: fn_1_14AD18: the beam guns' muzzle (BBEAM_EFC, SBEAM_EFC): every fourth frame a long
// flash of the stage's GUN_(BIG)LIGHT01, and each frame a short one of 02 turned at random
static void beam_muzzle(Cutscene& cutscene, CutsceneFx& fx, float frame) {
    const float size = cutscene_emitter_size(cutscene, fx, frame);
    const bool big = fx.kind == fx_big_beam;
    fx.timer += 1;
    CutsceneParticle flash;
    flash.type = 20;
    flash.pos = fx.pos;
    flash.vel = fx.vel;
    flash.scale.z = 10 * size;
    if ((fx.timer & 3) == 0) {
        flash.timer = static_cast<int>(60.0f * (0.25f + 0.25f * cutscene_random_part(cutscene)));
        flash.model = find_scene_model(cutscene, big ? "GUN_BIGLIGHT01" : "GUN_LIGHT01").id;
        const float f = cutscene_random_part(cutscene);
        flash.scale.x = big ? 0 : size * (0.75f + 1.5f * f);
        flash.scale.y = big ? size * (1.5f + 1.5f * f) : 0;
        if (flash.model >= 0) {
            add_cutscene_particle(cutscene, flash);
        }
    }
    flash.timer = static_cast<int>(60.0f * (0.2f + 0.175f * cutscene_random_part(cutscene)));
    flash.grow = {0, -0.5f, 0};
    flash.model = find_scene_model(cutscene, big ? "GUN_BIGLIGHT02" : "GUN_LIGHT02").id;
    const float f = cutscene_random_part(cutscene);
    flash.scale.x = big ? 0 : size * (0.75f + 1.5f * f);
    flash.scale.y = big ? size * (0.75f + 1.5f * f) : 0;
    flash.rot[2] = static_cast<std::int16_t>(static_cast<int>(65536.0f * (cutscene_random_part(cutscene) - 0.5f)));
    if (flash.model >= 0) {
        add_cutscene_particle(cutscene, flash);
    }
}

// decomp2: fn_1_14BCFC: a column of smoke 300 high made at once (each puff aged as if it had risen
// since the start), then a puff every 56 frames
static void volcano_smoke(Cutscene& cutscene, CutsceneFx& fx, float frame) {
    if (fx.target < 0 || cutscene.effect_first < 0) {
        return;
    }
    const SceneObject& def = cutscene_scene(cutscene).objects[static_cast<std::size_t>(fx.target)];
    const float size = pose_scene_joint(cutscene.file, def, 0, frame).size.x;
    const Vec3 pos = fx.pos, vel = fx.vel;
    CutsceneParticle puff;
    puff.type = 22;
    puff.model = cutscene.effect_first + smoke_model;
    const auto shape = [&](float spin_range) {
        const float f = 0.5f * size;
        puff.vel.x = vel.x + f * (0.1f * (cutscene_random_part(cutscene) - 0.5f));
        puff.vel.y = vel.y + f * (0.8f + 0.4f * cutscene_random_part(cutscene));
        puff.vel.z = vel.z + f * (0.1f * (cutscene_random_part(cutscene) - 0.5f));
        puff.scale.x = size * (30.0f * (0.5f + 0.5f * cutscene_random_part(cutscene)));
        puff.scale.y = (90.0f - puff.scale.x) / 600.0f * (0.5f + 0.5f * cutscene_random_part(cutscene));
        puff.rot[2] = static_cast<std::int16_t>(static_cast<int>(65536.0f * (cutscene_random_part(cutscene) - 0.5f)));
        puff.spin = static_cast<int>(spin_range * (cutscene_random_part(cutscene) - 0.5f));
        puff.grow.x = 0.25f * (0.2f + 0.8f * cutscene_random_part(cutscene));
        puff.grow.y = 0.0f * cutscene_random_part(cutscene);
        puff.grow.z = 0.0f * cutscene_random_part(cutscene);
    };
    if (fx.state == 0) {
        fx.state = 1;
        Vec3 top = pos;
        top.y += 300.0f * size;
        float d = distance(pos, top);
        const float total = d;
        while (d > 0.0f) {
            const float t = d / total, u = 1 - t;
            puff.timer = static_cast<int>(600.0f * t) + 1;
            puff.pos = pos * t + top * u;
            shape(256);
            puff.vel.z = vel.z;
            puff.strength = 1;
            const float age = 600.0f - static_cast<float>(puff.timer);
            puff.scale.x += puff.scale.y * age;
            const float wind = 0.25f * (0.5f * u);
            puff.pos.x += wind * age;
            puff.vel.x += wind;
            add_cutscene_particle(cutscene, puff);
            d -= 56.0f * length(puff.vel);
        }
    }
    fx.ramp += 0.1f * (1 - fx.ramp);
    if (cutscene.age % 56 == 0) {
        puff.timer = 600;
        puff.pos = pos;
        puff.strength = 0;
        shape(512);
        add_cutscene_particle(cutscene, puff);
    }
}

// decomp2: fn_1_1463A8: where it is and how it moved; nothing the first step
void step_emitter_fx(Cutscene& cutscene, CutsceneFx& fx, float frame) {
    const Vec3 last = fx.pos, last_vel = fx.vel;
    fx.pos = emitter_point(cutscene, fx, frame);
    fx.vel = fx.pos - last;
    fx.last_pos = last;
    fx.last_vel = last_vel;
    if (!fx.started) {
        fx.started = true;
        return;
    }
    switch (fx.kind) {
    case fx_bombody:
        bomb_glow(cutscene, fx);
        break;
    case fx_charaexp:
        burst_sparks(cutscene, fx, frame);
        break;
    case fx_volcano_smoke:
        volcano_smoke(cutscene, fx, frame);
        break;
    case fx_bath_steam:
        bath_steam(cutscene, fx, frame);
        break;
    case fx_bath_shine:
        bath_shine(cutscene, fx, frame);
        break;
    case fx_big_beam:
    case fx_small_beam:
        beam_muzzle(cutscene, fx, frame);
        break;
    default:
        step_emitter_fx2(cutscene, fx, frame);
        break;
    }
}
