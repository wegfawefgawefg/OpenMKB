// What of the boiling pot each viewer sees by itself: the vapour over the pots, the steam over its
// view and the sun's flare. decomp2: bg_pot.c (pot_vapour_*, pot_steam_*, pot_flare_*)
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "view/draw.hpp"
#include "view/theme2_pot.hpp"
#include "world/collide.hpp"

#include <algorithm>
#include <cmath>

static constexpr float fov_cotangent = 1.7320508f; // the cameras' 60 degrees
static constexpr float wide = 16.0f / 9; // a cutscene's screen, which asks no depth probes
static constexpr std::uint32_t flare_probes = 0x01000000; // the probes' keys: this, the viewer << 16, the ring

static float lerp(float a, float b, float part) {
    return a + (b - a) * part;
}

// as the original's float to s16
static int turn_of(float value) {
    return static_cast<std::int16_t>(static_cast<int>(value));
}

// near a pot and near the ground, strong; the wind and the camera's turn push it.
// decomp2: pot_steam_tick
static void step_steam(const PotView& pot, PotSteam& steam, const World& world, const Stage& stage,
                       const Mtx& camera) {
    steam.last_pos[0] = steam.pos[0];
    steam.last_pos[1] = steam.pos[1];
    std::copy(std::begin(steam.alpha), std::end(steam.alpha), steam.last_alpha);
    const Vec3 eye = inverse_point(camera, {0, 0, 0});
    const Vec3 wind = transform_vector(camera, pot.wind.now) * 0.0020833334f;
    float near = -1;
    for (int j = 0; j < pot.pod_count; ++j) {
        const Mtx& place = pot.pods[j].at.place;
        const Vec3 middle = transform_point(place, pot.soup.centre);
        const float dx = middle.x - eye.x, dz = middle.z - eye.z;
        const float across = length({place.m[0][0], place.m[1][0], place.m[2][0]}); // its x scale
        const float d = square_root(dx * dx + dz * dz) / (pot.soup.radius * across);
        if (near < 0 || near > d) {
            near = d;
        }
    }
    near = near < 0 ? 0 : near < 1 ? 1 : near < 1.5f ? 1 - 2 * (near - 1) : 0;
    float height = 1;
    if (const FloorHit floor = find_floor(world, stage, eye); !floor.hit) {
        steam.vel_y += 0.08f * (0.025f - steam.vel_y);
    } else {
        height = std::min(0.05f * (eye.y - floor.pos.y), 1.0f);
        const float rise = 0.025f * height + 0.0025000002f * (1 - height);
        steam.vel_y += 0.08f * (rise - steam.vel_y);
    }
    Vec3 v = transform_vector(camera, {0, steam.vel_y, 0});
    const float speed = length(v);
    v.z = 0;
    Vec3 move = {0, speed, 0};
    if (v.x != 0 || v.y != 0) {
        move = with_length(v, speed);
    }
    move.x += wind.x;
    move.y += wind.y;
    if (steam.seen) { // the way the camera looked a step ago, as it looks now
        const Vec3 look = transform_vector(camera, inverse_vector(steam.last_camera, {0, 0, -1}));
        move.x += look.x;
        move.y += look.y;
    }
    steam.pos[0] += move.x;
    steam.pos[1] += move.y;
    steam.seen = true;
    steam.last_camera = camera;
    static constexpr float rates[4] = {0.05f, 0.04f, 0.02f, 0.03f};
    for (int c = 0; c < 4; ++c) {
        float aim = 0;
        if (near > 0) {
            aim = c < 2 ? (160 + 95 * height) * near : 96 * height * near;
        }
        steam.alpha[c] += rates[c] * (aim - steam.alpha[c]);
    }
}

// the rings in sight fade in, the hidden fade out: seen where the depth probe at the ring (draw_flare's,
// a frame late) found nothing nearer than the sun's front. decomp2: pot_flare_deferred_draw
static void step_flare(const PotView& pot, int viewer, PotFlareEyes& flare, const Mtx& camera,
                       const ProbeAnswers* probes) {
    flare.last_alpha = flare.alpha;
    if (!pot.has_sun) {
        return;
    }
    const Vec3 at = transform_point(camera, transform_point(pot.sun.place, pot.sun_centre));
    if (at.z >= -0.1f) {
        return;
    }
    for (int k = 0; k < pot_rings; ++k) {
        const Vec3 ring = at + pot.rings[k];
        bool seen = std::abs(ring.x) * fov_cotangent / wide <= -ring.z && std::abs(ring.y) * fov_cotangent <= -ring.z;
        if (probes && !probe_answer(*probes, flare_probes | static_cast<std::uint32_t>(viewer << 16 | k), seen)) {
            seen = false;
        }
        float& alpha = flare.alpha[k];
        alpha += seen ? 0.4f * (1 - alpha) : 0.5f * (-0.1f - alpha);
    }
}

void step_pot_eyes(PotView& pot, int viewer, const World& world, const Stage& stage, const Mtx& camera,
                   const ProbeAnswers* probes) {
    if (viewer < 0 || viewer >= stage2_viewers) {
        return;
    }
    step_flare(pot, viewer, pot.flares[viewer], camera, probes);
    if (pot.still) {
        return;
    }
    step_steam(pot, pot.steams[viewer], world, stage, camera);
}

// additive puffs, fading as the camera comes over the pot. decomp2: pot_draw_pods, pot_vapour_deferred_draw
static void draw_vapour(const PotView& pot, const PotPod& pod, const Mtx& now, float part, Scene& scene) {
    Mtx middle = multiply(now, pod.at.place);
    translate(middle, pot.soup.centre);
    // the eye through the pot's own turn and size, as the original's rigid inverse of it
    Vec3 eye = {0, 0, 0};
    for (int axis = 0; axis < 3; ++axis) {
        eye.x -= middle.m[axis][0] * middle.m[axis][3];
        eye.y -= middle.m[axis][1] * middle.m[axis][3];
        eye.z -= middle.m[axis][2] * middle.m[axis][3];
    }
    float d = square_root(eye.x * eye.x + eye.z * eye.z) / pot.soup.radius;
    d = d < 1 ? 0 : d < 1.25f ? 4 * (d - 1) : 1;
    if (d <= 0.003921569f) {
        return;
    }
    static constexpr float square[4][2] = {{-1, 1}, {1, 1}, {1, -1}, {-1, -1}};
    for (const PotPuff& puff : pod.puffs) {
        if (puff.timer == 0) {
            continue;
        }
        const float t = puff.born ? 1 : part;
        const float alpha = lerp(puff.last_alpha, puff.alpha, t);
        if (alpha <= 0) {
            continue;
        }
        const Vec3 at = transform_point(now, puff.last + (puff.pos - puff.last) * t);
        const float size = lerp(puff.last_size, puff.size, t);
        const int turn = puff.last_turn + static_cast<int>(static_cast<float>(static_cast<std::int16_t>(puff.turn - puff.last_turn)) * t);
        const float c = sine(turn + 0x4000), s = sine(turn);
        Quad& quad = scene.quads.emplace_back();
        quad.texture = pot.vapour_picture;
        const float grey = alpha * 0.25f * d;
        quad.colour = {grey, grey, grey, 1};
        for (int k = 0; k < 4; ++k) {
            const float x = size * square[k][0], y = size * square[k][1];
            quad.corners[k] = {at.x + c * x - s * y, at.y + s * x + c * y, at.z};
        }
    }
}

// over the whole view, bent by its own picture, its corners fading on their own.
// decomp2: pot_steam_deferred_draw
static void draw_steam(const PotView& pot, const PotSteam& steam, float part, Scene& scene) {
    float alpha[4];
    bool any = false;
    for (int c = 0; c < 4; ++c) {
        alpha[c] = lerp(steam.last_alpha[c], steam.alpha[c], part);
        any = any || alpha[c] > 1;
    }
    if (!any || pot.steam_picture < 0) {
        return;
    }
    const float x = lerp(steam.last_pos[0], steam.pos[0], part);
    const float y = lerp(steam.last_pos[1], steam.pos[1], part);
    Quad& quad = scene.quads.emplace_back();
    quad.texture = quad.bend = pot.steam_picture;
    quad.whole_view = true;
    quad.depth_test = false;
    quad.repeat_u = quad.repeat_v = true;
    // the original's corners from the top right, its picture turned over left to right; ours from
    // the top left
    static constexpr float uv[4][2] = {{1, 0}, {0, 0}, {0, 1}, {1, 1}};
    static constexpr int corner_of[4] = {1, 0, 2, 3};
    const float bend_x = steam.bend_speed[0] * (x + 0.2f * y), bend_y = steam.bend_speed[1] * (y + 0.2f * x);
    for (int k = 0; k < 4; ++k) {
        quad.uv[k][0] = uv[k][0] + x;
        quad.uv[k][1] = uv[k][1] + y;
        quad.bend_uv[k][0] = uv[k][0] * steam.size[0] + bend_x;
        quad.bend_uv[k][1] = uv[k][1] * steam.size[1] + bend_y;
        quad.corner_alpha[k] = std::clamp(alpha[corner_of[k]], 0.0f, 255.0f) / 255;
    }
    quad.bend_rows[0][1] = steam.bend_scale[0];
    quad.bend_rows[1][2] = steam.bend_scale[1];
}

// rings round the sun just in front of the camera, and a glow over it as more are seen.
// decomp2: pot_flare_deferred_draw
static void draw_flare(const PotView& pot, int viewer, float aspect, const PotFlareEyes& flare, const Mtx& now,
                       float part, Scene& scene) {
    if (pot.ring_model < 0 || pot.ring_radius <= 0 || !(pot.sun.flags & 1)) {
        return;
    }
    const Vec3 at = transform_point(now, transform_point(pot.sun.place, pot.sun_centre));
    if (at.z >= -0.1f) {
        return;
    }
    const float across = std::tan(scene.fov_y * 3.14159265f / 360); // the original's 1 / proj[3]
    // as the original's proj[2] + proj[1] x / z: right of the middle is negative
    const float sx = at.x / at.z / across / aspect, sy = at.y / at.z / across;
    // the next steps' look at each ring, at the depth of the sun's front
    const float front_z = at.z + pot.sun_radius;
    for (int k = 0; k < pot_rings && front_z < 0; ++k) {
        const float to_front = front_z / at.z;
        const Vec3 ring = {(at.x + pot.rings[k].x) * to_front, (at.y + pot.rings[k].y) * to_front, front_z};
        scene.probes.push_back({ring, flare_probes | static_cast<std::uint32_t>(viewer << 16 | k)});
    }
    const float nearer = -1.1f / at.z;
    const Vec3 front = at * nearer;
    float alpha[pot_rings];
    float seen = 0;
    for (int k = 0; k < pot_rings; ++k) {
        alpha[k] = lerp(flare.last_alpha[k], flare.alpha[k], part);
        seen += alpha[k] >= 0 ? alpha[k] : 0;
    }
    const float glow = (0.1f * seen - 0.8f) * (-front.z / length(front));
    const float fade = 1 - 0.7f * std::clamp(glow, 0.0f, 1.0f);
    const Mtx to_world = inverse(scene.camera);
    const auto add_ring = [&](Vec3 pos, int turn, float size, float grey) {
        Mtx m = translation(pos);
        rotate_z(m, turn);
        scale(m, {size, size, size});
        ModelDraw& draw = add_model(scene, pot.ring_model, multiply(to_world, m), Sort::all);
        draw.sort_whole = true;
        draw.depth_write = false;
        draw.sort_offset = -10000; // in front of all: the original's first order-table slot
        draw.colour = {grey, grey, grey, 1};
    };
    const int turn = turn_of(24576 + 8192 * (0.7f * sx + sy));
    for (int k = 0; k < pot_rings; ++k) {
        if (alpha[k] <= 0) {
            continue;
        }
        const int i = pot_rings - k;
        const Vec3 pos = {front.x + pot.rings[k].x * nearer, front.y + pot.rings[k].y * nearer, front.z};
        add_ring(pos, turn + (i << 16) / 20, across * 0.22f * (1 + alpha[k]) / pot.ring_radius,
                 fade * 0.4f * alpha[k]);
    }
    if (glow > 0) {
        add_ring(front, turn_of(24576 + 4096 * (sx + 0.5f * sy)), 4.4f * across / pot.ring_radius,
                 std::min(glow, 1.0f));
    }
}

void draw_pot_air(const PotView& pot, int viewer, float aspect, const Mtx& untilt, float part, Scene& scene) {
    if (viewer < 0 || viewer >= stage2_viewers) {
        return;
    }
    const float still_part = pot.still ? 1 : part;
    const Mtx now = multiply(scene.camera, untilt);
    for (int i = 0; pot.vapour && pot.vapour_picture >= 0 && i < pot.pod_count; ++i) {
        if (pot.pods[i].at.flags & 1) {
            draw_vapour(pot, pot.pods[i], now, still_part, scene);
        }
    }
    if (pot.has_sun) {
        draw_flare(pot, viewer, aspect, pot.flares[viewer], now, part, scene);
    }
    draw_steam(pot, pot.steams[viewer], still_part, scene);
}
