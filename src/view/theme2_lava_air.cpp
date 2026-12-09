// What of the volcano follows each viewer's eyes: the heat glow over the view and the embers in the
// air round it. decomp2: bg_lava.c (lava_glows_*, lava_embers_*, lava_draw_glow, lava_draw_embers)
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "view/draw.hpp"
#include "view/effects.hpp"
#include "view/theme2_lava.hpp"
#include "world/collide.hpp"

#include <algorithm>
#include <cmath>

static constexpr float ember_cell = 8;      // the embers fill one, tiled round the camera
static constexpr float ember_reach = 15;    // seen no further
static constexpr float glow_full_height = 24; // the glow is brightest this far over the ground

// brighter the higher over the ground and the more it looks down. decomp2: lava_glows_tick
static void step_glow(LavaEyes& eyes, const World& world, const Stage& stage, Vec3 eye, Vec3 look) {
    eyes.last_bright = eyes.bright;
    eyes.last_bright2 = eyes.bright2;
    eyes.last_u = eyes.u;
    eyes.last_scale = eyes.scale;
    float a = 0.75f, b = -0.025f;
    if (const FloorHit floor = find_floor(world, stage, eye); floor.hit) {
        const float t = (eye.y - floor.pos.y) / glow_full_height;
        if (t < 0) {
            a = 0;
            b = 0.5f;
        } else if (t <= 1) {
            a = 0.75f * t;
            b = 0.5f - 0.525f * t;
        }
    }
    a *= 2 - 1.5f * (0.5f * (1 + look.y));
    b *= 1 - 0.75f * std::abs(look.y);
    eyes.bright_vel += 0.2f * (0.3f * (a - eyes.bright) - eyes.bright_vel);
    eyes.bright_vel *= 0.995f;
    eyes.bright += eyes.bright_vel;
    eyes.bright2_vel += 0.05f * (0.05f * (b - eyes.bright2) - eyes.bright2_vel);
    eyes.bright2_vel *= 0.995f;
    eyes.bright2 += eyes.bright2_vel;
    eyes.u_vel += 0.025f * (0.0016666667f * dot(eyes.axis, look) - eyes.u_vel);
    eyes.u += eyes.u_vel;
    eyes.angle += eyes.angle_speed;
    eyes.scale = 1 + 0.1f * sine(eyes.angle);
}

static float wrapped(float value) {
    return value - ember_cell * std::floor(value / ember_cell);
}

// a wind springs away from the sides where the ground drops, and more embers come out there.
// decomp2: lava_embers_tick
static void step_embers(LavaEyes& eyes, std::uint32_t& seed, const World& world, const Stage& stage,
                        const Mtx& camera) {
    float amount = 0.2f;
    Vec3 push = {0, 0, 0};
    struct Side {
        Vec3 probe, push;
    };
    static constexpr Side sides[4] = {{{8, 0, 0}, {-0.1f, 0.05f, 0}},
                                      {{-8, 0, 0}, {0.1f, 0.05f, 0}},
                                      {{0, 0, 8}, {0, 0.05f, -0.1f}},
                                      {{0, 0, -8}, {0, 0.05f, 0.1f}}};
    for (const Side& side : sides) {
        if (!find_floor(world, stage, inverse_point(camera, side.probe)).hit) {
            amount += 0.25f;
            push = push + side.push;
        }
    }
    const float rise = push.y;
    push.y = 0;
    push = inverse_vector(camera, push);
    push.y += rise;
    eyes.wind_vel.x += 0.1f * (0.25f * (push.x - eyes.wind.x) - eyes.wind_vel.x);
    eyes.wind_vel.y += 0.1f * (0.2f * (push.y - eyes.wind.y) - eyes.wind_vel.y);
    eyes.wind_vel.z += 0.1f * (0.25f * (push.z - eyes.wind.z) - eyes.wind_vel.z);
    eyes.wind_vel = eyes.wind_vel * 0.995f;
    eyes.wind = eyes.wind + eyes.wind_vel;
    // the original adds the wind's z to x, and leaves z still
    const Vec3 middle = {eyes.middle.x + eyes.wind.x + eyes.wind.z, eyes.middle.y + eyes.wind.y, eyes.middle.z};
    eyes.amount += 0.1f * (amount - eyes.amount);
    const int count = static_cast<int>(lava_embers * eyes.amount);
    for (int k = 0; k < lava_embers; ++k) {
        LavaEmber& ember = eyes.embers[k];
        ember.moved = {0, 0, 0};
        if (count > lava_embers - k && ember.life == 0) {
            ember.pos = {8 * roll(seed), 8 * roll(seed), 8 * roll(seed)};
            ember.vel = {0.5f * middle.x + 0.4f * (roll(seed) - 0.5f), 0.5f * middle.y + 0.2f * roll(seed),
                         0.5f * middle.z + 0.4f * (roll(seed) - 0.5f)};
            ember.alpha = 0;
            ember.base_radius = ember.radius = 0.02f * (1 + roll(seed));
            ember.life = static_cast<int>(30 + 180 * roll(seed));
        }
        if (ember.life <= 0) {
            continue;
        }
        const float speed = length(ember.vel);
        ember.radius = ember.base_radius * (1 - (1 / (1 + 2.5f * speed)) * roll(seed));
        ember.vel.x += 0.025f * speed * (roll(seed) - 0.5f);
        ember.vel.y += 0.025f * speed * (roll(seed) - 0.5f);
        ember.vel.z += 0.025f * speed * (roll(seed) - 0.5f);
        ember.vel.y += 0.0005f;
        ember.vel = ember.vel + (middle - ember.vel) * 0.04f;
        ember.moved = {ember.vel.x + 0.05f * (roll(seed) - 0.5f), ember.vel.y + 0.05f * (roll(seed) - 0.5f),
                       ember.vel.z + 0.05f * (roll(seed) - 0.5f)};
        const Vec3 to = ember.pos + ember.moved;
        ember.pos = {wrapped(to.x), wrapped(to.y), wrapped(to.z)};
        ember.life -= 1;
        if (ember.life < 15) {
            ember.alpha *= static_cast<float>(ember.life) / static_cast<float>(ember.life + 1);
        } else {
            ember.alpha += 0.2f * (1 - ember.alpha);
        }
        if (ember.life <= 0) {
            ember.alpha = 0;
            ember.life = 0;
        }
    }
}

void step_lava_eyes(LavaEyes& eyes, std::uint32_t& seed, const World& world, const Stage& stage,
                    const Mtx& camera) {
    const Vec3 eye = inverse_point(camera, {0, 0, 0});
    Vec3 look = inverse_vector(camera, {0, 0, -1});
    normalize(look);
    step_glow(eyes, world, stage, eye, look);
    step_embers(eyes, seed, world, stage, camera);
}

// the heat glow, added over the whole view; and turned upside down near the ground. decomp2: lava_draw_glow
static void draw_glow(const LavaView& lava, const LavaEyes& eyes, float part, Scene& scene) {
    if (lava.glow_picture < 0) {
        return;
    }
    const float u = eyes.last_u + (eyes.u - eyes.last_u) * part;
    const float size = eyes.last_scale + (eyes.scale - eyes.last_scale) * part;
    const float brights[2] = {eyes.last_bright + (eyes.bright - eyes.last_bright) * part,
                              eyes.last_bright2 + (eyes.bright2 - eyes.last_bright2) * part};
    for (int pass = 0; pass < 2; ++pass) {
        const float bright = brights[pass];
        if (bright <= 0) {
            continue;
        }
        Quad& quad = scene.quads.emplace_back();
        quad.texture = lava.glow_picture;
        quad.whole_view = true;
        quad.depth_test = false;
        quad.repeat_u = true;
        quad.colour = {std::min(1.2f * bright, 1.0f), std::min(1.15f * bright, 1.0f), std::min(bright, 1.0f), 1};
        for (int corner = 0; corner < 4; ++corner) {
            // its picture grows about its bottom middle, and drifts as the camera turns
            const float s = corner == 1 || corner == 2 ? 1.0f : 0.0f;
            float t = corner >= 2 ? 1.0f : 0.0f;
            if (pass == 1) {
                t = 1 - t;
            }
            quad.uv[corner][0] = size * (s - 0.5f) + 0.5f + u;
            quad.uv[corner][1] = (t - 1) / size + 1;
        }
    }
}

// a streak from where an ember is to where it was a step ago on the screen, as wide as the ember
static void add_streak(const LavaView& lava, Vec3 head, Vec3 tail, float radius, float alpha, Scene& scene) {
    Quad& quad = scene.quads.emplace_back();
    quad.texture = lava.ember_picture;
    quad.colour = {0.85f * alpha, 0.48f * alpha, 0.3f * alpha, 1};
    const Vec3 square[4] = {{head.x - radius, head.y - radius, head.z},
                            {head.x + radius, head.y - radius, head.z},
                            {head.x + radius, head.y + radius, head.z},
                            {head.x - radius, head.y + radius, head.z}};
    std::copy(std::begin(square), std::end(square), quad.corners);
    tail.x *= head.z / tail.z;
    tail.y *= head.z / tail.z;
    Vec3 way = {tail.x - head.x, tail.y - head.y, 0};
    const float gap = normalize(way);
    if (gap <= 0) {
        return;
    }
    // stretched along the way from its back edge, to the tail's far edge
    const Vec3 back = {head.x - radius * way.x, head.y - radius * way.y, head.z};
    const float stretch = (gap + 2 * radius) / (2 * radius);
    for (Vec3& corner : quad.corners) {
        const float along = dot(corner - back, way);
        corner = corner + way * (along * (stretch - 1));
    }
}

// decomp2: lava_draw_embers
static void draw_embers(const LavaView& lava, const LavaEyes& eyes, const EffectViewer& viewer,
                        const Mtx& untilt, float part, Scene& scene) {
    if (lava.ember_picture < 0) {
        return;
    }
    const Mtx now = multiply(scene.camera, untilt);
    const Mtx to = multiply(viewer.step_to, untilt);
    const Mtx from = viewer.moved ? multiply(viewer.step_from, untilt) : to;
    // fainter as the camera hurries
    const float hurry = distance(inverse_point(to, {0, 0, 0}), inverse_point(from, {0, 0, 0}));
    const float fade = std::clamp(1 - 2 * (hurry - 1), 0.1f, 1.0f);
    // the cell the camera is in, and those round it
    const Vec3 eye = inverse_point(now, {0, 0, 0});
    const Vec3 cell = {ember_cell * std::floor(eye.x / ember_cell), ember_cell * std::floor(eye.y / ember_cell),
                       ember_cell * std::floor(eye.z / ember_cell)};
    const float across = 2.5f * std::tan(scene.fov_y * 3.14159265f / 360); // wide windows too
    for (int z = -1; z <= 1; ++z) {
        for (int y = -1; y <= 1; ++y) {
            for (int x = -1; x <= 1; ++x) {
                const Vec3 corner = cell + Vec3{ember_cell * x, ember_cell * y, ember_cell * z};
                for (const LavaEmber& ember : eyes.embers) {
                    float alpha = ember.alpha * fade;
                    if (alpha <= 0) {
                        continue;
                    }
                    const Vec3 at = corner + ember.pos - ember.moved * (1 - part);
                    const Vec3 head = transform_point(now, at);
                    const float depth = -head.z;
                    if (depth <= 0.1f || std::abs(head.x) > depth * across + ember.radius ||
                        std::abs(head.y) > depth * across + ember.radius) {
                        continue;
                    }
                    const float reach = length(head);
                    if (reach > ember_reach) {
                        continue;
                    }
                    if (reach > ember_reach - 1) {
                        alpha *= ember_reach - reach;
                    } else if (reach < 1) {
                        alpha *= reach;
                    }
                    // where it was a step ago, seen from where the camera was then
                    const Vec3 tail = transform_point(from, at - ember.vel) + head - transform_point(to, at);
                    if (tail.z >= -0.1f) {
                        continue;
                    }
                    add_streak(lava, head, tail, ember.radius, alpha, scene);
                }
            }
        }
    }
}

void draw_lava_air(const LavaView& lava, const EffectViewer& viewer, const Mtx& untilt, float part,
                   Scene& scene) {
    if (viewer.player < 0 || viewer.player >= stage2_viewers) {
        return;
    }
    const LavaEyes& eyes = lava.eyes[viewer.player];
    draw_glow(lava, eyes, part, scene);
    if (!split_view(scene)) { // decomp2: lava_embers_init
        draw_embers(lava, eyes, viewer, untilt, part, scene);
    }
}
