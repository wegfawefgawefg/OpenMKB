// Air bubbles under water from an ape's mouth or feet, or from a model (a screw): they rise to the
// water the background sets and are gone there. decomp2: scnplay_fx.c fn_1_14C578 .. fn_1_14CEDC
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "view/cutscene.hpp"

#include <algorithm>

// decomp2: softFxNames
enum : int {
    fx_face_bubble = 16,
    fx_foot_bubble = 18,
    fx_screw_bubble = 19,
};

// efcmdl.gma's
static constexpr int bubble_model = 33;

// decomp2: lbl_1_data_703A8 (the feet), lbl_1_data_703C8 (the mouth)
struct BubbleJoint {
    int breath, joint;
    Vec3 offset;
};
static constexpr BubbleJoint feet[2] = {{0, 19, {0, 0.2f, 0}}, {0, 24, {0, 0.2f, 0}}};
static constexpr BubbleJoint mouth = {1, 3, {0.22f, 0.07f, 0}};

// decomp2: fn_1_14C5E0: the water by the background (and two stages'), the points by what it follows
bool start_cutscene_bubbles(Cutscene& cutscene, CutsceneFx& fx) {
    if (fx.kind != fx_face_bubble && fx.kind != fx_foot_bubble && fx.kind != fx_screw_bubble) {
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
    fx.sources.clear();
    if (fx.target >= 0 && cutscene.objects[static_cast<std::size_t>(fx.target)].ape >= 0) {
        const auto add = [&](const BubbleJoint& joint) {
            SplashSource& source = fx.sources.emplace_back();
            source.breath = joint.breath;
            source.joint = joint.joint;
            source.offset = joint.offset;
        };
        if (fx.kind == fx_face_bubble) {
            add(mouth);
        } else {
            add(feet[0]);
            add(feet[1]);
        }
    } else {
        fx.sources.emplace_back();
    }
    for (SplashSource& source : fx.sources) {
        source.owed = cutscene_random_part(cutscene);
    }
    return true;
}

// one bubble rising from `pos` at `vel`, sized `size` and lifted by `lift`, for `timer` steps
static void add_bubble(Cutscene& cutscene, const CutsceneFx& fx, int timer, Vec3 pos, Vec3 vel, float size,
                       float lift) {
    CutsceneParticle bubble;
    bubble.type = 12;
    bubble.timer = timer;
    bubble.model = cutscene.effect_first + bubble_model;
    bubble.surface = fx.surface;
    bubble.normal = fx.normal;
    bubble.pos = pos;
    bubble.vel = vel;
    bubble.scale = {0, size, lift};
    add_cutscene_particle(cutscene, bubble);
}

// decomp2: fn_1_14CA74: one per 1/10 moved (by its size), spread back along the step's path; they
// keep less of the speed across the turn than along it
static void trail_bubbles(Cutscene& cutscene, const CutsceneFx& fx, SplashSource& source, float size) {
    float n = source.owed + 10.0f / size * length(source.vel);
    if (n > 1.0f) {
        Vec3 turn = source.vel - source.last_vel;
        normalize(turn);
        const float total = n;
        while (n > 1.0f) {
            const float t = n / total, u = 1 - t;
            const int timer = static_cast<int>(60.0f * (2 + 2 * cutscene_random_part(cutscene)));
            const Vec3 pos = source.pos * t + source.last_pos * u;
            Vec3 vel = source.vel * t + source.last_vel * u;
            float d = dot(vel, turn);
            vel = (vel - turn * d) * 0.8f + turn * (1.1f * d);
            const float a = cutscene_random_part(cutscene), b = cutscene_random_part(cutscene);
            add_bubble(cutscene, fx, timer, pos, vel, size * (0.01f + 0.02f * a) + b * (0.35f * length(vel)), size);
            n -= 1.0f;
        }
    }
    source.owed = n;
}

// decomp2: fn_1_14CEDC: more as the mouth opens (a closed face's turn counted the other way), at
// least one a second
static void breath_bubbles(Cutscene& cutscene, const CutsceneFx& fx, SplashSource& source, const Ape& ape,
                           float size) {
    float open = std::max(ape.face_shown.t, 0.0f);
    if (open == source.last_open) {
        open = 0;
    } else {
        if (ape.face == 0) {
            open = 1 - open;
        }
        source.last_open = open;
    }
    float n = source.owed + std::max(4.0f * (open - 0.5f), 0.016666668f);
    if (n > 1.0f) {
        const float total = n;
        while (n > 1.0f) {
            const float t = n / total, u = 1 - t;
            const int timer = static_cast<int>(60.0f * (2 + 2 * cutscene_random_part(cutscene)));
            const Vec3 pos = source.pos * t + source.last_pos * u;
            const Vec3 vel = (source.vel * t + source.last_vel * u) * 0.8f;
            add_bubble(cutscene, fx, timer, pos, vel, size * (0.02f + 0.05f * open * cutscene_random_part(cutscene)), size);
            n -= 1.0f;
        }
    }
    source.owed = n;
}

// decomp2: fn_1_14C7F8: each point where it is now, how it moved; bubbles from the third step on
bool step_cutscene_bubbles(Cutscene& cutscene, CutsceneFx& fx, float frame) {
    if (fx.kind != fx_face_bubble && fx.kind != fx_foot_bubble && fx.kind != fx_screw_bubble) {
        return false;
    }
    if (fx.target < 0 || cutscene.effect_first < 0) {
        return true;
    }
    const CutsceneObject& owner = cutscene.objects[static_cast<std::size_t>(fx.target)];
    const SceneObject& def = cutscene_scene(cutscene).objects[static_cast<std::size_t>(fx.target)];
    const bool ready = fx.frames > 1;
    Mtx place = identity();
    float size = 1;
    if (owner.ape >= 0) {
        if (!cutscene_ape_place(cutscene, fx.target, frame, place, &size)) {
            return true;
        }
    } else {
        size = pose_scene_joint(cutscene.file, def, 0, frame).size.x;
    }
    for (SplashSource& source : fx.sources) {
        source.last_pos = source.pos;
        source.last_vel = source.vel;
        if (source.joint < 0) {
            source.pos = transform_point(cutscene_joint_place(cutscene, fx.target, frame), source.offset);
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
            if (source.breath == 0) {
                trail_bubbles(cutscene, fx, source, size);
            } else if (owner.ape >= 0) {
                breath_bubbles(cutscene, fx, source, cutscene.apes[static_cast<std::size_t>(owner.ape)], size);
            }
        }
    }
    fx.frames = std::min(fx.frames + 1, 0x10000);
    return true;
}
