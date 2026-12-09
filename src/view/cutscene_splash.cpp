// The soft effects beyond the shadows and trails: where they start and how they step.
// decomp2: scnplay_fx.c (SPLASH, SPLASH_MILD: fn_1_14F9B8 ..)
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "view/cutscene.hpp"

#include <cmath>

// decomp2: softFxNames
enum : int {
    fx_splash = 15,
    fx_splash_mild = 50,
};

// efcmdl.gma's
static constexpr int splash_model = 21;

// decomp2: lbl_1_data_70494 (most apes), lbl_1_data_70534 (character 14's)
struct SplashJoint {
    int joint;
    Vec3 offset;
    float size;
};
static constexpr SplashJoint ape_splashes[] = {
    {12, {0, 0.2f, 0}, 0.3f}, {8, {0, 0.2f, 0}, 0.3f}, {19, {0, 0.2f, 0}, 0.3f}, {24, {0, 0.2f, 0}, 0.3f},
    {3, {0, 0, 0}, 0.4f},     {1, {0, 0, 0}, 0.2f},    {5, {0, 0, 0}, 0.2f},     {9, {0, 0, 0}, 0.2f},
};
static constexpr SplashJoint big_splashes[] = {
    {5, {0, 0, 0}, 0.5f}, {7, {-1, 0, 0}, 0.5f}, {9, {0, 0, 0}, 0.5f}, {11, {0, 0, 0}, 2.0f},
};

// decomp2: fn_1_14FA20: the water by the background (and two stages'), the points by what it follows
static bool start_splash(Cutscene& cutscene, CutsceneFx& fx) {
    if (fx.target < 0) {
        return false;
    }
    fx.frames = 0;
    fx.surface = {0, 20000, 0};
    fx.normal = {0, 1, 0};
    if (cutscene.shown_stage >= 0) {
        const CutsceneStage& stage = cutscene.stages[static_cast<std::size_t>(cutscene.shown_stage)];
        const int theme = stage.view.theme;
        if (theme == 11 || theme == 29 || theme == 40) {
            fx.surface = {0, stage.id == 397 || stage.id == 401 ? -10.0f : 0.0f, 0};
        }
    }
    const CutsceneObject& owner = cutscene.objects[static_cast<std::size_t>(fx.target)];
    fx.sources.clear();
    if (owner.ape >= 0) {
        const bool big = cutscene.characters[static_cast<std::size_t>(owner.character)].chara == 14;
        for (const SplashJoint& joint : big ? std::span<const SplashJoint>(big_splashes)
                                            : std::span<const SplashJoint>(ape_splashes)) {
            SplashSource& source = fx.sources.emplace_back();
            source.joint = joint.joint;
            source.offset = joint.offset;
            source.size = joint.size;
        }
    } else {
        fx.sources.emplace_back();
    }
    return true;
}

// decomp2: fn_1_14FE88: one splash per 1/1.5 of its size moved, spread back along the step's path
// and put on the water; points more than 3 sizes off the water make none
static void make_splashes(Cutscene& cutscene, const CutsceneFx& fx, SplashSource& source, float size_by) {
    const float size = source.size * size_by;
    float n = source.owed + 1.5f / size * length(source.vel);
    if (n > 1.0f && cutscene.effect_first >= 0) {
        CutsceneParticle particle;
        particle.type = fx.kind == fx_splash_mild ? 29 : 11;
        particle.model = cutscene.effect_first + splash_model;
        particle.surface = fx.surface;
        particle.normal = fx.normal;
        const float total = n;
        while (n > 1.0f) {
            const float t = n / total, u = 1 - t;
            particle.timer = static_cast<int>(60.0f * (0.5f + cutscene_random_part(cutscene)));
            particle.strength = 0;
            particle.pos = source.pos * t + source.last_pos * u;
            float d = -dot(particle.pos - fx.surface, fx.normal);
            particle.pos = particle.pos + fx.normal * d;
            const float near = static_cast<float>(1.0 - std::fabs(d) / (3.0f * size));
            if (near < 0) {
                n -= 1.0f;
                continue;
            }
            particle.vel = (source.vel * t + source.last_vel * u) * 0.5f;
            // along the water only; how fast it crossed it makes it taller
            d = -dot(particle.vel, fx.normal);
            particle.vel = particle.vel + fx.normal * d;
            const float along = 0.5f * length(particle.vel);
            d = static_cast<float>(2.0 * std::fabs(d));
            particle.grow.x = size * (0.35f + 0.7f * cutscene_random_part(cutscene));
            d = 0.1f * size + near * (d + along);
            particle.grow.y = d * (0.15f + 0.35f * cutscene_random_part(cutscene));
            particle.grow_speed.x = 0.025f * particle.grow.x;
            particle.grow_speed.y = particle.grow.y * (1.0f + 0.5f * cutscene_random_part(cutscene));
            particle.grow_speed.z = -0.02f;
            d = (1.0f + length(particle.vel)) / size;
            particle.rot[2] = (cutscene_random(cutscene) & 0x7FFF) - 0x7FFF;
            particle.spin = static_cast<std::int16_t>(static_cast<int>(6144.0f * (d * (cutscene_random_part(cutscene) - 0.5f))));
            add_cutscene_particle(cutscene, particle);
            n -= 1.0f;
        }
    }
    source.owed = n;
}

// decomp2: fn_1_14FC28: each point where it is now, how it moved; splashes from the third step on
static void step_splash(Cutscene& cutscene, CutsceneFx& fx, float frame) {
    const CutsceneObject& owner = cutscene.objects[static_cast<std::size_t>(fx.target)];
    const bool ready = fx.frames > 1;
    Mtx place = identity();
    float size_by = 1;
    if (owner.ape >= 0 && !cutscene_ape_place(cutscene, fx.target, frame, place, &size_by)) {
        return;
    }
    const SceneObject& def = cutscene_scene(cutscene).objects[static_cast<std::size_t>(fx.target)];
    for (SplashSource& source : fx.sources) {
        source.last_pos = source.pos;
        source.last_vel = source.vel;
        if (source.joint < 0) {
            source.pos = transform_point(cutscene_joint_place(cutscene, fx.target, frame), source.offset);
            source.size = pose_scene_joint(cutscene.file, def, 0, frame).size.x;
        } else {
            const Ape& ape = cutscene.apes[static_cast<std::size_t>(owner.ape)];
            source.pos = transform_point(ape_bone_place(ape, place, source.joint, 1), source.offset);
        }
        source.vel = source.pos - source.last_pos;
        if (!ready) {
            source.last_pos = source.pos;
            source.last_vel = source.vel;
        }
    }
    if (ready) {
        for (SplashSource& source : fx.sources) {
            make_splashes(cutscene, fx, source, owner.ape >= 0 ? size_by : 1);
        }
    }
    fx.frames = std::min(fx.frames + 1, 0x10000);
}

bool start_cutscene_fx2(Cutscene& cutscene, CutsceneFx& fx, float frame) {
    switch (fx.kind) {
    case fx_splash:
    case fx_splash_mild:
        return start_splash(cutscene, fx);
    default:
        if (start_cutscene_bubbles(cutscene, fx) || start_cutscene_gun(cutscene, fx, frame) ||
            start_cutscene_sweat(cutscene, fx) || start_cutscene_core(cutscene, fx) ||
            start_cutscene_photo(fx) || start_cutscene_lens(cutscene, fx) ||
            start_cutscene_water(cutscene, fx)) {
            return true;
        }
        if (is_emitter_fx(fx.kind)) {
            start_emitter_fx(cutscene, fx, frame);
        }
        return true;
    }
}

void step_cutscene_fx2(Cutscene& cutscene, CutsceneFx& fx, float frame) {
    switch (fx.kind) {
    case fx_splash:
    case fx_splash_mild:
        step_splash(cutscene, fx, frame);
        break;
    default:
        if (step_cutscene_bubbles(cutscene, fx, frame) || step_cutscene_gun(cutscene, fx, frame) ||
            step_cutscene_air(cutscene, fx, frame) || step_cutscene_sweat(cutscene, fx, frame) ||
            step_cutscene_core(cutscene, fx) || step_cutscene_photo(cutscene, fx) ||
            step_cutscene_water(cutscene, fx)) {
            break;
        }
        if (is_emitter_fx(fx.kind)) {
            step_emitter_fx(cutscene, fx, frame);
        }
        break;
    }
}
