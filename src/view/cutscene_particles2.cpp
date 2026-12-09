// The scenes' particles beyond the first file's: the bath's steam and sparkles, the beam guns'
// flashes and the rest of scnplay_effect.c's types, stepped with the cutscene and drawn between
// steps. decomp2: scnplay_effect.c
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "render/renderer.hpp"
#include "view/cutscene.hpp"
#include "view/draw.hpp"

#include <algorithm>
#include <cmath>

// decomp2: the ET_TMP numbers
enum : int {
    trail_head = 5,    // ET_TMP005: a point (on an object, or flung) leaving smoke
    trail_smoke = 6,   // ET_TMP006
    fire_glow = 7,     // ET_TMP007: a glow toward the eye, its colour dying away
    fire_shape = 8,    // ET_TMP008: a turned flame model, its colour dying away
    flare = 10,        // ET_TMP010: a flare the same size on screen however far
    bubble = 12,       // ET_TMP012: a bubble rising, wobbling, gone at the water
    steam_puff = 13,   // ET_TMP013: a puff rising toward the eye
    sparkle = 14,      // ET_TMP014: a ring and a star, the clean ape's
    beam_flash = 20,   // ET_TMP020: a flash of a beam gun's model
};

// efcmdl.gma's
static constexpr int smoke_picture_model = 21;
static constexpr int sparkle_ring_model = 9;
static constexpr int sparkle_star_model = 10;

static int to_short(int angle) {
    return static_cast<std::int16_t>(angle);
}

void start_cutscene_particle2(Cutscene& cutscene, CutsceneParticle& particle) {
    switch (particle.type) {
    case trail_head: // decomp2: fn_1_154150
        if (particle.follow >= 0) {
            particle.pos = transform_point(cutscene_joint_place(cutscene, particle.follow, static_cast<float>(cutscene.frame)),
                                           particle.grow);
        }
        particle.rot[2] = (cutscene_random(cutscene) & 0x7FFF) - 0x7FFF;
        particle.countdown = 1;
        break;
    case trail_smoke: // decomp2: fn_1_154528
        if (particle.timer == 0) {
            particle.timer = static_cast<int>(60.0f * (1 + cutscene_random_part(cutscene)));
        }
        particle.strength = 1;
        particle.spin = static_cast<int>(512.0f * (0.5f + cutscene_random_part(cutscene)));
        if (cutscene_random(cutscene) & 1) {
            particle.spin = -particle.spin;
        }
        break;
    case bubble: // decomp2: fn_1_156920
        particle.rot[0] = (cutscene_random(cutscene) & 0x7FFF) - 0x7FFF;
        particle.rot[1] = (cutscene_random(cutscene) & 0x7FFF) - 0x7FFF;
        particle.rot[2] = (cutscene_random(cutscene) & 0x1FFF) - 0x1000;
        particle.spin_x = static_cast<int>(16384.0f * (cutscene_random_part(cutscene) - 0.5f));
        particle.spin_y = static_cast<int>(16384.0f * (cutscene_random_part(cutscene) - 0.5f));
        particle.strength = 1;
        break;
    case fire_glow: // decomp2: fn_1_154E0C
        particle.timer = 60;
        break;
    case steam_puff: // decomp2: fn_1_157064
        particle.rot[2] = (cutscene_random(cutscene) & 0x7FFF) - 0x7FFF;
        particle.spin = to_short(static_cast<int>(1536.0f * (cutscene_random_part(cutscene) - 0.5f)));
        break;
    default:
        start_cutscene_particle3(cutscene, particle);
        break;
    }
}

// decomp2: fn_1_1570F8: it rises by its lift, slows, grows and spins down; fades in to a quarter,
// out over its last 24
static void step_steam(CutsceneParticle& particle) {
    particle.vel.y += 0.0005f * particle.scale.z;
    particle.vel = particle.vel * 0.98f;
    particle.pos = particle.pos + particle.vel;
    particle.scale.y *= 0.995f;
    particle.scale.x += particle.scale.y;
    particle.spin = to_short(particle.spin - (to_short(particle.spin) >> 6));
    particle.rot[2] = to_short(particle.rot[2] + particle.spin);
    if (particle.timer < 24) {
        particle.strength *= 1 - 1.0f / static_cast<float>(particle.timer + 1);
    } else {
        particle.strength += 0.1f * (0.25f - particle.strength);
    }
}

// decomp2: fn_1_157474: grows by its speed till its last 7.5, then shrinks away
static void step_sparkle(CutsceneParticle& particle) {
    particle.vel = particle.vel * 0.98f;
    particle.pos = particle.pos + particle.vel;
    particle.rot[2] = to_short(particle.rot[2] + particle.spin);
    if (static_cast<float>(particle.timer) < 7.5f) {
        particle.scale.x *= 1 - 1.0f / static_cast<float>(particle.timer + 1);
    } else {
        particle.scale.y *= 1 - 1.0f / (1 + (static_cast<float>(particle.timer) - 7.5f));
        particle.scale.x += particle.scale.y;
    }
}

// decomp2: fn_1_159E40: it grows to its size over its life; bright, then out over its last 6
static void step_flash(CutsceneParticle& particle) {
    particle.vel.x *= 0.98f;
    particle.vel.y *= 0.985f;
    particle.vel.z *= 0.98f;
    particle.pos = particle.pos + particle.vel;
    const float left = 1.0f / static_cast<float>(particle.timer + 1);
    particle.scale.x += left * (particle.scale.y - particle.scale.x);
    if (particle.timer < 6) {
        particle.strength *= 1 - left;
    } else {
        particle.strength += 0.2f * (1 - particle.strength);
    }
}

// decomp2: fn_1_1541D8: on its object (or drifting up, slowing), a smoke puff each frame
static void step_trail_head(Cutscene& cutscene, CutsceneParticle& particle, std::vector<CutsceneParticle>& added) {
    const Vec3 last = particle.pos;
    if (particle.follow >= 0) {
        particle.pos = transform_point(cutscene_joint_place(cutscene, particle.follow, static_cast<float>(cutscene.frame)),
                                       particle.grow);
        particle.vel = particle.pos - last;
    } else {
        particle.vel.y += 0.004f;
        particle.vel = particle.vel * 0.98f;
        particle.pos = particle.pos + particle.vel;
    }
    particle.scale.x = particle.scale.y; // decomp2: times its ape's unk3C.x, which a model object has none of
    particle.countdown -= 1;
    if (particle.countdown >= 0 || cutscene.effect_first < 0) {
        return;
    }
    particle.countdown = 0;
    CutsceneParticle smoke;
    smoke.type = trail_smoke;
    smoke.model = cutscene.effect_first + smoke_picture_model;
    smoke.pos = particle.pos;
    const float speed = 0.025f * length(particle.vel);
    smoke.vel.x = 0.5f * particle.vel.x + speed * (cutscene_random_part(cutscene) - 0.5f);
    smoke.vel.y = 0.5f * particle.vel.y + speed * (cutscene_random_part(cutscene) - 0.5f);
    smoke.vel.z = 0.5f * particle.vel.z + speed * (cutscene_random_part(cutscene) - 0.5f);
    smoke.scale.x = particle.scale.x * (0.5f + cutscene_random_part(cutscene));
    smoke.scale.y = 0.04f * smoke.scale.x;
    smoke.tint = particle.tint;
    smoke.rot[2] = (cutscene_random(cutscene) & 0x7FFF) - 0x7FFF;
    added.push_back(smoke);
}

// decomp2: fn_1_154624: it slows, rolls as it moves, grows; its colour goes, then it fades
static void step_trail_smoke(CutsceneParticle& particle) {
    particle.vel = particle.vel * 0.99f;
    particle.pos = particle.pos + particle.vel;
    particle.rot[2] = to_short(particle.rot[2] + to_short(static_cast<int>(static_cast<float>(particle.spin) * length(particle.vel))));
    particle.scale.y *= 0.98f;
    particle.scale.x += particle.scale.y;
    particle.tint = particle.tint - particle.tint * 0.1f;
    if (particle.timer < 15) {
        particle.strength *= 1 - 1.0f / static_cast<float>(particle.timer + 1);
    }
}

// decomp2: fn_1_156A34: it grows to its size and rises by its lift, flat side on slowing least; at
// the water it stops and goes within 30; it tumbles by how it moves, and wobbles (grow, pushed by
// grow_speed) by how its speed changes
static void step_bubble(Cutscene& cutscene, CutsceneParticle& particle) {
    particle.scale.x += 0.2f * (particle.scale.y - particle.scale.x);
    const Vec3 last_vel = particle.vel;
    particle.vel.y += 0.0064f * particle.scale.z;
    Mtx turn = identity();
    rotate_y(turn, particle.rot[1]);
    rotate_x(turn, particle.rot[0]);
    const Vec3 flat = transform_vector(turn, {0, 0, -1});
    const float d = dot(flat, particle.vel);
    particle.vel = (particle.vel - flat * d) * 0.99f + flat * (0.65f * d);
    particle.pos = particle.pos + particle.vel;
    if (particle.pos.y > particle.surface.y) {
        particle.pos.y = particle.surface.y;
        particle.vel.y = 0;
        if (particle.timer > 30) {
            particle.timer = static_cast<int>(30.0f * (0.5f + 0.5f * cutscene_random_part(cutscene)));
        }
    }
    const float spin_x = 12288.0f * (particle.vel.x + particle.vel.y);
    const float spin_y = 12288.0f * (-particle.vel.y + particle.vel.z);
    particle.rot[0] = to_short(particle.rot[0] + to_short(static_cast<int>(0.97f * (static_cast<float>(particle.spin_x) + spin_x))));
    particle.rot[1] = to_short(particle.rot[1] + to_short(static_cast<int>(0.97f * (static_cast<float>(particle.spin_y) + spin_y))));
    const Vec3 change = particle.vel - last_vel;
    particle.grow_speed = (particle.grow_speed + (change - particle.grow) * 0.4f) * 0.98f;
    particle.grow = particle.grow + particle.grow_speed;
    if (static_cast<float>(particle.timer) < 7.5f) {
        particle.strength *= 1 - 1.0f / static_cast<float>(particle.timer + 1);
    }
}

// decomp2: fn_1_154E18 (the glow) and fn_1_155090 (the flame): grows; its colour goes toward
// -0.01, red first, and it is gone once all three are below 0
static bool step_fire(CutsceneParticle& particle) {
    const bool glow = particle.type == fire_glow;
    particle.scale.y *= glow ? 0.995f : 0.999f;
    particle.scale.x += particle.scale.y;
    const float k = glow ? 1 : 2;
    particle.tint.x += 0.05f * k * (-0.01f - particle.tint.x);
    particle.tint.y += 0.06f * k * (-0.01f - particle.tint.y);
    particle.tint.z += 0.08f * k * (-0.01f - particle.tint.z);
    return !(particle.tint.x < 0 && particle.tint.y < 0 && particle.tint.z < 0);
}

bool step_cutscene_particle2(Cutscene& cutscene, CutsceneParticle& particle, std::vector<CutsceneParticle>& added) {
    switch (particle.type) {
    case trail_head:
        step_trail_head(cutscene, particle, added);
        break;
    case trail_smoke:
        step_trail_smoke(particle);
        break;
    case fire_glow:
    case fire_shape:
        return step_fire(particle);
    case bubble:
        step_bubble(cutscene, particle);
        break;
    case flare: // decomp2: fn_1_155E7C
        particle.scale.x += 0.11f * (particle.scale.y - particle.scale.x);
        break;
    case steam_puff:
        step_steam(particle);
        break;
    case sparkle:
        step_sparkle(particle);
        break;
    case beam_flash:
        step_flash(particle);
        break;
    default:
        return step_cutscene_particle3(cutscene, particle, added);
    }
    return true;
}

// the place's middle moved `dist` toward the eye, grown to look the same; or, nearer than that and
// `near_clamp`, held 0.1 in front. decomp2: mtxA_pull_toward_camera
static void pull_toward_eye(Mtx& place, float dist, bool near_clamp) {
    const Vec3 v = {place.m[0][3], place.m[1][3], place.m[2][3]};
    float s = 1;
    if (v.z < -(0.1f + dist)) {
        s = (v.z + dist) / v.z;
        place.m[2][3] = v.z + dist;
    } else if (near_clamp && v.z < 0) {
        s = -0.1f / v.z;
        place.m[2][3] = -0.1f;
    } else {
        return;
    }
    place.m[0][3] = v.x * s;
    place.m[1][3] = v.y * s;
    scale(place, {s, s, s});
}

static float model_radius(const Cutscene& cutscene, int index) {
    return std::max(cutscene.effect_models[static_cast<std::size_t>(index)].radius, 1e-6f);
}

// decomp2: fn_1_157308: its model toward the eye, pulled nearer by its size, at its strength
static void draw_steam(const Cutscene& cutscene, const CutsceneParticle& particle, const CutsceneShown& shown,
                       Scene& scene) {
    const auto found = std::find_if(cutscene.effect_models.begin(), cutscene.effect_models.end(),
                                    [&](const PlaceModel& model) { return model.id == particle.model; });
    if (found == cutscene.effect_models.end()) {
        return;
    }
    const float radius = shown.scale.x;
    Mtx place = translation(transform_point(scene.camera, shown.pos));
    pull_toward_eye(place, radius, false);
    const float size = radius / std::max(found->radius, 1e-6f);
    scale(place, {size, size, size});
    rotate_z(place, shown.rot[2]);
    add_view_model(scene, particle.model, place).colour = {1, 1, 1, shown.strength};
}

// decomp2: fn_1_157680: a ring (model 9) in its colour turning one way, and a star (model 10)
// squashed by grow turning the other, both toward the eye and pulled nearer by scale.z
static void draw_sparkle(const Cutscene& cutscene, const CutsceneParticle& particle, const CutsceneShown& shown,
                         Scene& scene) {
    if (cutscene.effect_models.size() <= sparkle_star_model) {
        return;
    }
    const float radius = shown.scale.x;
    Mtx place = translation(transform_point(scene.camera, shown.pos));
    pull_toward_eye(place, shown.scale.z, false);
    Mtx ring = place;
    const float ring_size = radius / model_radius(cutscene, sparkle_ring_model);
    scale(ring, {ring_size, ring_size, ring_size});
    rotate_z(ring, -shown.rot[2]);
    add_view_model(scene, cutscene.effect_models[sparkle_ring_model].id, ring).colour = {
        particle.tint.x, particle.tint.y, particle.tint.z, 1};
    const float star_size = radius / model_radius(cutscene, sparkle_star_model);
    scale(place, {star_size, star_size, star_size});
    rotate_z(place, particle.star_turn);
    scale(place, particle.grow);
    rotate_z(place, -particle.star_turn);
    rotate_z(place, shown.rot[2]);
    add_view_model(scene, cutscene.effect_models[sparkle_star_model].id, place);
}

// decomp2: fn_1_159F8C: its model turned and sized, moved by grow in that space, pulled nearer by
// scale.z (or held in front), grey by its strength
static void draw_flash(const CutsceneParticle& particle, const CutsceneShown& shown, Scene& scene) {
    Mtx place = translation(transform_point(scene.camera, shown.pos));
    rotate_z(place, shown.rot[2]);
    scale(place, {shown.scale.x, shown.scale.x, shown.scale.x});
    translate(place, particle.grow);
    pull_toward_eye(place, shown.scale.z, true);
    const float bright = std::clamp(shown.strength, 0.0f, 1.0f);
    add_view_model(scene, particle.model, place).colour = {bright, bright, bright, 1};
}

// the tint held to 0-1. decomp2: set_post_mult_color after the clamps
static Colour clamped_tint(Vec3 tint) {
    return {std::clamp(tint.x, 0.0f, 1.0f), std::clamp(tint.y, 0.0f, 1.0f), std::clamp(tint.z, 0.0f, 1.0f), 1};
}

// decomp2: fn_1_154EF8 (toward the eye) and fn_1_155170 (turned as it is): its model sized
static void draw_fire(const CutsceneParticle& particle, const CutsceneShown& shown, Scene& scene) {
    Mtx place = translation(transform_point(scene.camera, shown.pos));
    if (particle.type == fire_shape) {
        place = multiply(scene.camera, translation(shown.pos));
        rotate_y(place, shown.rot[1]);
        rotate_x(place, shown.rot[0]);
        rotate_z(place, shown.rot[2]);
    }
    scale(place, {shown.scale.x, shown.scale.x, shown.scale.x});
    add_view_model(scene, particle.model, place).colour = clamped_tint(particle.tint);
}

// decomp2: fn_1_155F10: as big on the screen wherever it is (by tan of half the view), every
// other frame a little smaller; then again an eighth that size; over everything
static void draw_flare(const Cutscene& cutscene, const CutsceneParticle& particle, const CutsceneShown& shown,
                       Scene& scene) {
    const auto found = std::find_if(cutscene.effect_models.begin(), cutscene.effect_models.end(),
                                    [&](const PlaceModel& model) { return model.id == particle.model; });
    const Vec3 seen = transform_point(scene.camera, shown.pos);
    if (found == cutscene.effect_models.end() || seen.z > -0.1f) {
        return;
    }
    const float tan_half = std::tan(scene.fov_y * 3.14159265f / 360);
    float size = tan_half * (shown.scale.x * -seen.z) / std::max(found->radius, 1e-6f);
    if (cutscene.age & 1) {
        size *= 0.95f;
    }
    for (const float part : {1.0f, 0.125f}) {
        Mtx place = translation(seen);
        scale(place, {size * part, size * part, size * part});
        ModelDraw& draw = add_view_model(scene, particle.model, place);
        draw.colour = {particle.tint.x, particle.tint.y, particle.tint.z, 1};
        draw.depth_test = false;
    }
}

// decomp2: fn_1_156F48: toward the eye, squeezed along the way its wobble goes on the screen
static void draw_bubble(const Cutscene& cutscene, const CutsceneParticle& particle, const CutsceneShown& shown,
                        Scene& scene) {
    const auto found = std::find_if(cutscene.effect_models.begin(), cutscene.effect_models.end(),
                                    [&](const PlaceModel& model) { return model.id == particle.model; });
    if (found == cutscene.effect_models.end()) {
        return;
    }
    const float radius = shown.scale.x;
    const Vec3 wobble = transform_vector(scene.camera, particle.grow);
    const float base = radius / std::max(found->radius, 1e-6f);
    const float squeeze = radius / (radius + 0.75f * std::sqrt(wobble.x * wobble.x + wobble.y * wobble.y));
    const int angle = arc_tangent(wobble.y, wobble.x);
    Mtx place = translation(transform_point(scene.camera, shown.pos));
    rotate_z(place, angle);
    scale(place, {base * squeeze, base, base});
    rotate_z(place, shown.rot[2] - angle);
    add_view_model(scene, particle.model, place).colour = {1, 1, 1, std::clamp(shown.strength, 0.0f, 1.0f)};
}

void draw_cutscene_particle2(const Cutscene& cutscene, const CutsceneParticle& particle, const CutsceneShown& shown,
                             Renderer& renderer, Scene& scene) {
    (void)renderer;
    switch (particle.type) {
    case fire_glow:
    case fire_shape:
        if (particle.model >= 0) {
            draw_fire(particle, shown, scene);
        }
        break;
    case flare:
        draw_flare(cutscene, particle, shown, scene);
        break;
    case bubble:
        draw_bubble(cutscene, particle, shown, scene);
        break;
    case steam_puff:
        draw_steam(cutscene, particle, shown, scene);
        break;
    case sparkle:
        draw_sparkle(cutscene, particle, shown, scene);
        break;
    case beam_flash:
        if (particle.model >= 0) {
            draw_flash(particle, shown, scene);
        }
        break;
    default:
        draw_cutscene_particle3(cutscene, particle, shown, renderer, scene);
        break;
    }
}
