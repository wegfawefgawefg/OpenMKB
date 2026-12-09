// What drifts in the sea's water: the vents' bubbles and the marine snow, and the vents' lamps and
// glows. decomp2: bg_wat2.c (wat2_bubblers_*, wat2_bubbles_tick, wat2_snow_*, wat2_draw_lights,
// wat2_draw_bubbles, wat2_bubble_deferred_draw)
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "view/draw.hpp"
#include "view/stage2_view.hpp"
#include "view/theme2_sea.hpp"
#include "world/course.hpp"

#include <algorithm>
#include <cmath>

static constexpr float snow_cell = 10;       // the flakes fill one, tiled round the camera
static constexpr float snow_reach = 11;      // seen no further
static constexpr float fov_cotangent = 1.7320508f; // the cameras' 60 degrees
static constexpr float view_across = 1.0f / fov_cotangent * 16 / 9; // a wide view's side, a unit deep

// a vent's place: moved, turned, sized, then to its model's middle
static Mtx vent_place(const SeaView& sea, const BackgroundPose2& pose) {
    Mtx m = placed(pose.pos, pose.rot);
    scale(m, pose.size);
    translate(m, sea.vent.centre);
    return m;
}

// how big the vent looks to the eye that sees it biggest, or 0. decomp2: wat2_bubblers_tick
static float seen_size(Vec3 middle, float radius, const Stage2Eyes& eyes) {
    float seen = -1;
    for (int i = 0; i < stage2_viewers; ++i) {
        if (!eyes.seen[i]) {
            continue;
        }
        const Vec3 at = transform_point(eyes.cameras[i], middle);
        const float reach = 2 * radius;
        const float depth = -at.z;
        if (depth < -reach || std::abs(at.x) > depth * view_across + reach * 1.5f ||
            std::abs(at.y) > depth / fov_cotangent + reach * 1.5f) {
            continue;
        }
        seen = std::max(seen, at.z < -0.1f ? -(radius * fov_cotangent) / at.z : 1.0f);
    }
    return std::max(seen, 0.0f);
}

// the first free one. decomp2: wat2_spawn_bubble
static void add_bubble(SeaView& sea, const SeaMote& bubble) {
    for (SeaMote& free : sea.bubbles) {
        if (!free.used) {
            free = bubble;
            return;
        }
    }
}

// a vent swells and puffs; its lamp's picture swings. decomp2: wat2_bubblers_tick
static void step_vent(SeaView& sea, SeaVent& vent, const BackgroundObject& object, const BackgroundPose2& pose,
                      const Stage2Eyes& eyes) {
    std::uint32_t& seed = sea.seed;
    vent.last_u = vent.u;
    vent.last_v = vent.v;
    const bool was_shown = vent.shown;
    vent.shown = (object.flags & 1) && pose.shown;
    vent.last_pos = was_shown ? vent.pos : pose.pos;
    vent.last_size = was_shown ? vent.size : pose.size;
    vent.pos = pose.pos;
    vent.size = pose.size;
    vent.rot = pose.rot;
    vent.angle = static_cast<Angle>(vent.angle + vent.angle_speed);
    vent.u_vel += vent.u_accel * (1 + 4 * (pose.size.y - 1));
    vent.u_vel *= 0.997f;
    vent.u += 0.016666668f * vent.u_vel;
    vent.v = 0.5f * sine(vent.angle);
    const float rate = sea.amount * (10 * (pose.size.y - 1));
    if (!(rate > 0)) {
        return;
    }
    const Mtx place = vent_place(sea, pose);
    const float radius = sea.vent.radius;
    float owed = vent.owed + rate * seen_size(transform_point(place, {0, 0, 0}), radius, eyes);
    if (owed > 1) {
        SeaMote bubble;
        bubble.used = true;
        bubble.pos = transform_point(place, {0, 0.5f * radius, 0});
        while (owed > 1) {
            bubble.vel = transform_vector(place, {1.2f * (roll(seed) - 0.5f), 0.2f * rate * (1 + 0.5f * roll(seed)),
                                                  1.2f * (roll(seed) - 0.5f)});
            bubble.timer = static_cast<int>(60 * (2 + 1.25f * roll(seed)));
            bubble.end_radius = 1 + 3.5f * roll(seed);
            roll(seed);          // its alpha's: over 1 whatever it is, as the radius is still 0
            bubble.end_alpha = 1;
            add_bubble(sea, bubble);
            owed -= 1;
        }
    }
    vent.owed = owed;
}

void step_sea_bubbles(SeaView& sea, const Stage& stage, float seconds, const Stage2Eyes& eyes) {
    for (int i = 0; i < sea.vent_count; ++i) {
        SeaVent& vent = sea.vents[i];
        const BackgroundObject& object = (vent.at.foreground ? stage.foreground : stage.background)[vent.at.object];
        step_vent(sea, vent, object, pose_background2(object, seconds), eyes);
    }
    // they rise, take the current's speed, grow and fade at the end. decomp2: wat2_bubbles_tick
    const Vec3 flow = sea.current * 0.05f;
    for (SeaMote& bubble : sea.bubbles) {
        bubble.last_alpha = bubble.alpha;
        bubble.last_radius = bubble.radius;
        if (!bubble.used) {
            continue;
        }
        bubble.vel.y += -0.008f;
        bubble.vel = bubble.vel + (flow - bubble.vel) * 0.01f;
        bubble.pos = bubble.pos + bubble.vel;
        if (bubble.timer != 0 && bubble.timer < 30) {
            bubble.alpha *= 0.9f * static_cast<float>(bubble.timer - 1) / static_cast<float>(bubble.timer);
        } else {
            bubble.radius += 0.1f * (bubble.end_radius - bubble.radius);
            bubble.alpha += 0.2f * (bubble.end_alpha - bubble.alpha);
        }
        if (bubble.timer != 0) {
            bubble.timer -= 1;
            bubble.used = bubble.timer != 0;
        }
    }
}

// more of it as the clock runs down. decomp2: wat2_snow_tick
void step_sea_snow(SeaView& sea, const World& world) {
    std::uint32_t& seed = sea.seed;
    const int full = floor_clock(world.run);
    float density;
    if (world.screen == Screen::stage && full > 0) {
        density = 1 - static_cast<float>(world.clock) / static_cast<float>(full);
    } else {
        density = 0.5f * (1 - sine(static_cast<Angle>(static_cast<int>(12.136296f * static_cast<float>(sea.steps)) + 0x4000)));
    }
    const int count = static_cast<int>(static_cast<float>(sea_flakes + 8) * density) - 8;
    const Vec3 flow = sea.current * 0.03f;
    for (int k = 0; k < sea_flakes; ++k) {
        SeaMote& flake = sea.flakes[k];
        flake.last_alpha = flake.alpha;
        flake.last_radius = flake.radius;
        flake.timer -= 1;
        if (flake.timer <= 0) {
            if (sea_flakes - k > count) { // the first ones stop first
                flake.alpha = flake.last_alpha = 0;
                continue;
            }
            flake.timer = static_cast<int>(60 * (5 + 10 * roll(seed)));
            flake.end_alpha = 1;
            flake.alpha = flake.last_alpha = 0;
            flake.end_radius = 0.075f * (0.25f + 1.75f * roll(seed));
            flake.radius = flake.last_radius = flake.end_radius;
            flake.pos = {snow_cell * roll(seed), snow_cell * roll(seed), snow_cell * roll(seed)};
            const float x = roll(seed);
            const float y = roll(seed);
            flake.vel = {0.02f * (x - 0.5f), -0.01f * y, 0.02f * (roll(seed) - 0.5f)};
            flake.follow = 0.03f * roll(seed);
        }
        flake.vel.y += -0.0001f;
        flake.vel = flake.vel + (flow - flake.vel) * flake.follow;
        flake.pos = flake.pos + flake.vel;
        for (float* axis : {&flake.pos.x, &flake.pos.y, &flake.pos.z}) {
            while (*axis < 0) {
                *axis += snow_cell;
            }
            while (*axis > snow_cell) {
                *axis -= snow_cell;
            }
        }
        flake.radius += 0.15f * (flake.end_radius - flake.radius);
        if (flake.timer > 60) {
            flake.alpha += 0.15f * (flake.end_alpha - flake.alpha);
        } else {
            flake.alpha *= static_cast<float>(flake.timer) / static_cast<float>(flake.timer + 1);
        }
        flake.timer -= 1; // the original counts down twice a step
    }
}

// a square round `head`, stretched back along the screen to `tail`, all in the camera's space.
// decomp2: wat2_snow_deferred_draw, wat2_bubble_deferred_draw
static void add_streak(const SeaView& sea, Vec3 head, Vec3 tail, float radius, float alpha, Scene& scene) {
    Quad& quad = scene.quads.emplace_back();
    quad.texture = sea.snow_picture;
    quad.mask = sea.snow_mask;
    quad.blend = SpriteBlend::alpha;
    quad.fog = true; // decomp2: wat2_particle_gx_setup
    quad.colour = {1, 1, 1, alpha};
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
    // stretched along the way from its back edge
    const Vec3 back = {head.x - radius * way.x, head.y - radius * way.y, head.z};
    const float stretch = (gap + 2 * radius) / (2 * radius);
    for (Vec3& corner : quad.corners) {
        const float along = dot(corner - back, way);
        corner = corner + way * (along * (stretch - 1));
    }
}

static bool in_view(Vec3 at, float radius, float across) {
    const float depth = -at.z;
    return depth > 0.1f && std::abs(at.x) <= depth * across + radius && std::abs(at.y) <= depth * across + radius;
}

// far to near, each a streak back to where it was two steps ago. decomp2: wat2_draw_bubbles
static void draw_bubbles(const SeaView& sea, const Mtx& now, float across, float part, Scene& scene) {
    std::array<std::pair<float, int>, sea_bubbles> order;
    int count = 0;
    for (int i = 0; i < sea_bubbles; ++i) {
        const SeaMote& bubble = sea.bubbles[i];
        const float alpha = bubble.last_alpha + (bubble.alpha - bubble.last_alpha) * part;
        if (!bubble.used || alpha <= 0 || bubble.radius <= 0) {
            continue;
        }
        const Vec3 head = transform_point(now, bubble.pos - bubble.vel * (1 - part));
        if (in_view(head, bubble.radius * sea.mote_radius, across)) {
            order[count++] = {head.z, i};
        }
    }
    std::sort(order.begin(), order.begin() + count);
    for (int k = 0; k < count; ++k) {
        const SeaMote& bubble = sea.bubbles[order[k].second];
        const Vec3 at = bubble.pos - bubble.vel * (1 - part);
        const Vec3 head = transform_point(now, at);
        const Vec3 tail = transform_point(now, at - bubble.vel * 2);
        if (tail.z >= -0.1f) {
            continue;
        }
        const float radius = (bubble.last_radius + (bubble.radius - bubble.last_radius) * part) * sea.mote_radius;
        const float alpha = bubble.last_alpha + (bubble.alpha - bubble.last_alpha) * part;
        add_streak(sea, head, tail, radius, std::min(alpha, 1.0f), scene);
    }
}

// the flakes in the 27 cells round the camera, faded near and far. decomp2: wat2_snow_deferred_draw
static void draw_snow(const SeaView& sea, const Mtx& now, float across, float part, Scene& scene) {
    const Vec3 eye = inverse_point(now, {0, 0, 0});
    const auto cell_of = [](float value) {
        return snow_cell * static_cast<float>(static_cast<int>(0.1f * (value < 0 ? value - snow_cell : value)));
    };
    const Vec3 cell = {cell_of(eye.x), cell_of(eye.y), cell_of(eye.z)};
    for (int z = -1; z <= 1; ++z) {
        for (int y = -1; y <= 1; ++y) {
            for (int x = -1; x <= 1; ++x) {
                const Vec3 corner = cell + Vec3{snow_cell * x, snow_cell * y, snow_cell * z};
                for (const SeaMote& flake : sea.flakes) {
                    float alpha = flake.last_alpha + (flake.alpha - flake.last_alpha) * part;
                    if (alpha <= 0) {
                        continue;
                    }
                    const float radius = (flake.last_radius + (flake.radius - flake.last_radius) * part) * sea.mote_radius;
                    const Vec3 at = corner + flake.pos - flake.vel * (1 - part);
                    const Vec3 head = transform_point(now, at);
                    if (!in_view(head, radius, across)) {
                        continue;
                    }
                    const float reach = length(head);
                    if (reach > snow_reach) {
                        continue;
                    }
                    if (reach > snow_reach - 1) {
                        alpha *= snow_reach - reach;
                    } else if (reach < 1) {
                        alpha *= reach;
                    }
                    const Vec3 tail = transform_point(now, at - flake.vel);
                    if (tail.z >= -0.1f) {
                        continue;
                    }
                    add_streak(sea, head, tail, radius, alpha, scene);
                }
            }
        }
    }
}

// pulled toward the camera by `radius`, square to it, if in front. decomp2: wat2_draw_lights
static bool pulled(Vec3& at, float radius, float& size) {
    if (!(at.z < -(0.1f + radius))) {
        return false;
    }
    size = (at.z + radius) / at.z;
    at = {at.x * size, at.y * size, at.z + radius};
    return true;
}

static ModelDraw& add_glowing(Scene& scene, ModelId model, const Mtx& eye, Vec3 at, float size) {
    Mtx m = multiply(eye, translation(at));
    scale(m, {size, size, size});
    ModelDraw& draw = add_model(scene, model, m, Sort::all);
    draw.sort_whole = true;
    draw.depth_write = false;
    return draw;
}

// each vent's lamp, its picture swinging, a glow round it, and a second over it as it swells.
// decomp2: wat2_draw_lights
static void draw_lights(const SeaView& sea, const Mtx& untilt, float part, Scene& scene) {
    if (sea.lamp < 0 || sea.glow.id < 0 || !(sea.glow.radius > 0)) {
        return;
    }
    const Mtx eye = inverse(scene.camera);
    const Mtx now = multiply(scene.camera, untilt);
    const float radius = sea.vent.radius;
    for (int i = 0; i < sea.vent_count; ++i) {
        const SeaVent& vent = sea.vents[i];
        if (!vent.shown) {
            continue;
        }
        const Vec3 swelled = vent.last_size + (vent.size - vent.last_size) * part;
        Mtx place = multiply(vent.at.foreground ? scene.camera : now,
                             placed(vent.last_pos + (vent.pos - vent.last_pos) * part, vent.rot));
        translate(place, sea.vent.centre);
        Vec3 at = {place.m[0][3], place.m[1][3], place.m[2][3]};
        float size = 1;
        if (pulled(at, radius, size)) {
            ModelDraw& lamp = add_glowing(scene, sea.lamp, eye, at, size);
            lamp.uv_scroll[0] = vent.last_u + (vent.u - vent.last_u) * part;
            lamp.uv_scroll[1] = vent.last_v + (vent.v - vent.last_v) * part;
            const float swell = 1 + 0.5f * (std::max(swelled.x, swelled.y) - 1);
            add_glowing(scene, sea.glow.id, eye, at, swell * size * (3.5f * radius / sea.glow.radius));
        }
        if (swelled.y <= 1) {
            continue;
        }
        translate(place, {0, radius * swelled.y, 0});
        at = {place.m[0][3], place.m[1][3], place.m[2][3]};
        if (pulled(at, radius, size)) {
            const float grey = std::min(0.75f * (swelled.y - 1), 1.0f);
            add_glowing(scene, sea.glow.id, eye, at, size * (3 * radius / sea.glow.radius)).colour = {grey, grey, grey, 1};
        }
    }
}

void draw_sea_air(const SeaView& sea, const Mtx& untilt, float part, Scene& scene) {
    part = sea.still ? 1 : part;
    draw_lights(sea, untilt, part, scene);
    if (sea.snow_picture < 0 || sea.snow_mask < 0 || split_view(scene)) { // decomp2: wat2_particles_init
        return;
    }
    const Mtx now = multiply(scene.camera, untilt);
    const float across = 1.25f * std::tan(scene.fov_y * 3.14159265f / 360) * 16 / 9; // wide windows too
    draw_bubbles(sea, now, across, part, scene);
    draw_snow(sea, now, across, part, scene);
}
