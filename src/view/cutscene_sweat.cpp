// Sweat flung off an ape's hands while it moves fast in the listed motions, and its drops.
// decomp2: scnplay_fx.c SWEAT (fn_1_14D284 ..), scnplay_effect.c ET_TMP015 (fn_1_157860 ..)
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "view/ape2.hpp"
#include "view/cutscene.hpp"

#include <cmath>
#include <cstring>

// decomp2: softFxNames
enum : int {
    fx_sweat = 25,
};

// decomp2: ET_TMP015
static constexpr int sweat_drop = 15;

// efcmdl.gma's: the drop and its shine
static constexpr int drop_model = 33;
static constexpr int shine_model = 10;

// decomp2: lbl_1_data_703D8: the hands
static constexpr int sweat_joints[2] = {12, 8};

// When a hand sweats: in the ape's motion (scene, state, sub) between two frames. decomp2: lbl_1_data_703F8
struct SweatWindow {
    int joint;
    int scene, state, sub;
    float from, to;
};
static constexpr SweatWindow sweat_windows[] = {
    {12, 33, 100, 3, 54, 70}, {8, 33, 100, 5, 20, 40},  {12, 33, 100, 6, 20, 40},
    {8, 33, 100, 7, 20, 40},  {12, 33, 100, 9, 20, 40}, {8, 33, 100, 10, 20, 40},
};

// decomp2: fn_1_14D314: on an ape only
static bool start_sweat(Cutscene& cutscene, CutsceneFx& fx) {
    fx.frames = 0;
    fx.sources.clear();
    if (fx.target < 0 || cutscene.objects[static_cast<std::size_t>(fx.target)].ape < 0) {
        return true; // it does nothing. decomp2: fx->state = 3
    }
    for (const int joint : sweat_joints) {
        SplashSource& source = fx.sources.emplace_back();
        source.joint = joint;
        source.offset = {0.1f, 0, 0};
    }
    for (SplashSource& source : fx.sources) {
        source.owed = cutscene_random_part(cutscene);
    }
    return true;
}

// decomp2: fn_1_14D644: drops by how fast the hand moves, while its window is open, spread back along
// the step's path
static void make_drops(Cutscene& cutscene, const Ape& ape, SplashSource& source, float size) {
    const float frame = ape_frame(ape);
    float f = 0;
    for (const SweatWindow& window : sweat_windows) {
        if (source.joint == window.joint && ape.ask_scene == window.scene && ape.ask_state == window.state &&
            ape.ask_sub == window.sub && frame >= window.from && frame <= window.to) {
            f = 1;
            break;
        }
    }
    const float speed = length(source.vel) / size;
    float n = source.owed + f * (75.0f * speed);
    if (n > 1.0f) {
        CutsceneParticle drop;
        drop.type = sweat_drop;
        const float total = n;
        while (n > 1.0f) {
            const float t = n / total, u = 1 - t;
            drop.timer = static_cast<int>(60.0f * (0.25f + 10.0f * (speed * cutscene_random_part(cutscene))));
            drop.pos = source.pos * t + source.last_pos * u;
            const float spread = 0.1f * size;
            const float dx = spread * (cutscene_random_part(cutscene) - 0.5f);
            const float dy = spread * (cutscene_random_part(cutscene) - 0.5f);
            const float dz = spread * (cutscene_random_part(cutscene) - 0.5f);
            drop.pos = drop.pos + Vec3{dx, dy, dz};
            drop.vel = Vec3{0.1f * dx, 0.1f * dy, 0.1f * dz} + (source.vel * t + source.last_vel * u);
            drop.scale.y = size * (0.005f + speed * (0.25f * cutscene_random_part(cutscene)));
            drop.scale.x = 0;
            drop.scale.z = size;
            add_cutscene_particle(cutscene, drop);
            n -= 1.0f;
        }
    }
    source.owed = n;
}

// decomp2: fn_1_14D3F8: each hand where it is now, how it moved; drops from the third step on
static void step_sweat(Cutscene& cutscene, CutsceneFx& fx, float frame) {
    Mtx place;
    float size = 1;
    if (fx.sources.empty() || !cutscene_ape_place(cutscene, fx.target, frame, place, &size)) {
        return;
    }
    const Ape& ape = cutscene.apes[static_cast<std::size_t>(cutscene.objects[static_cast<std::size_t>(fx.target)].ape)];
    const bool ready = fx.frames > 1;
    for (SplashSource& source : fx.sources) {
        source.last_pos = source.pos;
        source.last_vel = source.vel;
        source.pos = transform_point(ape_bone_place(ape, place, source.joint, 1), source.offset);
        source.vel = source.pos - source.last_pos;
        if (!ready) {
            source.last_pos = source.pos;
            source.last_vel = source.vel;
        }
    }
    if (ready) {
        for (SplashSource& source : fx.sources) {
            make_drops(cutscene, ape, source, size);
        }
    }
    fx.frames = std::min(fx.frames + 1, 0x10000);
}

bool start_cutscene_sweat(Cutscene& cutscene, CutsceneFx& fx) {
    return fx.kind == fx_sweat && start_sweat(cutscene, fx);
}

bool step_cutscene_sweat(Cutscene& cutscene, CutsceneFx& fx, float frame) {
    if (fx.kind != fx_sweat) {
        return false;
    }
    step_sweat(cutscene, fx, frame);
    return true;
}

// decomp2: fn_1_157860
bool start_sweat_drop(Cutscene& cutscene, CutsceneParticle& particle) {
    if (particle.type != sweat_drop) {
        return false;
    }
    particle.rot[2] = (cutscene_random(cutscene) & 0x1FFF) - 0x1000;
    return true;
}

// decomp2: fn_1_15789C: it falls by its ape's size, slows, grows in then shrinks over its last 8
bool step_sweat_drop(CutsceneParticle& particle) {
    if (particle.type != sweat_drop) {
        return false;
    }
    particle.vel.y += -0.001f * particle.scale.z;
    particle.vel = particle.vel * 0.98f;
    particle.pos = particle.pos + particle.vel;
    particle.rot[2] = static_cast<std::int16_t>(particle.rot[2] + particle.spin);
    if (static_cast<float>(particle.timer) < 7.5f) {
        particle.scale.x *= 1.0f - 1.0f / static_cast<float>(particle.timer + 1);
    } else {
        particle.scale.x += 1.4f * (particle.scale.y - particle.scale.x);
    }
    return true;
}

// decomp2: fn_1_1579C8, fn_1_157A84: the drop stretched along its way on the screen, and a shine up
// and to the right of it that keeps its size on the screen
bool draw_sweat_drop(const Cutscene& cutscene, const CutsceneParticle& particle, const CutsceneShown& shown,
                     Scene& scene) {
    if (particle.type != sweat_drop) {
        return false;
    }
    const float radius = shown.scale.x;
    const std::size_t drop_at = drop_model, shine_at = shine_model;
    if (radius <= 0 || cutscene.effect_models.size() <= std::max(drop_at, shine_at)) {
        return true;
    }
    const PlaceModel drop = cutscene.effect_models[drop_at], shine = cutscene.effect_models[shine_at];
    const Vec3 seen = transform_point(scene.camera, shown.pos);
    const Vec3 way = transform_vector(scene.camera, particle.vel);
    const float moved = square_root(way.x * way.x + way.y * way.y);
    const int angle = arc_tangent(way.y, way.x);
    Mtx stretched = translation(seen);
    rotate_z(stretched, angle);
    scale(stretched, {1 + 0.5f * moved / radius, 1, 1});
    rotate_z(stretched, -angle);
    if (drop.id >= 0 && drop.radius > 0) {
        Mtx place = stretched;
        const float size = radius / drop.radius;
        scale(place, {size, size, size});
        rotate_z(place, shown.rot[2]);
        add_view_model(scene, drop.id, place);
    }
    // the shine: the stretch left off
    const Vec3 at = transform_point(stretched, {0.5f * radius, 0.5f * radius, 0});
    if (shine.id < 0 || shine.radius <= 0 || at.z >= 0 || particle.scale.y <= 0) {
        return true;
    }
    const float tan_half = std::tan(scene.fov_y * 3.14159265f / 360);
    const float across = 0.1f * radius / particle.scale.y;
    Mtx place = translation(at);
    const float size = tan_half * (0.5f * at.z * across) / shine.radius;
    scale(place, {size, size, size});
    rotate_z(place, static_cast<int>(65536.0f * (0.5f * at.x + at.y) / (at.z * tan_half)));
    add_view_model(scene, shine.id, place).colour = {0.8f, 0.85f, 0.9f, 1};
    return true;
}
