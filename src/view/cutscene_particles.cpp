// The scenes' particles: scnplay_effect.c's types in effect.c's pool (ET_TMP001-029), stepped with
// the cutscene and drawn between steps, far ones first as the order table has them.
// decomp2: scnplay_effect.c, effect.c ev_effect_main
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "render/renderer.hpp"
#include "view/cutscene.hpp"
#include "view/draw.hpp"

#include <algorithm>
#include <cmath>

// decomp2: the ET_TMP numbers
enum ParticleType : int {
    object_glow = 4,   // ET_TMP004: a turning glow on a scene object
    trail_smoke = 6,   // ET_TMP006: a puff a fuse or flame leaves
    splash_cloud = 11, // ET_TMP011: a dust or splash cloud
    joint_spark = 16,  // ET_TMP016: stuck to an ape's joint, shedding droplets
    droplet = 18,      // ET_TMP018
    smoke_puff = 22,   // ET_TMP022: a drifting puff that grows
    floor_ring = 29,   // ET_TMP029: its flat ring alone
};

// efcmdl.gma's
static constexpr int spark_model = 8;
static constexpr int glare_model = 10;
static constexpr int droplet_model = 21;

static float mix(float a, float b, float part) {
    return a + (b - a) * part;
}

static int mix_angle(int a, int b, float part) {
    return a + static_cast<int>(static_cast<float>(static_cast<std::int16_t>(b - a)) * part);
}

static int to_short(int angle) {
    return static_cast<std::int16_t>(angle);
}

// decomp2: fn_1_156064, fn_1_15F260, fn_1_159030
static void start_particle(Cutscene& cutscene, CutsceneParticle& particle) {
    switch (particle.type) {
    case splash_cloud:
    case floor_ring:
        particle.scale.x = particle.grow.x;
        particle.scale.y = particle.grow.y;
        if (particle.grow_speed.z == 0) {
            particle.grow_speed.z = -0.08f;
        }
        break;
    case droplet: // decomp2: fn_1_159030
        if (particle.timer == 0) {
            particle.timer = static_cast<int>(60.0f * (1.0f + static_cast<float>(cutscene_random(cutscene)) / 32767.0f));
        }
        particle.strength = 1;
        particle.spin = static_cast<int>(384.0f * (0.5f + static_cast<float>(cutscene_random(cutscene)) / 32767.0f));
        if (cutscene_random(cutscene) & 1) {
            particle.spin = -particle.spin;
        }
        break;
    default:
        start_cutscene_particle2(cutscene, particle);
        break;
    }
}

void add_cutscene_particle(Cutscene& cutscene, const CutsceneParticle& particle) {
    if (cutscene.particles.size() >= 512) { // decomp2: MAX_EFFECTS
        return;
    }
    CutsceneParticle& added = cutscene.particles.emplace_back(particle);
    start_particle(cutscene, added);
    if (added.timer == 0) { // decomp2: spawn_effect: none is forever
        added.timer = -1;
    }
    added.last_pos = added.pos;
    added.last_scale = added.scale;
    std::copy(added.rot, added.rot + 3, added.last_rot);
    added.last_strength = added.strength;
}

// decomp2: fn_1_1560A0, fn_1_15F29C: it slows, grows by its speeds; once its height is gone it
// ends within 15, fading over its last 15
static void step_cloud(CutsceneParticle& particle) {
    particle.vel = particle.vel * 0.98f;
    particle.pos = particle.pos + particle.vel;
    particle.grow_speed.y += particle.grow_speed.z;
    particle.grow_speed.x *= 0.98f;
    particle.grow_speed.y *= 0.99f;
    particle.grow.x += particle.grow_speed.x;
    particle.grow.y += particle.grow_speed.y;
    if (particle.grow.y < 0) {
        particle.timer = std::min(particle.timer, 15);
    } else {
        particle.scale.x = particle.grow.x;
        particle.scale.y = particle.grow.y;
    }
    particle.spin = to_short(particle.spin - (to_short(particle.spin) >> 6));
    particle.rot[2] = to_short(particle.rot[2] + particle.spin);
    if (particle.timer < 15) {
        particle.strength *= 1 - 1.0f / static_cast<float>(particle.timer + 1);
    } else {
        particle.strength += 0.2f * (1 - particle.strength);
    }
}

// decomp2: fn_1_15912C: unk94 its push; it rolls as it moves and darkens
static void step_droplet(CutsceneParticle& particle) {
    particle.vel = (particle.vel + particle.grow_speed) * 0.98f;
    particle.pos = particle.pos + particle.vel;
    particle.rot[2] = to_short(particle.rot[2] + to_short(static_cast<int>(static_cast<float>(particle.spin) * length(particle.vel))));
    particle.scale.y *= 0.98f;
    particle.scale.x += particle.scale.y;
    particle.tint = particle.tint - particle.tint * 0.1f;
    if (particle.timer < 15) {
        particle.strength *= 1 - 1.0f / static_cast<float>(particle.timer + 1);
    }
}

// decomp2: fn_1_15ADCC: drifts toward the wind in grow (x, z), grows and spins
static void step_puff(CutsceneParticle& particle) {
    particle.vel.x += 0.01f * (particle.grow.x - particle.vel.x);
    particle.vel.z += 0.01f * (particle.grow.z - particle.vel.z);
    particle.pos = particle.pos + particle.vel;
    particle.scale.x += particle.scale.y;
    particle.rot[2] = to_short(particle.rot[2] + particle.spin);
    if (particle.timer > 30) {
        particle.strength += 0.05f * (1 - particle.strength);
    } else {
        particle.strength *= 1 - 1.0f / static_cast<float>(particle.timer + 1);
    }
}

// decomp2: fn_1_157CE8: on its point of the ape's joint, jittering, grown then shrunk away; while
// it was drawn it sheds droplets along its way. False when its ape is gone.
static bool step_joint_spark(Cutscene& cutscene, CutsceneParticle& particle, std::vector<CutsceneParticle>& added) {
    Mtx place;
    if (particle.follow < 0 || cutscene.objects[static_cast<std::size_t>(particle.follow)].ape < 0 ||
        !(cutscene.objects[static_cast<std::size_t>(particle.follow)].flags & 1) ||
        !cutscene_ape_place(cutscene, particle.follow, static_cast<float>(cutscene.frame), place)) {
        return false;
    }
    const Ape& ape = cutscene.apes[static_cast<std::size_t>(cutscene.objects[static_cast<std::size_t>(particle.follow)].ape)];
    const Mtx joint = ape_bone_place(ape, place, particle.joint, 1);
    const Vec3 point = transform_point(joint, particle.grow);
    Vec3 way = transform_vector(joint, particle.grow);
    normalize(way);
    const Vec3 delta = point - particle.pos;
    particle.pos = point;
    particle.vel = delta;
    const float jitter = 0.125f * particle.scale.x;
    particle.grow_speed.x = jitter * (cutscene_random_part(cutscene) - 0.5f);
    particle.grow_speed.y = jitter * (cutscene_random_part(cutscene) - 0.5f);
    particle.grow_speed.z = jitter * (cutscene_random_part(cutscene) - 0.5f);
    if (particle.timer > 6) {
        particle.scale.x += 0.16f * (particle.scale.y - particle.scale.x);
    } else {
        particle.scale.x *= 1 - 1.0f / static_cast<float>(particle.timer + 1);
    }
    if (!particle.seen || particle.scale.x / particle.scale.y <= 0.25f || cutscene.effect_first < 0) {
        return true;
    }
    const float size = 0.25f * particle.scale.x;
    CutsceneParticle drop;
    drop.type = droplet;
    drop.model = cutscene.effect_first + droplet_model;
    drop.pos = point;
    const float out = 0.25f * size * (1 + cutscene_random_part(cutscene));
    drop.vel = delta * 0.5f + way * out;
    const float spread = 0.25f * length(drop.vel);
    drop.vel.x += spread * (cutscene_random_part(cutscene) - 0.5f);
    drop.vel.y += spread * (cutscene_random_part(cutscene) - 0.5f);
    drop.vel.z += spread * (cutscene_random_part(cutscene) - 0.5f);
    drop.grow_speed = {0, 0.0001f * particle.scale.z, 0};
    drop.scale.x = size * (0.25f + 0.25f * cutscene_random_part(cutscene));
    drop.scale.y = 0.16f * drop.scale.x;
    drop.tint = {1, 1, 1};
    drop.rot[2] = (cutscene_random(cutscene) & 0x7FFF) - 0x7FFF;
    added.push_back(drop);
    return true;
}

// whether a point would be drawn: in front of the step's camera. decomp2: g_is_sphere_visible
static bool in_view(const Cutscene& cutscene, Vec3 pos, float radius) {
    return transform_point(cutscene.step_to, pos).z < radius;
}

// decomp2: ev_effect_main: the timer first (gone at 0), then the type's tick
void step_cutscene_particles(Cutscene& cutscene) {
    std::vector<CutsceneParticle> added;
    std::vector<CutsceneParticle> kept;
    kept.reserve(cutscene.particles.size());
    for (std::size_t i = 0; i < cutscene.particles.size(); ++i) {
        CutsceneParticle particle = cutscene.particles[i];
        particle.last_pos = particle.pos;
        particle.last_scale = particle.scale;
        std::copy(particle.rot, particle.rot + 3, particle.last_rot);
        particle.last_strength = particle.strength;
        if (particle.timer > 0) {
            particle.timer -= 1;
        }
        if (particle.timer == 0) {
            continue;
        }
        switch (particle.type) {
        case splash_cloud:
        case floor_ring:
            step_cloud(particle);
            break;
        case joint_spark:
            if (!step_joint_spark(cutscene, particle, added)) {
                continue;
            }
            particle.seen = in_view(cutscene, particle.pos, particle.scale.x);
            break;
        case droplet:
            step_droplet(particle);
            break;
        case object_glow: // decomp2: fn_1_153D58
            particle.rot[0] = to_short(particle.rot[0] + particle.spin_x);
            particle.rot[1] = to_short(particle.rot[1] + particle.spin_y);
            particle.rot[2] = to_short(particle.rot[2] + particle.spin);
            break;
        case smoke_puff:
            step_puff(particle);
            break;
        default:
            if (!step_cutscene_particle2(cutscene, particle, added)) {
                continue;
            }
            break;
        }
        kept.push_back(particle);
    }
    cutscene.particles = std::move(kept);
    for (const CutsceneParticle& particle : added) {
        add_cutscene_particle(cutscene, particle);
    }
}

static CutsceneShown cutscene_particle_between(const CutsceneParticle& particle, float part) {
    CutsceneShown shown;
    shown.pos = particle.last_pos + (particle.pos - particle.last_pos) * part;
    shown.scale = particle.last_scale + (particle.scale - particle.last_scale) * part;
    for (int i = 0; i < 3; ++i) {
        shown.rot[i] = mix_angle(particle.last_rot[i], particle.rot[i], part);
    }
    shown.strength = mix(particle.last_strength, particle.strength, part);
    return shown;
}

static float byte(float value) {
    return std::floor(std::clamp(value, 0.0f, 255.0f));
}

// decomp2: fn_1_16BEC0: a square of half-size `r` at `place` (camera space), colour per corner (0-255),
// the picture's alpha alone (GX_CC_RASC, alpha RASA x TEXA), blended over
static void add_square(Scene& scene, const Mtx& place, float r, TextureId texture, const float colours[4][4]) {
    Quad& quad = scene.quads.emplace_back();
    quad.texture = no_texture;
    quad.mask = texture;
    quad.mask_red = true; // its alpha by the picture's red: GX_TEV_SWAP1
    quad.blend = SpriteBlend::alpha;
    quad.fog = true;
    const float corners[4][2] = {{-r, -r}, {r, -r}, {r, r}, {-r, r}};
    for (int k = 0; k < 4; ++k) {
        quad.corners[k] = transform_point(place, {corners[k][0], corners[k][1], 0});
        quad.corner_alpha[k] = byte(colours[k][3]) / 255;
        for (int c = 0; c < 3; ++c) {
            quad.corner_rgb[k][c] = byte(colours[k][c]) / 255;
        }
    }
    quad.colour = {1, 1, 1, 1};
}

void add_cutscene_square(Scene& scene, const Mtx& place, float r, TextureId texture, const float colours[4][4],
                         bool adds) {
    add_square(scene, place, r, texture, colours);
    if (adds) {
        // GX_BL_ONE, GX_BL_ONE: the alpha does nothing, so the picture's colour times the corner's
        // (GX_CC_RASC x GX_CC_TEXC) is what is added
        Quad& quad = scene.quads.back();
        quad.blend = SpriteBlend::add;
        quad.texture = texture;
        quad.mask = no_texture;
        quad.mask_red = false;
    }
}

// decomp2: fn_1_1562E0 (a flat ring on the floor, then the cloud standing toward the eye, around y
// only, its corners lit from (1, 0.25, 0) in the view) and fn_1_15F4DC (the ring alone)
static void draw_cloud(const CutsceneParticle& particle, const CutsceneShown& shown, TextureId texture, Scene& scene) {
    const float alpha = std::floor(192.0f * shown.strength);
    {
        Mtx place = multiply(scene.camera, translation(shown.pos));
        rotate_x(place, -0x4000);
        rotate_z(place, shown.rot[2]);
        const float white[4][4] = {{255, 255, 255, alpha}, {255, 255, 255, alpha}, {255, 255, 255, alpha},
                                   {255, 255, 255, alpha}};
        add_square(scene, place, 2 * shown.scale.x, texture, white);
    }
    if (particle.type != splash_cloud) {
        return;
    }
    Mtx place = multiply(scene.camera, translation(shown.pos));
    const Vec3 eye = inverse_point(place, {0, 0, 0});
    rotate_y(place, arc_tangent(eye.x, eye.z));
    scale(place, {shown.scale.x, shown.scale.y, 1});
    translate(place, {0, 0.4f, 0});
    rotate_z(place, shown.rot[2]);
    const Vec3 light_way = {1, 0.25f, 0};
    constexpr float light = 1.25f, shade[3] = {0.6f, 0.8f, 0.9f};
    const float tint[3] = {particle.tint.x, particle.tint.y, particle.tint.z};
    const float full = std::floor(255.0f * shown.strength);
    float colours[4][4];
    // corners 0 and 2 by the lower left's light, 1 and 3 by the lower right's
    for (int side = 0; side < 2; ++side) {
        const Vec3 at = transform_point(place, {side == 0 ? -1.0f : 1.0f, -1, 0});
        const float lit = 0.5f * (1 + dot_normalized(at, light_way)), unlit = 1 - lit;
        const int near = side == 0 ? 0 : 1, far = side == 0 ? 2 : 3;
        for (int c = 0; c < 3; ++c) {
            colours[near][c] = 255.0f * (tint[c] + (light * lit + shade[c] * unlit));
            colours[far][c] = 255.0f * (tint[c] + (light * unlit + shade[c] * lit));
        }
        colours[near][3] = colours[far][3] = full;
    }
    add_square(scene, place, 1, texture, colours);
}

// decomp2: fn_1_16B608: a square toward the eye of half-size `r`, turned `turn` on the screen
static void add_billboard(Scene& scene, Vec3 pos, float r, int turn, TextureId texture, bool fog,
                          const float colours[4][4]) {
    Mtx place = translation(transform_point(scene.camera, pos));
    rotate_z(place, turn);
    const std::size_t at = scene.quads.size();
    add_square(scene, place, r, texture, colours);
    scene.quads[at].fog = fog;
}

// the corners lit as the puffs have it: 0 and 2 by `low_left` (in the view), 1 and 3 by
// `low_right`, from `way`, 0-255. decomp2: fn_1_1548BC's corner light
static void lit_corners(Vec3 low_left, Vec3 low_right, Vec3 way, float light, const float shade[3], Vec3 tint,
                        float alpha, float colours[4][4]) {
    const float add[3] = {tint.x, tint.y, tint.z};
    for (int side = 0; side < 2; ++side) {
        const float lit = 0.5f * (1 + dot_normalized(side == 0 ? low_left : low_right, way)), unlit = 1 - lit;
        const int near = side == 0 ? 0 : 1, far = side == 0 ? 2 : 3;
        for (int c = 0; c < 3; ++c) {
            colours[near][c] = 255.0f * (add[c] + (light * lit + shade[c] * unlit));
            colours[far][c] = 255.0f * (add[c] + (light * unlit + shade[c] * lit));
        }
        colours[near][3] = colours[far][3] = alpha;
    }
}

// decomp2: fn_1_1593F4 (its corners turned by the camera too, as the original's) and fn_1_15AF80
static void draw_lit_billboard(const CutsceneParticle& particle, const CutsceneShown& shown, TextureId texture, Scene& scene) {
    // decomp2: fn_1_1548BC's trail smoke as the droplet, unfogged, with its own shade
    const bool drop = particle.type == droplet, trail = particle.type == trail_smoke;
    const Vec3 way = {0.5f, 1, 0};
    static constexpr float drop_shade[3] = {0.15f, 0.15f, 0.3f}, puff_shade[3] = {0.25f, 0.25f, 0.35f},
                           trail_shade[3] = {0.35f, 0.35f, 0.4f};
    Mtx turn = drop || trail ? scene.camera : identity();
    rotate_z(turn, shown.rot[2]);
    const Vec3 low_left = transform_vector(turn, {-1, -1, 0}), low_right = transform_vector(turn, {1, -1, 0});
    float colours[4][4];
    lit_corners(low_left, low_right, way, 1.25f, drop ? drop_shade : trail ? trail_shade : puff_shade, particle.tint,
                std::floor(255.0f * shown.strength), colours);
    add_billboard(scene, shown.pos, shown.scale.x, shown.rot[2], texture, !drop && !trail, colours);
}

ModelDraw& add_view_model(Scene& scene, ModelId model, const Mtx& in_view) {
    // back to the world: the camera's inverse, then this
    Mtx place = identity();
    for (int column = 0; column < 4; ++column) {
        const Vec3 axis = {in_view.m[0][column], in_view.m[1][column], in_view.m[2][column]};
        const Vec3 back = column == 3 ? inverse_point(scene.camera, axis) : inverse_vector(scene.camera, axis);
        place.m[0][column] = back.x;
        place.m[1][column] = back.y;
        place.m[2][column] = back.z;
    }
    ModelDraw& draw = add_model(scene, model, place, Sort::none);
    draw.depth_write = false;
    return draw;
}

// a model square to the eye at `seen` (camera space), `radius` across, pulled `pull` nearer and grown
// to look the same; then squashed to `tall` and turned `turn` on the screen.
// decomp2: mathutil_mtxA_sq_from_identity, mtxA_pull_toward_camera
static void add_facing_model(Scene& scene, const PlaceModel& model, Vec3 seen, float radius, float pull, float tall,
                             int turn, Colour colour) {
    float grow = 1;
    if (seen.z < -(0.1f + pull)) {
        grow = (seen.z + pull) / seen.z;
        seen = {seen.x * grow, seen.y * grow, seen.z + pull};
    }
    const float size = grow * radius / std::max(model.radius, 1e-6f);
    Mtx in_view = translation(seen);
    scale(in_view, {size, size * tall, size});
    rotate_z(in_view, turn);
    add_view_model(scene, model.id, in_view).colour = colour;
}

// decomp2: fn_1_158338: efcmdl model 8 toward the eye, pulled half its size nearer, in its colour
static void draw_joint_spark(const Cutscene& cutscene, const CutsceneParticle& particle, const CutsceneShown& shown,
                             Scene& scene) {
    if (cutscene.effect_models.size() <= spark_model) {
        return;
    }
    const float radius = shown.scale.x;
    add_facing_model(scene, cutscene.effect_models[spark_model],
                     transform_point(scene.camera, shown.pos + particle.grow_speed), radius, 0.5f * radius, 1, 0,
                     {particle.tint.x, particle.tint.y, particle.tint.z, 1});
}

// decomp2: fn_1_153D8C: on its object, a glow (model 8) as bright as it faces the eye, and a glare
// (model 10, flattened, turned by where it is on the screen) brighter still when it does
static void draw_object_glow(const Cutscene& cutscene, const CutsceneParticle& particle, const CutsceneShown& shown,
                             Scene& scene) {
    if (cutscene.effect_models.size() <= glare_model || particle.follow < 0) {
        return;
    }
    Mtx place = multiply(scene.camera, cutscene_joint_place(cutscene, particle.follow, cutscene.shown_at));
    translate(place, particle.grow);
    rotate_y(place, shown.rot[1]);
    rotate_x(place, shown.rot[0]);
    rotate_z(place, shown.rot[2]);
    float bright = std::fabs(transform_vector(place, {0, 0, -1}).z);
    const Vec3 seen = transform_point(place, {0, 0, 0});
    const auto tinted = [&](float by) {
        return Colour{std::min(particle.tint.x * by, 1.0f), std::min(particle.tint.y * by, 1.0f),
                      std::min(particle.tint.z * by, 1.0f), 1};
    };
    const float r = shown.scale.x;
    add_facing_model(scene, cutscene.effect_models[spark_model], seen, 0.5f * (1 + bright) * r, r, 1, 0, tinted(bright));
    bright = bright * bright * bright;
    Vec3 pulled = seen;
    if (pulled.z < -(0.1f + r)) {
        const float s = (pulled.z + r) / pulled.z;
        pulled = {pulled.x * s, pulled.y * s, pulled.z + r};
    }
    const int turn = pulled.z < 0 ? static_cast<std::int16_t>(static_cast<int>(16384.0f * (1.2f * pulled.x + pulled.y) / pulled.z)) : 0;
    add_facing_model(scene, cutscene.effect_models[glare_model], seen, bright * r, r, 0.75f, turn, tinted(bright));
}

void draw_cutscene_particles(const Cutscene& cutscene, Renderer& renderer, float part, Scene& scene) {
    // decomp2: ord_tbl_get_entry_for_pos: the far ones first
    std::vector<std::pair<float, std::size_t>> order;
    order.reserve(cutscene.particles.size());
    for (std::size_t i = 0; i < cutscene.particles.size(); ++i) {
        const CutsceneParticle& particle = cutscene.particles[i];
        const Vec3 at = particle.last_pos + (particle.pos - particle.last_pos) * part;
        order.emplace_back(transform_point(scene.camera, at).z, i);
    }
    std::sort(order.begin(), order.end());
    for (const auto& [depth, index] : order) {
        const CutsceneParticle& particle = cutscene.particles[index];
        const CutsceneShown shown = cutscene_particle_between(particle, part);
        if (particle.type == joint_spark) {
            draw_joint_spark(cutscene, particle, shown, scene);
            continue;
        }
        if (particle.type == object_glow) {
            draw_object_glow(cutscene, particle, shown, scene);
            continue;
        }
        const bool pictured = particle.type == droplet || particle.type == smoke_puff || particle.type == splash_cloud ||
                              particle.type == floor_ring || particle.type == trail_smoke;
        if (pictured && particle.model < 0) {
            continue;
        }
        switch (particle.type) {
        case droplet:
        case smoke_puff:
        case trail_smoke:
            draw_lit_billboard(particle, shown, renderer_model_texture(renderer, particle.model, 0), scene);
            break;
        case splash_cloud:
        case floor_ring:
            draw_cloud(particle, shown, renderer_model_texture(renderer, particle.model, 0), scene);
            break;
        default:
            draw_cutscene_particle2(cutscene, particle, shown, renderer, scene);
            break;
        }
    }
}
