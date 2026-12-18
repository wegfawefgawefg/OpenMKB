// decomp: mini_fight_12.c; decomp2: mini_fight_12.c. The ring bell, the same in both games but for its
// models and game 2's wide screen. Hung in front of the camera, it drops in through a blind
// of 20 bars as the count down starts and leaves as the fight starts; it rings in the corner as a round
// ends. Replayed from the phase's start each frame, so it follows the world alone.
#include "view/draw.hpp"
#include "view/fight_view.hpp"

#include <algorithm>
#include <cmath>

static constexpr float tan_30 = 0.57735026f; // mathutil_tan(0x1555)

struct Bell {
    int state = 0, timer = 0;
    float shown = 0, shown_speed = 0, shown_target = 0;
    Vec3 pos{}, pos_target{};
    Vec3 rot{}, rot_vel{};
    int hammer_state = 0, hammer_timer = 0;
    Vec3 hammer_pos{}, hammer_vel{};
    float hammer_angle = 0, hammer_angle_vel = 0;
};

// the bell's own rand(), the same for a round every frame
struct BellDice {
    std::uint32_t seed;
};
static float dice(BellDice& dice) {
    return roll(dice.seed);
}

// the camera distance at which the stand fills a 60-degree view
static float bell_distance(const FightView& view, bool two) {
    return -(two ? view.bell2_radius : view.bell1_radius) / tan_30;
}

static Vec3 framed(float x, float y, float z) {
    return {1.3333334f * (x * (z * tan_30)), y * (z * tan_30), z};
}

// decomp2: fight_bell_main
static void step_bell(Bell& bell, float distance, bool wide, BellDice& rng) {
    switch (bell.state) {
    case 1:
        bell.state = 2;
        bell.shown_target = 1;
        bell.shown_speed = 0.016666668f;
        bell.pos_target = framed(0, 0.25f, 2 * distance);
        [[fallthrough]];
    case 2:
        if (--bell.timer <= 0) {
            bell.state = 3;
        }
        break;
    case 3:
        bell.state = 4;
        bell.pos_target = framed(0, 0.25f, 1.5f * distance);
        bell.shown_target = 0;
        bell.shown_speed = 0.016666668f;
        break;
    case 5:
        bell.state = 6;
        bell.shown_target = 1;
        bell.shown_speed = 0.06666667f;
        bell.pos_target = framed(0.7f, -0.75f, 3 * distance);
        if (wide) {
            bell.pos_target.y *= 0.8660254f;
        }
        [[fallthrough]];
    case 6:
        if (--bell.timer <= 0) {
            bell.state = 0;
            bell.shown_target = 0;
            bell.shown_speed = 0.033333335f;
        }
        break;
    default:
        break;
    }
    if (bell.shown < bell.shown_target) {
        bell.shown = std::min(bell.shown + bell.shown_speed, bell.shown_target);
    } else if (bell.shown > bell.shown_target) {
        bell.shown = std::max(bell.shown - bell.shown_speed, bell.shown_target);
    }
    bell.pos = bell.pos + (bell.pos_target - bell.pos) * 0.1f;

    // the bell swings back to rest
    bell.rot_vel = bell.rot_vel * 0.96f;
    bell.rot_vel = bell.rot_vel + bell.rot * -0.8f;
    bell.rot = bell.rot + bell.rot_vel;

    switch (bell.hammer_state) {
    case 0:
        bell.hammer_vel = bell.hammer_vel * 0.94f;
        bell.hammer_vel.y += -0.16f;
        bell.hammer_angle_vel *= 0.9f;
        break;
    case 1: {
        bell.hammer_state = 2;
        const float t = static_cast<float>(bell.hammer_timer);
        bell.hammer_vel.x = -0.5f * (-0.4f * t) + -bell.hammer_pos.x / t;
        bell.hammer_angle_vel = -0.5f * (-207.0f * t) + -bell.hammer_angle / t;
    }
        [[fallthrough]];
    case 2:
        bell.hammer_timer -= 1;
        bell.hammer_vel.x += -0.4f;
        bell.hammer_vel.y = 0.1f * (5 - bell.hammer_pos.y);
        bell.hammer_angle_vel += -207.0f;
        if (bell.hammer_timer <= 0) {
            // the hit kicks the bell about a random axis
            bell.hammer_state = 3;
            Mtx turn = identity();
            rotate_y(turn, static_cast<int>(dice(rng) * 32767));
            rotate_x(turn, static_cast<int>(dice(rng) * 32767));
            bell.rot_vel = bell.rot_vel + transform_vector(turn, {0, 0, 2048 * (0.5f + dice(rng))});
        }
        break;
    case 3:
        bell.hammer_state = 4;
        bell.hammer_timer = static_cast<int>(30 * dice(rng));
        [[fallthrough]];
    case 4:
        bell.hammer_timer -= 1;
        bell.hammer_vel = bell.hammer_vel * 0.85f;
        bell.hammer_angle_vel *= 0.85f;
        if (bell.hammer_timer <= 0) {
            bell.hammer_state = 0;
        }
        break;
    default:
        break;
    }
    bell.hammer_pos = bell.hammer_pos + bell.hammer_vel;
    if (bell.hammer_pos.x < 0) {
        bell.hammer_pos.x = 0;
        if (bell.hammer_vel.x < 0) {
            bell.hammer_vel.x *= -0.8f;
        }
    }
    if (bell.hammer_pos.y < 0) {
        bell.hammer_pos.y = 0;
        if (bell.hammer_vel.y < 0) {
            bell.hammer_vel.y *= -0.8f;
        }
        bell.hammer_angle_vel *= 0.9f;
    }
    bell.hammer_angle += bell.hammer_angle_vel;
    if (bell.hammer_angle < 0) {
        bell.hammer_angle = 0;
        if (bell.hammer_angle_vel < 0) {
            bell.hammer_angle_vel *= -0.8f;
        }
    }
}

// decomp2: fight_bell_show, fight_bell_hide, fight_bell_ring
static void show(Bell& bell, int timer) {
    bell.state = 1;
    bell.timer = timer;
}
static void ring(Bell& bell, int timer) {
    bell.hammer_state = 1;
    bell.hammer_timer = timer;
}

// a count down: shown for 180 steps, the hammer hitting as it ends. decomp2: fight_count_down
static void run_count_down(Bell& bell, int steps, float distance, bool wide, BellDice& rng) {
    for (int at = 0; at < steps; ++at) {
        if (at == 0) {
            show(bell, fight_countdown_steps);
        }
        if (at == fight_countdown_steps - 30) {
            ring(bell, 30);
        }
        step_bell(bell, distance, wide, rng);
    }
}

static void run(Bell& bell, int steps, float distance, bool wide, BellDice& rng) {
    for (int at = 0; at < steps; ++at) {
        step_bell(bell, distance, wide, rng);
    }
}

// where it is `mains` steps into the phase. decomp2: fight_bell_init and the calls in mini_fight_4.c
static bool bell_at(const FightView& view, const Fight& fight, int mains, bool wide, Bell& bell) {
    const float distance = bell_distance(view, fight.game == Game::two);
    BellDice rng{0x9E3779B9u ^ (static_cast<std::uint32_t>(fight.round) * 7919u) ^
                 (static_cast<std::uint32_t>(fight.phase) << 20)};
    // decomp2: fight_bell_init; after a round, gone from the corner; after a fight, hidden in the middle
    bell.pos = {0, 0, distance};
    bell.hammer_pos.x = 10 * dice(rng);
    bell.hammer_angle = 12288 * dice(rng);
    if (fight.round > 1) {
        bell.pos = framed(0.7f, -0.75f, 3 * distance);
        bell.hammer_angle = 0;
    }
    bell.pos_target = bell.pos;
    const Vec3 hidden = framed(0, 0.25f, 1.5f * distance);
    switch (fight.phase) {
    case FightPhase::countdown:
        run_count_down(bell, mains, distance, wide, rng);
        return true;
    case FightPhase::play:
        run_count_down(bell, fight_countdown_steps + 1, distance, wide, rng);
        run(bell, mains, distance, wide, rng);
        return true;
    case FightPhase::sudden_countdown:
    case FightPhase::sudden:
        bell.state = 4;
        bell.pos = bell.pos_target = hidden;
        run_count_down(bell, fight.phase == FightPhase::sudden ? fight_countdown_steps + 1 : mains, distance, wide,
                       rng);
        run(bell, fight.phase == FightPhase::sudden ? mains : 0, distance, wide, rng);
        return true;
    case FightPhase::round_end:
        // decomp2: fight_round_end_init's ring(7) and hide(123); fight_round_end's ring every 19 steps
        bell.state = 4;
        bell.pos = bell.pos_target = hidden;
        bell.hammer_angle = 0;
        for (int at = 0; at < mains; ++at) {
            if (at == 0) {
                ring(bell, 7);
                bell.state = 5;
                bell.timer = 104 + 19;
            }
            const int left = 104 - at;
            if (at > 0 && left > 0 && left % 19 == 0) {
                ring(bell, 19);
            }
            step_bell(bell, distance, wide, rng);
        }
        return true;
    default:
        return false;
    }
}

static Bell between_bells(const Bell& a, const Bell& b, float part) {
    Bell bell = b;
    bell.shown = a.shown + (b.shown - a.shown) * part;
    bell.pos = a.pos + (b.pos - a.pos) * part;
    bell.rot = a.rot + (b.rot - a.rot) * part;
    bell.hammer_pos = a.hammer_pos + (b.hammer_pos - a.hammer_pos) * part;
    bell.hammer_angle = a.hammer_angle + (b.hammer_angle - a.hammer_angle) * part;
    return bell;
}

// a quad over the whole view at camera depth z, or a bar of it from y0 to y1
static Quad mask(float z, float x, float y0, float y1) {
    Quad quad;
    quad.corners[0] = {x, y0, z};
    quad.corners[1] = {-x, y0, z};
    quad.corners[2] = {-x, y1, z};
    quad.corners[3] = {x, y1, z};
    return quad;
}

bool draw_fight_bell(const FightView& view, const World& world, float part, float aspect, const Scene& fight,
                     Scene& scene) {
    const bool two = world.fight.game == Game::two;
    const ModelId* models = two ? view.bell2 : view.bell1;
    if (models[0] < 0) {
        return false;
    }
    const bool wide = two && aspect > 1.5f; // game 1 has no wide screen
    Bell now, next;
    const int mains = world.fight.steps + 1;
    if (!bell_at(view, world.fight, mains, wide, now) || !bell_at(view, world.fight, mains + 1, wide, next)) {
        return false;
    }
    const Bell bell = between_bells(now, next, part);
    if (bell.shown <= 0) {
        return false;
    }
    std::copy(std::begin(fight.rect), std::end(fight.rect), scene.rect);
    scene.camera = identity();
    scene.fov_y = fight.fov_y;
    scene.near_z = fight.near_z;
    scene.far_z = fight.far_z;
    scene.clear = false;
    scene.ambient = fight.ambient;
    // the fight's lights, seen from its camera
    for (const Light& light : fight.lights) {
        Light& own = scene.lights.emplace_back(light);
        own.direction = light.point ? transform_point(fight.camera, light.direction)
                                    : transform_vector(fight.camera, light.direction);
        own.spot_direction = transform_vector(fight.camera, light.spot_direction);
    }

    // the depth: through the blind of 20 bars as it comes and goes, all of it when shown
    // decomp2: fight_bell_draw, fight_bell_draw_depth_quad, fight_bell_draw_blinds
    const float tan_half = std::tan(fight.fov_y * 3.14159265f / 360);
    const float far = -10000;
    if (bell.shown < 1) {
        const float near = -0.1001f;
        scene.depth_masks.push_back(mask(near, near * tan_half * aspect, near * tan_half, -near * tan_half));
        const float h = 0.05f * (20000 * tan_half);
        const float w = 10000 * tan_half * aspect;
        float a = 4 * bell.shown;
        float y = far * tan_half + 0.5f * h;
        for (int i = 0; i < 20; ++i, y += h) {
            const float c = 0.5f * (h * std::clamp(a, 0.0f, 1.0f));
            if (c > 0) {
                scene.depth_masks.push_back(mask(far, w, y + c, y - c));
            }
            a -= 0.2f;
        }
    }

    // decomp2: fight_bell_draw_models: the stand, the bell swinging on it, the hammer. Turned as the world
    // is in the fight's camera, but placed in front of it
    Mtx stand = fight.camera;
    stand.m[0][3] = bell.pos.x;
    stand.m[1][3] = bell.pos.y;
    stand.m[2][3] = bell.pos.z;
    rotate_y(stand, 0x8000);
    add_model(scene, models[0], stand, Sort::translucent).fog = false;
    Mtx swing = stand;
    rotate_y(swing, static_cast<Angle>(static_cast<int>(bell.rot.y)));
    rotate_x(swing, static_cast<Angle>(static_cast<int>(bell.rot.x)));
    rotate_z(swing, static_cast<Angle>(static_cast<int>(bell.rot.z)));
    add_model(scene, models[1], swing, Sort::translucent).fog = false;
    Mtx hammer = stand;
    const float lift = std::sin((16384 + bell.hammer_angle) * 3.14159265f / 32768);
    translate(hammer, {25 + bell.hammer_pos.x, bell.hammer_pos.y, bell.hammer_pos.z + -16 * (lift - 1)});
    rotate_y(hammer, static_cast<Angle>(static_cast<int>(-bell.hammer_angle)));
    add_model(scene, models[2], hammer, Sort::translucent).fog = false;
    return true;
}
