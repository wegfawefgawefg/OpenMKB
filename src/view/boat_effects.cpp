// Monkey Boat's effects (boat_effect.c): a fired thing's burst, the submarine's cover and parts while the
// power-up lasts, and the new item's icon over its boat
#include "view/boat_view.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "view/ball.hpp"
#include "view/draw.hpp"

#include <algorithm>
#include <cmath>

static constexpr int half_second = 30; // 0.5 * lbl_80198B34
static constexpr int icon_steps = 60;  // lbl_80198B38

// decomp2: fn_14_1895C, fn_14_18E48, fn_14_18A94, fn_14_190C8, fn_14_1930C: once a world step
void step_boat_effects(BoatView& view, const World& world) {
    const BoatRace& race = world.boat;
    if (view.effects_started != race.started) {
        view.effects_started = race.started;
        view.bursts = {};
        view.powers = {};
    }
    for (BoatBurst& burst : view.bursts) {
        burst.steps = burst.steps > 0 ? static_cast<std::uint8_t>(burst.steps - 1) : 0;
    }
    // a burst where a fired thing ends, but not where a whirlpool starts instead (fn_14_16B90)
    float whirl_x = 1e30f, whirl_z = 1e30f;
    for (int c = 0; c < std::min<int>(world.cue_count, static_cast<int>(world.cues.size())); ++c) {
        const Cue& cue = world.cues[static_cast<std::size_t>(c)];
        if (cue.kind != CueKind::boat) {
            continue;
        }
        if (cue.value == boat_cue_whirl) {
            whirl_x = cue.pos.x, whirl_z = cue.pos.z;
        }
        if (cue.value == boat_cue_burst && !(cue.pos.x == whirl_x && cue.pos.z == whirl_z)) {
            BoatBurst* slot = &view.bursts[0];
            for (BoatBurst& burst : view.bursts) {
                if (burst.steps < slot->steps) {
                    slot = &burst;
                }
            }
            *slot = {cue.pos, boat_burst_steps};
        }
        if (cue.value == boat_cue_box && cue.player < max_players) {
            BoatPower& power = view.powers[cue.player];
            power.icon_steps = icon_steps;
            const Boater& b = race.boaters[cue.player];
            power.icon_item = BoatItem::none;
            for (int i = 2; i >= 0 && power.icon_item == BoatItem::none; --i) {
                power.icon_item = b.held[static_cast<std::size_t>(i)];
            }
        }
    }
    for (int i = 0; i < max_players; ++i) {
        BoatPower& power = view.powers[static_cast<std::size_t>(i)];
        const Boater& b = race.boaters[static_cast<std::size_t>(i)];
        power.icon_steps = power.icon_steps > 0 ? static_cast<std::int16_t>(power.icon_steps - 1) : 0;
        power.last_grow = power.grow;
        power.last_screw = power.screw;
        if (b.power_steps == 0) {
            power.grow = 0;
            power.screw_speed = {};
            continue;
        }
        const float rate = 1.0f / half_second;
        power.grow = b.power_steps <= half_second ? std::max(power.grow - rate, 0.0f)
                                                  : std::min(power.grow + rate, 1.0f);
        // a screw spins with its side's stroke (the computer's always), and runs down after; the left one
        // one way, the right the other
        const bool one_side = (b.ape_motion == 1 || b.ape_motion == 2) && b.ape_timer > 40;
        for (int side = 0; side < 2; ++side) {
            std::int16_t& speed = power.screw_speed[static_cast<std::size_t>(side)];
            const bool rowing = b.cpu || one_side || b.ape_motion == side + 1;
            if (rowing) {
                speed = static_cast<std::int16_t>(4096.0 * (b.ape_speed * (side == 0 ? 1.0 : -1.0)));
            } else if (speed != 0) {
                speed = static_cast<std::int16_t>(0.97 * speed);
            }
            std::int16_t& screw = power.screw[static_cast<std::size_t>(side)];
            screw = static_cast<std::int16_t>(screw + speed);
        }
    }
}

static Angle between(Angle from, Angle to, float part) {
    return static_cast<Angle>(from + static_cast<int>(static_cast<std::int16_t>(to - from) * part));
}

// the boat's place and turn, between two steps
static Mtx boat_place(const World& last, const World& world, int i, float part) {
    const bool same = last.screen == Screen::boat && last.boat.started == world.boat.started;
    const Boater& b = world.boat.boaters[static_cast<std::size_t>(i)];
    const Boater& lb = same ? last.boat.boaters[static_cast<std::size_t>(i)] : b;
    const Ball& ball = world.balls[static_cast<std::size_t>(i)];
    const Ball& lball = same ? last.balls[static_cast<std::size_t>(i)] : ball;
    Mtx m = translation(lball.pos + (ball.pos - lball.pos) * part);
    rotate_y(m, between(lb.rot_y, b.rot_y, part));
    rotate_x(m, between(lb.rot_x, b.rot_x, part));
    rotate_z(m, between(lb.rot_z, b.rot_z, part));
    return m;
}

// decomp2: fn_14_191A0, fn_14_19520: a part grows out of the boat's middle to its place
static void draw_part(ModelId model, const Mtx& place, Angle rot_y, Vec3 at, Vec3 from, float grow, Angle spin,
                      Scene& scene) {
    if (model < 0 || grow <= 0) {
        return;
    }
    Mtx turn = identity();
    rotate_y(turn, rot_y);
    const Vec3 out = transform_vector(turn, from * (1 - grow));
    Mtx m = multiply(translation(out), place);
    m = multiply(m, translation(at));
    rotate_z(m, spin);
    scale(m, {grow, grow, grow});
    add_model(scene, model, m, Sort::none);
}

void draw_boat_effects(const BoatView& view, const Ball2Models& balls, const World& last, const World& world,
                       int player, int screens, float part, Scene& scene) {
    const Mtx to_world = inverse(scene.camera);
    // decomp2: fn_14_189B4: the burst's pictures, square to the camera, a column 5.5 tall
    for (const BoatBurst& burst : view.bursts) {
        const int frame = boat_burst_steps - burst.steps;
        if (burst.steps == 0 || view.bombs[frame] < 0) {
            continue;
        }
        Mtx m = translation(transform_point(scene.camera, burst.pos));
        m = multiply(m, translation({0, -0.5f, 1}));
        scale(m, {1, 5.5f, 1});
        add_model(scene, view.bombs[frame], multiply(to_world, m), Sort::all);
    }
    for (int i = 0; i < max_players; ++i) {
        const BoatPower& power = view.powers[static_cast<std::size_t>(i)];
        const Boater& b = world.boat.boaters[static_cast<std::size_t>(i)];
        const Ball& ball = world.balls[static_cast<std::size_t>(i)];
        if (b.out || !ball.used) {
            continue;
        }
        // decomp2: fn_14_18FB0: the new item over the boat, in its own player's view, blinking
        if (i == player && power.icon_steps > 2 && !(power.icon_steps & 8) && power.icon_item != BoatItem::none) {
            const ModelId icon = view.item_icons[static_cast<int>(power.icon_item) - 1];
            const Ball& lball = last.screen == Screen::boat ? last.balls[static_cast<std::size_t>(i)] : ball;
            Vec3 at = lball.pos + (ball.pos - lball.pos) * part;
            at.y = std::max(at.y + 0.25f + 0.5f * b.scale, b.water_y); // the ball's radius is half the boat's size
            if (icon >= 0) {
                Mtx m = translation(transform_point(scene.camera, at));
                scale(m, {0.7f, 0.7f, 0.7f});
                add_model(scene, icon, multiply(to_world, m), Sort::all);
            }
        }
        const float grow = power.last_grow + (power.grow - power.last_grow) * part;
        if (b.power_steps == 0 || grow <= 0) {
            continue;
        }
        const Mtx place = boat_place(last, world, i, part);
        const bool same = last.screen == Screen::boat && last.boat.started == world.boat.started;
        const Boater& lb = same ? last.boat.boaters[static_cast<std::size_t>(i)] : b;
        const float size = lb.scale + (b.scale - lb.scale) * part;
        // decomp2: fn_14_18B50: the clear half swings shut over the monkey (0x8000 in half a second)
        BallLook lid;
        lid.place = place;
        rotate_x(lid.place, static_cast<Angle>(static_cast<int>(grow * 32767) - 0x4000));
        lid.size = size;
        draw_ball2_half(balls, lid, boat_ball_kind(screens), false, scene);
        // decomp2: the spawns in boat_ball.c's item 3: the scope, two engines and their screws
        const Angle rot_y = between(lb.rot_y, b.rot_y, part);
        draw_part(view.sub_scope, place, rot_y, {0, 0, 0}, {0, 1, 0}, grow, 0, scene);
        for (int side = 0; side < 2; ++side) {
            const float x = side == 0 ? -1.0f : 1.0f;
            const Vec3 at = {0.35f * x, -0.3f, 0.5f};
            const Vec3 from = {0.5f * x, 0, 0};
            draw_part(view.sub_engine, place, rot_y, at, from, grow, 0, scene);
            const std::size_t s = static_cast<std::size_t>(side);
            const Angle spin = between(power.last_screw[s], power.screw[s], part);
            draw_part(view.sub_screw, place, rot_y, at, from, grow, spin, scene);
        }
    }
}
