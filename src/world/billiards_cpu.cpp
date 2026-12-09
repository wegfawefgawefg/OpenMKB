// The computer at the pool table: it picks a pot with the smallest cut, tries it on a copy of the
// table, misses by its level, and works the same controls a player does. decomp: mini_billiards_7.c
#include "world/billiards.hpp"

#include "math/trig.hpp"
#include "world/step.hpp"
#include "world/target.hpp"

#include <algorithm>

// decomp: bil_cpu_pad, bilCpuLevel * 4
static int cpu_level(const World& world) {
    return std::min(world.billiards_rules.level * 4, 15);
}

static Vec3 flat_unit(Vec3 v) {
    v.y = 0;
    normalize(v);
    return v;
}

static bool on_table(Vec3 p) {
    return p.x > -rail_x && p.x < rail_x && p.z > -rail_z && p.z < rail_z;
}

// the path a to b passes this clear of every ball but these two
static bool path_clear(const Billiards& billiards, Vec3 a, Vec3 b, int skip1, int skip2) {
    for (int i = 0; i < table_balls; ++i) {
        const TableBall& ball = billiards.balls[i];
        if (i == skip1 || i == skip2 || ball.state != 1) {
            continue;
        }
        if (segment_distance(a.x, a.z, b.x, b.z, ball.pos.x, ball.pos.z) < 1.000003) {
            return false;
        }
    }
    return true;
}

// the shot run ahead on a copy: false if the cue ball goes down. decomp: bil_cpu_plan_shot
static bool tries_out(const Billiards& billiards, int cue, Angle aim, float power, bool power_shot, int frames) {
    std::array<TableBall, table_balls> balls = billiards.balls;
    shoot_cue_ball(balls[cue], aim, power, power_shot, 0, 0);
    for (int i = 0; i < frames; ++i) {
        TableEvents events;
        table_step(balls, events);
        if (balls[cue].state != 1) {
            return false;
        }
    }
    return true;
}

struct Pot {
    float cut_cos;
    Angle aim;
    float power;
    std::uint8_t power_shot;
};

// a straight pot of the ball to hit into each pocket, the smallest cut first
static bool find_pot(const World& world, int cue, Pot& best) {
    const Billiards& billiards = world.billiards;
    const Vec3 c = billiards.balls[cue].pos;
    const Vec3 t = billiards.balls[billiards.target].pos;
    const int level = cpu_level(world);
    std::array<Pot, 6> pots{};
    int count = 0;
    for (const Pocket& pocket : pockets) {
        const Vec3 u = flat_unit(pocket.pos - t);
        const Vec3 at = {t.x - u.x, t.y, t.z - u.z}; // the cue ball's center as they touch
        const Vec3 v = flat_unit(at - c);
        const float cut = dot(v, u);
        // over 80 degrees, or into the pocket over 75 from its own way in
        if (cut < 0.17364818f || -(u.x * pocket.dir_x + u.z * pocket.dir_z) < 0.25881904f || !on_table(at)) {
            continue;
        }
        if (!path_clear(billiards, c, at, cue, billiards.target) ||
            !path_clear(billiards, t, pocket.pos, cue, billiards.target)) {
            continue;
        }
        const float far = length(at - c) + length(pocket.pos - t);
        const float k = cut > 0.98480775f ? 0.005f : cut > 0.8660254f ? 0.00667f : cut > 0.70710677f ? 0.01f
                        : cut > 0.5f ? 0.0133f : cut > 0.34202015f ? 0.025f : 0.1f;
        Pot pot = {cut, arc_tangent(at.z - c.z, at.x - c.x), 0.4f + k * far, 0};
        if (pot.power >= 1.0f) {
            pot.power = 1.0f;
            pot.power_shot = 1;
        }
        pots[static_cast<std::size_t>(count++)] = pot;
    }
    // straightest first (an insertion sort: there are six pockets at most)
    for (int i = 1; i < count; ++i) {
        const Pot pot = pots[static_cast<std::size_t>(i)];
        int j = i;
        for (; j > 0; --j) {
            const Pot& before = pots[static_cast<std::size_t>(j - 1)];
            if (before.cut_cos > pot.cut_cos || (before.cut_cos == pot.cut_cos && before.aim <= pot.aim)) {
                break;
            }
            pots[static_cast<std::size_t>(j)] = before;
        }
        pots[static_cast<std::size_t>(j)] = pot;
    }
    for (int i = 0; i < count; ++i) {
        const Pot& pot = pots[static_cast<std::size_t>(i)];
        int frames = pot.cut_cos > 0.98480775f ? 21 : pot.cut_cos > 0.8660254f ? 45 : pot.cut_cos > 0.34202015f ? 180 : 360;
        if (level < 11) {
            frames /= 2;
        }
        if (tries_out(billiards, cue, pot.aim, pot.power, pot.power_shot != 0, frames)) {
            best = pot;
            return true;
        }
    }
    return false;
}

// ball in hand: behind the ball to hit on the line from a pocket. decomp: bil_cpu_place_cue_ball
static Vec3 hand_spot(const World& world, int cue) {
    const Billiards& billiards = world.billiards;
    const Vec3 t = billiards.balls[billiards.target].pos;
    Vec3 best = billiards.balls[cue].pos;
    float best_score = -2;
    for (const Pocket& pocket : pockets) {
        const Vec3 u = flat_unit(pocket.pos - t);
        for (float back = 5; back >= 1.5f; back -= 1) {
            const Vec3 spot = {t.x - u.x * back, 0.5f, t.z - u.z * back};
            if (!on_table(spot) || !path_clear(billiards, spot, t, cue, billiards.target) ||
                !path_clear(billiards, t, pocket.pos, cue, billiards.target)) {
                continue;
            }
            bool clear = true;
            for (int i = 0; i < table_balls; ++i) {
                const TableBall& ball = billiards.balls[i];
                clear = clear && (i == cue || ball.state != 1 || sum_of_squares(ball.pos.x - spot.x, ball.pos.z - spot.z) > 1.1f);
            }
            const Vec3 middle = flat_unit(Vec3{0, 0, 0} - spot);
            const float score = dot(middle, u);
            if (clear && score > best_score) {
                best_score = score;
                best = spot;
            }
            break;
        }
    }
    return best;
}

void plan_computer_shot(World& world, int who) {
    Billiards& billiards = world.billiards;
    Shooter& shooter = billiards.shooters[who];
    if (shooter.cpu_ready || shooter.state == CueState::stroke || shooter.state == CueState::ready) {
        return;
    }
    shooter.cpu_ready = 1;
    const int cue = cue_ball_of(billiards, who);
    const int level = cpu_level(world);
    if (shooter.state == CueState::place) {
        shooter.cpu_spot = billiards.breaking ? Vec3{head_string_x, 0.5f, (random_part(world) * 2 - 1) * 9.0f}
                                              : hand_spot(world, cue);
        return;
    }
    const TableBall& target = billiards.balls[billiards.target];
    const TableBall& ball = billiards.balls[cue];
    Pot pot;
    if (billiards.breaking) {
        pot = {1, arc_tangent(target.pos.z - ball.pos.z, target.pos.x - ball.pos.x), 1.0222223f, 1};
    } else if (!find_pot(world, cue, pot)) {
        pot = {0, arc_tangent(target.pos.z - ball.pos.z, target.pos.x - ball.pos.x), 1.0f, 0};
    }
    // how far off it is. decomp: bil_cpu_plan_shot
    const int spread = (16 - level) * 8;
    const int off = std::clamp(to_int((random_part(world) * 2 - 1) * static_cast<float>(spread)), -64, 64);
    shooter.cpu_aim = static_cast<Angle>(pot.aim + (level >= 15 ? 0 : off));
    shooter.cpu_power = pot.power;
    shooter.cpu_power_shot = pot.power_shot;
}

PadInput computer_pad(World& world, int who) {
    Billiards& billiards = world.billiards;
    Shooter& shooter = billiards.shooters[who];
    PadInput pad = {};
    const TableBall& ball = billiards.balls[cue_ball_of(billiards, who)];
    switch (shooter.state) {
    case CueState::place: {
        const float dx = shooter.cpu_spot.x - ball.pos.x, dz = shooter.cpu_spot.z - ball.pos.z;
        pad.stick_x = static_cast<std::int8_t>(std::clamp(to_int(dx * 60), -60, 60));
        pad.stick_y = static_cast<std::int8_t>(std::clamp(to_int(-dz * 60), -60, 60));
        if ((sum_of_squares(dx, dz) < 0.0625f && shooter.steps > 30) || shooter.steps > 600) {
            pad.stick_x = pad.stick_y = 0;
            pad.held = button_a;
        }
        break;
    }
    case CueState::aim:
    case CueState::top: {
        const auto left = static_cast<Angle>(shooter.cpu_aim - shooter.aim);
        const int turn = std::min(std::abs(static_cast<int>(left)) / 2 + 1, 600);
        if (std::abs(static_cast<int>(left)) <= turn) {
            shooter.aim = shooter.cpu_aim;
            if (shooter.steps > 45) {
                pad.held = button_a;
            }
        } else {
            shooter.aim = static_cast<Angle>(shooter.aim + (left > 0 ? turn : -turn));
        }
        break;
    }
    case CueState::call: // the pocket most in line. decomp2: bil_cpu_pad
        if (shooter.steps > 31) {
            pad.held = button_a;
        }
        break;
    case CueState::power: {
        // the gauge is stopped this near what it wants, a new reach each step (once only, the gauge's
        // steps could miss it for good). decomp: bil_cpu_pad
        const float near = 3e-06f + (0.05f + 0.00625f * static_cast<float>(16 - cpu_level(world))) * random_part(world);
        if (shooter.power_shot != shooter.cpu_power_shot && shooter.steps % 8 == 1) {
            pad.held = button_y;
        } else if (shooter.steps > 8 && std::abs(shooter.power - shooter.cpu_power) < near) {
            pad.held = button_a;
        }
        break;
    }
    default:
        break;
    }
    return pad;
}
