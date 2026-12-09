// Monkey Boat's spray: the oars' splashes, the spray off both sides of a boat coming down into the water,
// and the water thrown up while the whale lifts a boat. View only, from the world each step.
// decomp2: boat_particle.c, boat_ball.c fn_14_DADC, fn_14_DD70, boat_effect.c's water column
#include "view/boat_view.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "view/apes.hpp"
#include "view/draw.hpp"

#include <algorithm>
#include <cmath>

static constexpr float boat_radius = 0.86f; // the racing ball's (boat_ball.cpp)
static constexpr float gravity = -0.012495f;
static constexpr int column_steps = 18; // 0.3 s
enum : std::int8_t { splash_model = 0, wave_model = 1 };

// decomp2: BoatParticleReq, as fn_14_2190C fills it in
struct SprayAsk {
    Vec3 pos, vel;
    float speed = 1, drag = 1, size = 1, spread = 0;
    int life = 30, count = 1;
    std::int8_t model = splash_model;
};

// the original's rand() & 0x7FFF
static int any(std::uint32_t& seed) {
    return static_cast<int>(roll(seed) * 32768) & 0x7FFF;
}

// decomp2: fn_14_215F8: each in a direction turned from the last (its matrix is kept between them)
static void spray(BoatView& view, const SprayAsk& ask) {
    if (ask.life <= 0) {
        return;
    }
    Mtx turn = identity();
    Vec3 dir = {1, 0, 0};
    int made = 0;
    for (BoatSpray& one : view.sprays) {
        if (made >= ask.count) {
            return;
        }
        if (one.model >= 0) {
            continue;
        }
        made += 1;
        one = {};
        one.model = ask.model;
        one.steps = static_cast<std::int16_t>(ask.life);
        one.fade = static_cast<std::int16_t>(ask.life);
        one.accel = {0, gravity, 0};
        one.drag = ask.drag;
        one.size = ask.size;
        one.turn = static_cast<Angle>(any(view.seed) * 2);
        rotate_y(turn, static_cast<Angle>(any(view.seed) * 2));
        rotate_x(turn, static_cast<Angle>(any(view.seed) * 2));
        dir = transform_vector(turn, dir);
        const float out = ask.spread * (static_cast<float>(any(view.seed)) / 32767);
        one.pos = one.last_pos = ask.pos + dir * out;
        const float fast = ask.speed * (static_cast<float>(any(view.seed)) / 32767);
        one.vel = ask.vel + dir * fast;
    }
}

// decomp2: fn_14_211EC: drag, then the pull; the last 30 steps fade
static void move_sprays(BoatView& view) {
    for (BoatSpray& one : view.sprays) {
        if (one.model < 0) {
            continue;
        }
        one.last_pos = one.pos;
        one.last_alpha = one.alpha;
        one.steps -= 1;
        if (one.steps <= 0) {
            one.model = -1;
            continue;
        }
        one.vel = one.vel * one.drag + one.accel;
        one.pos = one.pos + one.vel;
        one.alpha = one.steps < 30 ? 0.1f + 0.03f * one.steps : 1.0f;
    }
}

// decomp2: fn_14_DADC: where an oar's blade dips, spray
static void oar_splash(BoatView& view, const BallApes& apes, const World& world, int i) {
    const Boater& boater = world.boat.boaters[static_cast<std::size_t>(i)];
    const Ball& ball = world.balls[static_cast<std::size_t>(i)];
    Mtx place;
    if ((boater.oar_l == 0 && boater.oar_r == 0) || !boat_splash_place(apes, world, i, place)) {
        return;
    }
    translate(place, {0, boater.oar_l > boater.oar_r ? 0.9f : -0.9f, 0});
    Vec3 pos = {place.m[0][3], place.m[1][3], place.m[2][3]};
    if (pos.y > boater.water_y) {
        return;
    }
    pos.y = 0.1f + boater.water_y;
    const float k = 0.6849315f * (std::min(boater.ape_speed, 2.81f) - 1.35f);
    SprayAsk ask;
    ask.pos = pos;
    ask.vel = {0.5f * ball.vel.x, 0.1f + 0.1f * k, 0.5f * ball.vel.z};
    ask.speed = 0.03f + 0.04f * k;
    ask.drag = 0.95f;
    ask.size = 0.7f;
    ask.spread = 0.17f;
    ask.life = static_cast<int>(13.0f + 8.0f * k);
    spray(view, ask);
}

// decomp2: fn_14_DD70: a boat coming down into the water throws spray off both sides
static void side_spray(BoatView& view, const World& world, int i) {
    const Boater& boater = world.boat.boaters[static_cast<std::size_t>(i)];
    const Ball& ball = world.balls[static_cast<std::size_t>(i)];
    const float half = boat_radius * boater.scale;
    const float depth = boater.water_y - ball.pos.y;
    if (depth <= 0.1f || depth >= 1.5f * half || ball.vel.y >= -0.005f) {
        return;
    }
    float len = 0.25f * ball.vel.x * ball.vel.x + ball.vel.y * ball.vel.y + 0.25f * ball.vel.z * ball.vel.z;
    if (len < 0.0025000002f) {
        return;
    }
    len = std::sqrt(len);
    const float k = 4.347826f * std::min(len, 0.23f);
    Mtx turn = identity();
    rotate_y(turn, boater.rot_y);
    const Vec3 side = transform_vector(turn, {half, 0, 0});
    SprayAsk ask;
    ask.model = wave_model;
    ask.speed = 0.15f * k;
    ask.drag = 0.95f;
    ask.size = 0.7f;
    ask.spread = 0.2f;
    ask.life = static_cast<int>(13.0f + 8.0f * k);
    for (const float way : {1.0f, -1.0f}) {
        ask.pos = ball.pos + side * way;
        ask.vel = {0.3f * ball.vel.x + 0.2f * side.x * way, 0.1f + 0.1f * k, 0.3f * ball.vel.z + 0.2f * side.z * way};
        spray(view, ask);
    }
}

// decomp2: boat_ball.c's whale hit (kind 2): a water column and spray every few steps while it lifts the boat
static void whale_water(BoatView& view, const World& world, int i) {
    const Boater& boater = world.boat.boaters[static_cast<std::size_t>(i)];
    const Ball& ball = world.balls[static_cast<std::size_t>(i)];
    if (boater.hit_by != BoatItem::whale || boater.hit_steps == 0 || boater.spin_angle >= 0x20000) {
        return;
    }
    if ((world.tick & 3) == static_cast<std::uint32_t>(i & 3)) {
        for (BoatColumn& column : view.columns) {
            if (column.steps == 0) {
                column.pos = {0.2f + ball.pos.x - 0.4f * roll(view.seed), boater.water_y,
                              0.2f + ball.pos.z - 0.4f * roll(view.seed)};
                column.height = ball.pos.y - boater.water_y;
                column.steps = column_steps;
                break;
            }
        }
    }
    if ((world.tick & 1) == static_cast<std::uint32_t>(i & 1)) {
        SprayAsk ask;
        ask.pos = ball.pos;
        ask.speed = 0.2f;
        ask.drag = 0.95f;
        ask.size = 1.5f;
        ask.spread = 0.3f;
        ask.life = 20;
        ask.count = 2;
        spray(view, ask);
    }
}

// decomp2: boat_wave.c's stage 0x8C spray: Water Dragon Route's two falls throw spray, each spot every fourth
// step while a camera is within 100 of it
static void fall_spray(BoatView& view, const World& world) {
    static const Vec3 spots[] = {{67.7f, -57.35f, -210.3f}, {64.9f, -57.65f, -212.9f}, {62.1f, -57.85f, -215.5f},
                                 {5.2f, -88.15f, -304.2f},  {4.9f, -89.35f, -308.4f},  {4.6f, -90.45f, -312.6f}};
    for (int i = 0; i < 6; ++i) {
        if ((i & 3) != static_cast<int>(world.tick & 3)) {
            continue;
        }
        const Vec3 spot = spots[i];
        bool seen = false;
        for (std::size_t p = 0; p < world.players.size() && !seen; ++p) {
            const Vec3 d = world.players[p].camera.eye - spot;
            seen = world.balls[p].used && d.x * d.x + d.y * d.y + d.z * d.z <= 10000.0f;
        }
        if (!seen) {
            continue;
        }
        SprayAsk ask;
        ask.pos = spot;
        ask.vel = {-0.06f, 0.225f, 0.03f};
        ask.speed = 0.152f;
        ask.drag = 0.95f;
        ask.size = 1.6f;
        ask.spread = 1.4399999f;
        ask.life = 30;
        ask.model = wave_model;
        spray(view, ask);
    }
}

void step_boat_sprays(BoatView& view, const BallApes& apes, const World& world) {
    move_sprays(view);
    for (BoatColumn& column : view.columns) {
        if (column.steps > 0) {
            column.steps -= 1;
        }
    }
    if (world.boat.started == 0) {
        return;
    }
    if (world.boat.course == 2) {
        fall_spray(view, world);
    }
    for (int i = 0; i < max_players; ++i) {
        const Boater& boater = world.boat.boaters[static_cast<std::size_t>(i)];
        if (!world.balls[static_cast<std::size_t>(i)].used || boater.out) {
            continue;
        }
        whale_water(view, world, i);
        side_spray(view, world, i);
        oar_splash(view, apes, world, i);
    }
}

void draw_boat_sprays(const BoatView& view, float part, Scene& scene) {
    const Mtx to_world = inverse(scene.camera);
    // decomp2: fn_14_21470: between 1.4 and 100 in front, flat and facing the camera, writing no depth
    for (const BoatSpray& one : view.sprays) {
        if (one.model < 0 || view.spray_models[one.model] < 0) {
            continue;
        }
        const float alpha = one.last_alpha + (one.alpha - one.last_alpha) * part;
        if (alpha <= 0) {
            continue;
        }
        const Vec3 at = transform_point(scene.camera, one.last_pos + (one.pos - one.last_pos) * part);
        if (at.z < -100 || at.z > -1.4f) {
            continue;
        }
        Mtx m = translation(at);
        rotate_z(m, one.turn);
        scale(m, {one.size, one.size, 0});
        ModelDraw& draw = add_model(scene, view.spray_models[one.model], multiply(to_world, m), Sort::all);
        draw.depth_write = false;
        draw.colour = {1, 1, 1, alpha};
    }
    // decomp2: boat_effect.c fn_14_18C90, fn_14_18D60: the column turned to the camera
    const Vec3 back = transform_vector(to_world, {0, 0, 1});
    const Angle yaw = static_cast<Angle>(static_cast<int>(std::atan2(back.x, back.z) * 10430.378f));
    for (const BoatColumn& column : view.columns) {
        if (column.steps == 0 || view.column < 0) {
            continue;
        }
        const float t = (static_cast<float>(column.steps) - part) / column_steps;
        const float grow = sine(static_cast<Angle>(static_cast<int>(16384.0f + 16384.0f * t)));
        const float fade = sine(static_cast<Angle>(static_cast<int>(32768.0f * t)));
        Mtx m = translation(column.pos);
        rotate_y(m, yaw);
        scale(m, {1, column.height * grow, 1});
        ModelDraw& draw = add_model(scene, view.column, m, Sort::all);
        draw.colour = {1, 1, 1, std::max(fade, 0.0f)};
    }
}
