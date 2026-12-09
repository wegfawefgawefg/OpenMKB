// Who flies when. A round is flown in heats: everyone who hasn't yet, or with World::turns just the
// next one. Who is down stays where they lie while the rest fly.
#include "world/target.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "stage/stage.hpp"
#include "world/step.hpp"

#include <algorithm>
#include <cstring>

static constexpr int down_steps = 60;  // after the last one is down the points are added up
static constexpr int shown_steps = 240; // before another heat, how they did is seen
static constexpr int skip_steps = 120;  // A goes on
static constexpr int sunk_steps = 181;  // FALL OUT is always seen

int watched_flier(const World& world, int player) {
    const auto& fliers = world.target.fliers;
    const Flier& own = fliers[player];
    const bool over = world.target.phase >= TargetPhase::over;
    if (over ? own.in : own.flies && own.done_steps < 150) {
        return player;
    }
    // the next one along who is up, or was a moment ago
    for (int i = 1; i < max_players && !over; ++i) {
        const int other = (player + i) % max_players;
        if (fliers[other].flies && fliers[other].done_steps < 90) {
            return other;
        }
    }
    // or just the next one
    for (int i = 0; i < max_players; ++i) {
        const int other = (player + i) % max_players;
        if (over ? fliers[other].in : fliers[other].flies) {
            return other;
        }
    }
    return player;
}

int lone_flier(const World& world) {
    int here = 0, flying = 0, lone = -1;
    for (int i = 0; i < max_players; ++i) {
        here += plays(world.players[i]);
        if (world.target.fliers[i].flies) {
            flying += 1;
            lone = i;
        }
    }
    return here > 1 && flying == 1 ? lone : -1;
}

// side by side at the top of the ramp
static Vec3 start_place(const Stage& stage, int place, int count) {
    const float x = (static_cast<float>(place) - static_cast<float>(count - 1) / 2) * 1.2f;
    Mtx m = translation(stage.start);
    rotate_y(m, stage.start_rot.y);
    Vec3 pos = transform_point(m, {x, 0, 0});
    // it drops in
    pos.y = static_cast<float>(pos.y + ball_gravity * 24.0 * 24.0 * 0.5);
    return pos;
}

// game 2's wait on the plate behind the gates
static Vec3 start_place2(const Stage& stage, int place, int count) {
    Vec3 pos = start_place(stage, place, count);
    pos.y = gate_plate(0).y + 0.5f;
    return pos;
}

static void take_out(World& world, int index) {
    world.target.fliers[index].in = 0;
    world.target.fliers[index].flies = 0;
    world.balls[index] = {};
}

// a new round for them
static void reset_flier(World& world, int index) {
    Flier& flier = world.target.fliers[index];
    const std::int32_t score = flier.score + flier.uncounted;
    const TargetPower held = flier.held;
    std::memset(static_cast<void*>(&flier), 0, sizeof flier);
    flier.score = score;
    flier.held = held;

    Player& player = world.players[index];
    player.phase = PlayerPhase::waiting;
    player.tilt_x = 0;
    player.tilt_z = 0;
}

static void place_flier(World& world, const Stage& stage, int index, int place, int count) {
    reset_flier(world, index);
    Flier& flier = world.target.fliers[index];
    flier.in = 1;
    flier.flies = 1;
    Ball& ball = world.balls[index];
    ball = {};
    ball.used = 1;
    ball.player = static_cast<std::uint8_t>(index);
    ball.state = BallState::play;
    ball.pos = world.target.game == Game::two ? start_place2(stage, place, count) : start_place(stage, place, count);
    ball.prev_pos = ball.pos;
    ball.transform = translation(ball.pos);
    rotate_y(ball.transform, stage.start_rot.y - 0x4000);
    ball.prev_transform = ball.transform;
    ball.rot = to_angles(ball.transform);
    ball.spin = {0, 0, 0, 1};
    Mtx facing = identity();
    rotate_y(facing, stage.start_rot.y - 0x4000);
    ball.monkey = to_quat(facing);
    start_camera(world.players[index].camera, stage, ball.pos);
}

// decomp: pilot_new_wind
static void new_wind(World& world) {
    Target& target = world.target;
    const int angle = to_int(random_part(world) * 65535.0);
    // decomp2: pilot2_new_wind is gentler
    target.wind_strength = target.game == Game::two
                               ? static_cast<float>((1.0 / 60.0) + (3.0 / 60.0) * random_part(world))
                               : static_cast<float>((1.0 / 30.0) + 0.10833333333333334 * random_part(world));
    Mtx turn = identity();
    rotate_y(turn, angle);
    target.wind = transform_vector(turn, {0, 0, -1}) * target.wind_strength;
}

// who goes next, in the order of their numbers every round. decomp: get_next_player
static std::array<bool, max_players> pick_heat(const World& world) {
    std::array<bool, max_players> picked = {};
    for (int i = 0; i < max_players; ++i) {
        picked[i] = plays(world.players[i]) && !world.target.fliers[i].flown;
        if (picked[i] && world.turns) {
            break;
        }
    }
    return picked;
}

static void place_heat(World& world, const Stage& stage) {
    const std::array<bool, max_players> picked = pick_heat(world);
    const auto count = static_cast<int>(std::count(picked.begin(), picked.end(), true));
    int place = 0;
    world.target.gate_steps = 0;
    for (int i = 0; i < max_players; ++i) {
        Flier& flier = world.target.fliers[i];
        if (picked[i]) {
            place_flier(world, stage, i, place++, count);
        } else if (flier.flies && !flier.flown) {
            take_out(world, i);
        }
        flier.flies = picked[i];
    }
}

void start_first_heat(World& world, const Stage& stage) {
    world.balls = {};
    for (int i = 0; i < max_players; ++i) {
        reset_flier(world, i);
    }
    place_heat(world, stage);
    new_wind(world);
    place_bananas(world, stage);
}

bool start_next_heat(World& world, const Stage& stage) {
    const std::array<bool, max_players> picked = pick_heat(world);
    if (std::count(picked.begin(), picked.end(), true) == 0) {
        return false;
    }
    // who never left the ramp is in the way
    for (int i = 0; i < max_players; ++i) {
        const Flier& flier = world.target.fliers[i];
        if (flier.in && flier.state == FlierState::missed && !flier.opened) {
            take_out(world, i);
        }
    }
    place_heat(world, stage);
    // the sky as the others had it. decomp: pilot_turn_start
    new_wind(world);
    place_bananas(world, stage);
    place_prize(world);
    if (const int lone = lone_flier(world); lone >= 0) {
        add_target_cue(world, TargetCue::turn, lone);
    }
    return true;
}

bool heat_is_over(const World& world) {
    const std::array<bool, max_players> picked = pick_heat(world);
    const bool last = std::count(picked.begin(), picked.end(), true) == 0;
    bool skip = false;
    for (int i = 0; i < max_players; ++i) {
        const Player& player = world.players[i];
        skip |= world.target.fliers[i].flies &&
                (player.input.held & ~player.last_input.held & button_a) != 0;
    }
    for (const Flier& flier : world.target.fliers) {
        if (!flier.in) {
            continue;
        }
        const int wait = flier.sunk ? sunk_steps
                         : last     ? down_steps
                         : skip     ? skip_steps
                                    : shown_steps;
        // what was knocked rolls again
        const bool rolls = flier.state == FlierState::roll && !flier.sunk;
        if (flier.done_steps < wait || rolls) {
            return false;
        }
    }
    return true;
}

bool follow_party(World& world, const Stage& stage) {
    const std::array<bool, max_players> picked = pick_heat(world);
    bool changed = false;
    bool flying = false;
    for (int i = 0; i < max_players; ++i) {
        if (!plays(world.players[i])) {
            take_out(world, i);
        }
        changed |= picked[i] != (world.target.fliers[i].flies != 0);
        flying |= world.target.fliers[i].flies != 0;
    }
    switch (world.target.phase) {
    case TargetPhase::start:
    case TargetPhase::wheel:
    case TargetPhase::prize:
        if (changed) {
            place_heat(world, stage);
        }
        break;
    case TargetPhase::turn:
        return changed;
    case TargetPhase::ask:
    case TargetPhase::ready:
        return !flying;
    case TargetPhase::play:
    case TargetPhase::over:
    case TargetPhase::results:
        break;
    }
    return false;
}
