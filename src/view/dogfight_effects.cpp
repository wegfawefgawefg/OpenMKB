// Monkey Dogfight's effects, from the world's cues and its pilots: the hit and blast explosions,
// the smoke behind a downed plane, the exhaust streaks behind a plane under throttle, the
// missiles' smoke trails, and a picked-up item circling the ball then flying to the screen's
// corner. decomp2: dogfight_effect.c, dogfight_missile.c (dogfight_missile_draw_trail),
// dogfight.c (dogfight_exhaust), item_dogfight.c
#include "view/dogfight_view.hpp"

#include "math/mtx.hpp"
#include "view/draw.hpp"
#include "view/shot_effects.hpp"

#include <algorithm>
#include <cmath>

static constexpr std::size_t max_fx = 400;
static constexpr int blast_first = 46, blast_frames = 24; // decomp2: dogfightExplosion2Models
static constexpr int smoke_model = 0x6E;
static constexpr float fly_tan_half = 0.57735027f; // the fight's 60 degree view

static float random01(DogfightView& view) {
    return shot_fx_random01(view.seed);
}

static void add(DogfightView& view, const DogfightFx& fx) {
    if (view.fx.size() < max_fx) {
        view.fx.push_back(fx);
    }
}

// the world's camera of a player, as view.cpp builds it
static Mtx player_camera(const World& world, int player) {
    const PlayCamera& camera = world.players[player].camera;
    Mtx m = identity();
    rotate_z(m, -camera.rot.z);
    rotate_x(m, -camera.rot.x);
    rotate_y(m, -camera.rot.y);
    translate(m, -camera.eye);
    return m;
}

// decomp2: dogfight_missile_collide's explosions (effect 0x28)
static void add_blast(DogfightView& view, const World& world, const Cue& cue) {
    const int what = cue.value & 0xFF;
    const int more = cue.value >> 8;
    DogfightFx fx{DogfightFxKind::blast};
    fx.player = -1;
    fx.pos = cue.pos;
    fx.scale = 0.5f;
    if (what == static_cast<int>(DogfightCue::hit)) {
        const Ball& ball = world.balls[cue.player & 7];
        fx.player = cue.player & 7;
        fx.pos = ball.pos;
        fx.scale = 0.15f;
        fx.vel = ball.vel * 0.9f;
    } else if ((more & 3) == 2) {
        const Ball& ball = world.balls[cue.player & 7];
        fx.player = cue.player & 7;
        fx.pos = ball.pos - Vec3{0, 1, 0};
        fx.vel = ball.vel * 0.8f;
    }
    fx.prev = fx.pos;
    add(view, fx);
}

// decomp2: dogfight_banana_orbit_init, from item_dogfight.c's pick-up
static void add_item(DogfightView& view, const World& world, const Cue& cue) {
    const int player = cue.player & 7;
    const bool missiles = (cue.value >> 8) == static_cast<int>(DogfightItemKind::missiles);
    DogfightFx fx{DogfightFxKind::orbit};
    fx.player = player;
    fx.missiles = missiles;
    fx.pos = fx.prev = cue.pos;
    fx.offset = cue.pos - world.balls[player].pos;
    fx.scale = 0.4f * (missiles ? 8.0f : 4.0f);
    fx.target_scale = 0.5f * fx.scale;
    fx.timer = 30;
    fx.spin_to = 0x1000;
    add(view, fx);
}

// decomp2: dogfight_exhaust: five streaks a step behind a person's plane under throttle
static void add_exhaust(DogfightView& view, const World& world, int player) {
    const Ball& ball = world.balls[player];
    // under and behind the plane (it flies along the ball's -z)
    const Vec3 base = ball.pos + transform_vector(ball.transform, {0, -0.5f, 1});
    const Vec3 vel = ball.vel * 0.75f;
    for (int i = 0; i < 5; ++i) {
        DogfightFx fx{DogfightFxKind::streak};
        fx.player = player;
        Vec3 r = {random01(view), random01(view), random01(view)};
        r = (r * 1.5f - Vec3{0.75f, 0.75f, 0.75f}) * (0.1f * (5 * random01(view)));
        fx.vel = r + vel;
        fx.pos = fx.prev = base + fx.vel * 2;
        fx.colour = {0.1f, 0.1f, 0.1f, 1};
        fx.timer = static_cast<int>(0.1f * 60 + 0.3f * 60 * random01(view));
        fx.scale = 1;
        fx.prev_cam = transform_point(player_camera(world, player), fx.pos);
        add(view, fx);
    }
}

// decomp2: dogfight_puff_init (effect 0x2C), every 0.1 to 0.2 s behind a downed plane
static void add_smoke(DogfightView& view, const World& world, int player) {
    const Ball& ball = world.balls[player];
    DogfightFx fx{DogfightFxKind::smoke};
    fx.player = player;
    fx.timer = static_cast<int>(0.2f * 60 + 60 * (0.4f + 0.1f * random01(view)));
    fx.length = fx.timer;
    fx.pos = fx.prev = ball.pos;
    fx.vel = ball.vel * 0.8f;
    fx.scale_y = 1 + 0.5f * random01(view);
    fx.roll = static_cast<int>(random01(view) * 32768);
    add(view, fx);
}

// a step of one effect; false when it's done
static bool step_fx(DogfightFx& fx, const World& world) {
    fx.prev = fx.pos;
    switch (fx.kind) {
    case DogfightFxKind::blast:
        // decomp2: dogfight_explosion2_main: a model every other step
        fx.pos = fx.pos + fx.vel;
        return ++fx.age < blast_frames * 2;
    case DogfightFxKind::orbit: {
        // decomp2: dogfight_banana_orbit_main: up around the ball, half the size, then off to the corner
        if (--fx.timer == 0) {
            fx.kind = DogfightFxKind::fly;
            fx.camera_space = false;
            fx.timer = -1;
            return true;
        }
        const Ball& ball = world.balls[fx.player];
        const float t = (30.0f - static_cast<float>(fx.timer)) / 30;
        const float h = 0.75f + 0.5f * t;
        fx.offset.x *= 0.8f;
        fx.offset.y += 0.2f * (h - fx.offset.y);
        fx.offset.z *= 0.8f;
        fx.pos = ball.pos + fx.offset;
        fx.spin += (fx.spin_to - fx.spin) >> 3;
        fx.yaw += fx.spin;
        fx.scale += 0.2f * (fx.target_scale - fx.scale);
        return true;
    }
    case DogfightFxKind::fly:
        return fx.timer != 0;
    case DogfightFxKind::streak:
        // decomp2: dogfight_streak_main
        fx.prev_cam = transform_point(player_camera(world, fx.player), fx.pos);
        fx.vel = fx.vel * 0.992f;
        fx.pos = fx.pos + fx.vel;
        if (fx.timer < 10) {
            fx.colour.r *= 0.96f;
            fx.colour.g *= 0.87f;
            fx.colour.b *= 0.86f;
            fx.scale = static_cast<float>(fx.timer) / 24;
        }
        return --fx.timer > 0;
    case DogfightFxKind::smoke:
        // decomp2: dogfight_puff_main
        fx.pos = fx.pos + fx.vel;
        fx.vel = fx.vel * 0.995f;
        fx.scale = fx.scale_y * (1 - static_cast<float>(fx.timer) / static_cast<float>(fx.length));
        fx.colour.a = fx.timer <= 12 ? static_cast<float>(fx.timer) / 12 : 1;
        return --fx.timer > 0;
    }
    return false;
}

// decomp2: dogfight_banana_fly_init / main: into the camera's space, then to the score's corner
static void step_fly(DogfightFx& fx, DogfightView& view, const World& world) {
    if (fx.timer < 0) {
        const Mtx camera = player_camera(world, fx.player);
        fx.pos = fx.prev = transform_point(camera, fx.pos);
        fx.camera_space = true;
        fx.timer = static_cast<int>(60 * (0.25f + 0.125f * random01(view)));
        fx.yaw = fx.yaw - world.players[fx.player].camera.rot.y;
        return;
    }
    // the corner's place at 2 in front: the score's for bananas, the top middle for missiles
    const float sx = fx.missiles ? 320.0f : 120.0f, sy = fx.missiles ? 0.0f : 70.0f;
    const float half = 2 * fly_tan_half; // the view's half height at z = -2
    const Vec3 target = {half * (4.0f / 3) * (sx - 320) / 320, half * (240 - sy) / 240, -2};
    const float radius = fx.missiles ? view.missile_radius : view.bunch_radius;
    const float target_scale = radius > 0 ? 0.053333335f * half / radius : 0.01f;
    const float step = 1.0f / static_cast<float>(fx.timer);
    fx.prev = fx.pos;
    fx.pos = fx.pos + (target - fx.pos) * step;
    fx.scale += step * (target_scale - fx.scale);
    fx.spin -= fx.spin >> 7;
    fx.yaw += fx.spin;
    fx.timer -= 1;
}

void step_dogfight_effects(DogfightView& view, const World& world) {
    if (world.screen != Screen::dogfight) {
        view.fx.clear();
        view.trails = {};
        return;
    }
    for (std::size_t i = 0; i < view.fx.size();) {
        DogfightFx& fx = view.fx[i];
        const bool going = fx.kind == DogfightFxKind::fly ? (step_fly(fx, view, world), fx.timer != 0) : step_fx(fx, world);
        if (!going) {
            view.fx[i] = view.fx.back();
            view.fx.pop_back();
            continue;
        }
        ++i;
    }
    for (int c = 0; c < std::min<int>(world.cue_count, static_cast<int>(world.cues.size())); ++c) {
        const Cue& cue = world.cues[static_cast<std::size_t>(c)];
        if (cue.kind != CueKind::dogfight) {
            continue;
        }
        const int what = cue.value & 0xFF;
        if (what == static_cast<int>(DogfightCue::hit) || what == static_cast<int>(DogfightCue::blast)) {
            add_blast(view, world, cue);
        } else if (what == static_cast<int>(DogfightCue::item)) {
            add_item(view, world, cue);
        }
    }
    const Dogfight& fight = world.dogfight;
    for (int i = 0; i < max_players; ++i) {
        const Pilot& pilot = fight.pilots[i];
        if (!pilot.in || !world.balls[i].used) {
            continue;
        }
        // decomp2: dogfight_flight_physics calls dogfight_exhaust; not for the computer's planes
        if (!pilot.computer && pilot.flying && !pilot.down && pilot.sea_steps == 0 && pilot.throttle > 0) {
            add_exhaust(view, world, i);
        }
        // decomp2: dogfight_ball_main's smoke while shot down
        if (pilot.down && !pilot.in_sea) {
            if (--view.smoke_wait[static_cast<std::size_t>(i)] <= 0) {
                add_smoke(view, world, i);
                view.smoke_wait[static_cast<std::size_t>(i)] = static_cast<int>(60 * (0.1f + 0.1f * random01(view)));
            }
        } else {
            view.smoke_wait[static_cast<std::size_t>(i)] = 1;
        }
    }
    // decomp2: dogfight_missile_main: a trail point every second step, the newest following the missile
    for (int i = 0; i < max_dogfight_shots; ++i) {
        const DogfightShot& shot = fight.shots[i];
        DogfightTrail& trail = view.trails[static_cast<std::size_t>(i)];
        if (!shot.used || shot.bullet) {
            trail.count = 0;
            continue;
        }
        if (shot.age < trail.age || trail.count == 0) {
            trail = {};
            trail.points[0] = shot.pos;
            trail.count = 1;
        }
        trail.age = shot.age;
        if (shot.stopped) {
            continue;
        }
        if (trail.wait <= 0) {
            trail.count = std::min(trail.count + 1, dogfight_trail_points);
            std::copy_backward(trail.points.begin(), trail.points.end() - 1, trail.points.end());
            std::copy_backward(trail.s.begin(), trail.s.end() - 1, trail.s.end());
            trail.points[0] = shot.pos;
            trail.s[0] = trail.next++;
            trail.wait = 1;
        } else {
            trail.wait -= 1;
            trail.points[0] = shot.pos;
            trail.s[0] = trail.next;
        }
    }
}

// how much bigger a thing must be to show `pixels` tall at `pos` in this view, or 1
static float at_least(const Scene& scene, Vec3 pos, float pixels) {
    const float tan_half = std::tan(scene.fov_y * 3.14159265f / 360);
    const float height = 240 * scene.rect[3];
    const float distance = std::sqrt(sum_of_squares(transform_point(scene.camera, pos)));
    const float dist = tan_half * distance;
    return height / dist < pixels ? pixels * dist / height : 1;
}

// decomp2: dogfight_streak_draw: an added line from where it is to half again past where it was
static void draw_streak(const DogfightFx& fx, float part, Scene& scene) {
    const Vec3 a = transform_point(scene.camera, fx.prev + (fx.pos - fx.prev) * part);
    const Vec3 b = fx.prev_cam * 1.5f - a * 0.5f;
    if (a.z > -0.1f || b.z > -0.1f) {
        return;
    }
    const float w = a.z < -3 ? 1.5f : a.z > 0 ? 4.5f : 1.5f + (3 + a.z);
    const float tan_half = std::tan(scene.fov_y * 3.14159265f / 360);
    const auto half_at = [&](float z) { return w * 2 * -z * tan_half / (480 * scene.rect[3]); };
    float dx = b.x / -b.z - a.x / -a.z, dy = b.y / -b.z - a.y / -a.z;
    const float length = std::sqrt(dx * dx + dy * dy);
    if (length < 1e-6f) {
        dx = 1, dy = 0;
    } else {
        dx /= length, dy /= length;
    }
    Quad& quad = scene.quads.emplace_back();
    quad.corners[0] = {a.x - dy * half_at(a.z), a.y + dx * half_at(a.z), a.z};
    quad.corners[1] = {a.x + dy * half_at(a.z), a.y - dx * half_at(a.z), a.z};
    quad.corners[2] = {b.x + dy * half_at(b.z), b.y - dx * half_at(b.z), b.z};
    quad.corners[3] = {b.x - dy * half_at(b.z), b.y + dx * half_at(b.z), b.z};
    quad.colour = {fx.colour.r, fx.colour.g, fx.colour.b, 1};
    quad.corner_alpha[2] = quad.corner_alpha[3] = 0.35f;
    quad.blend = SpriteBlend::add;
}

// decomp2: dogfight_missile_draw_trail: a strip 0.3 wide facing the eye, added, fading to its end
static void draw_trails(const DogfightView& view, const World& world, Scene& scene) {
    if (view.trail_texture == no_texture) {
        return;
    }
    const Mtx to_world = inverse(scene.camera);
    const Vec3 eye = transform_point(to_world, {0, 0, 0});
    for (int i = 0; i < max_dogfight_shots; ++i) {
        const DogfightShot& shot = world.dogfight.shots[i];
        const DogfightTrail& trail = view.trails[static_cast<std::size_t>(i)];
        if (!shot.used || shot.bullet) {
            continue;
        }
        const int faded = shot.stopped ? shot.stop_steps : 0;
        const int count = std::min(dogfight_trail_points - faded, trail.count);
        if (count < 2) {
            continue;
        }
        std::array<Vec3, 2> last{};
        float last_alpha = 0, last_s = 0;
        for (int k = 0; k < count; ++k) {
            const Vec3 p = trail.points[static_cast<std::size_t>(k)];
            const int j = k + 1 == count ? k - 1 : k + 1;
            const Vec3 dir = j > k ? trail.points[static_cast<std::size_t>(j)] - p : p - trail.points[static_cast<std::size_t>(j)];
            Vec3 side = cross(eye - p, dir);
            const float length = std::sqrt(sum_of_squares(side));
            side = length > 1e-6f ? side * (0.15f / length) : Vec3{};
            const std::array<Vec3, 2> edge = {transform_point(scene.camera, p - side), transform_point(scene.camera, p + side)};
            const float alpha = static_cast<float>((dogfight_trail_points - faded - k) * 144 / dogfight_trail_points) / 255;
            const float s = static_cast<float>(trail.s[static_cast<std::size_t>(k)]);
            if (k > 0) {
                Quad& quad = scene.quads.emplace_back();
                quad.texture = view.trail_texture;
                quad.corners[0] = last[0];
                quad.corners[1] = last[1];
                quad.corners[2] = edge[1];
                quad.corners[3] = edge[0];
                quad.uv[0][0] = last_s, quad.uv[0][1] = 0;
                quad.uv[1][0] = last_s, quad.uv[1][1] = 1;
                quad.uv[2][0] = s, quad.uv[2][1] = 1;
                quad.uv[3][0] = s, quad.uv[3][1] = 0;
                quad.corner_alpha[0] = quad.corner_alpha[1] = last_alpha;
                quad.corner_alpha[2] = quad.corner_alpha[3] = alpha;
                quad.colour = {1, 1, 1, 1};
                quad.blend = SpriteBlend::add;
                quad.repeat_u = true;
            }
            last = edge;
            last_alpha = alpha;
            last_s = s;
        }
    }
}

void draw_dogfight_effects(const DogfightView& view, const World& world, int player, float part, Scene& scene) {
    draw_trails(view, world, scene);
    const Mtx to_world = inverse(scene.camera);
    for (const DogfightFx& fx : view.fx) {
        const Vec3 pos = fx.prev + (fx.pos - fx.prev) * part;
        switch (fx.kind) {
        case DogfightFxKind::blast: {
            // decomp2: dogfight_explosion2_draw: at least two pixels big, see-through in the hit one's view
            const int model = blast_first + std::min(fx.age >> 1, blast_frames - 1);
            Mtx m = shot_fx_facing(scene, pos, to_world);
            const float size = at_least(scene, pos, 2) * fx.scale;
            scale(m, {size, size, size});
            add_shot_fx(scene, view.first + model, m, fx.player == player ? 0.7f : 1, {1, 1, 1, 1}, false);
            break;
        }
        case DogfightFxKind::smoke: {
            // decomp2: dogfight_puff_draw: at least twelve pixels
            Mtx m = shot_fx_facing(scene, pos, to_world);
            rotate_z(m, fx.roll);
            const float size = at_least(scene, pos, 12) * fx.scale;
            scale(m, {size, size, size});
            add_shot_fx(scene, view.first + smoke_model, m, fx.colour.a, {1, 1, 1, 1}, false);
            break;
        }
        case DogfightFxKind::orbit: {
            // decomp2: dogfight_banana_orbit_draw
            Mtx m = translation(pos);
            rotate_y(m, fx.yaw);
            scale(m, {fx.scale, fx.scale, fx.scale});
            add_model(scene, view.first + (fx.missiles ? dogfight_missile_model : dogfight_bunch_model), m, Sort::all);
            break;
        }
        case DogfightFxKind::fly: {
            // decomp2: dogfight_banana_fly_draw, in its player's view only
            if (fx.player != player || !fx.camera_space) {
                break;
            }
            Mtx m = multiply(to_world, translation(pos));
            rotate_y(m, fx.yaw);
            scale(m, {fx.scale, fx.scale, fx.scale});
            add_shot_fx(scene, view.first + (fx.missiles ? dogfight_missile_model : dogfight_bunch_model), m, 1,
                        {1, 1, 1, 1}, true);
            break;
        }
        case DogfightFxKind::streak:
            if (fx.player == player) {
                draw_streak(fx, part, scene);
            }
            break;
        }
    }
}
