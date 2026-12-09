// A game of Monkey Target: its rounds. decomp: mini_pilot.c
#include "world/target.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "stage/game_data.hpp"
#include "world/commend_games.hpp"
#include "world/step.hpp"

#include <algorithm>
#include <cstring>

static constexpr int start_steps = 120;
static constexpr int call_steps = 75; // of those; then whose turn it is, after the round's number
static constexpr int turn_steps = 110;
static constexpr int ready_steps = 120;
static constexpr int ask_steps = 480; // nobody waits longer for an answer
static constexpr int ramp_steps = 60 * 60; // nobody waits longer for somebody to take off
static constexpr int count_steps = 180;
static constexpr int over_steps = 480;
static constexpr int results_steps = 720;

void add_target_cue(World& world, TargetCue cue, int player) {
    add_cue(world, CueKind::target, player, static_cast<int>(cue), world.balls[player].pos);
}

bool is_down(const Flier& flier) {
    return !flier.in || flier.done_steps > 0;
}

int power_times(const Flier& flier) {
    if (flier.score_items > 0) {
        return flier.score_items + 1; // decomp2: pilot2_score_landing
    }
    return flier.power == TargetPower::twice ? 2 : flier.power == TargetPower::thrice ? 3 : 1;
}

// decomp: pilot_compare_standings
int target_standings(const World& world, std::array<int, max_players>& order) {
    int count = 0;
    for (int i = 0; i < max_players; ++i) {
        if (plays(world.players[i])) {
            order[count++] = i;
        }
    }
    std::sort(order.begin(), order.begin() + count, [&](int a, int b) {
        const auto& fliers = world.target.fliers;
        return fliers[a].score != fliers[b].score ? fliers[a].score > fliers[b].score : a < b;
    });
    return count;
}

static bool pressed(const Player& player, int buttons) {
    return (player.input.held & ~player.last_input.held & buttons) != 0;
}

void start_target(World& world, int rounds) {
    std::memset(static_cast<void*>(&world.target), 0, sizeof world.target);
    world.screen = Screen::target;
    world.target.rounds = static_cast<std::uint8_t>(rounds);
    world.target.game = world.game;
    world.target.powers_on = world.game != Game::two; // game 2 has no roulette and no held items
    world.target.wheel_on = world.game != Game::two;
}

int target_round_count(Game game, int length) {
    return game == Game::two ? 3 * ((length + 1) % 3 + 1) : 5 * (length + 1);
}

// decomp2: pilot2_update_targets
static void step_gates(World& world) {
    Target& target = world.target;
    if (target.game != Game::two || target.gate_steps > gate_open_steps) {
        return;
    }
    if (target.gate_steps == 0) {
        add_target_cue(world, TargetCue::gate, 0);
    } else if (target.gate_steps == 150) {
        add_target_cue(world, TargetCue::gate_rise, 0);
    } else if (target.gate_steps == gate_open_steps) {
        add_target_cue(world, TargetCue::gate_open, 0);
    }
    target.gate_steps += 1;
}

static void go_to(Target& target, TargetPhase phase) {
    target.phase = phase;
    target.steps = 0;
}

// decomp: pilot_next_turn, pilot_load_stage, pilot_turn_start
static void start_round(World& world, const Stage& stage) {
    Target& target = world.target;
    world.started_game = world.game = target.game;
    world.started_stage = world.stage = stage.id;
    world.phase = StagePhase::play;
    world.ready_steps = 0;
    world.stage_time = 0;
    world.clock = clock_steps;
    world.groups = {};
    reset_groups(world, stage);
    step_groups(world, stage);

    start_first_heat(world, stage);
    target.prize = TargetPrize::nothing;
    go_to(target, TargetPhase::start);
    add_target_cue(world, TargetCue::round, 0);
}

static void next_round(World& world) {
    Target& target = world.target;
    if (target.round >= target.rounds) {
        for (Flier& flier : target.fliers) {
            flier.score += flier.uncounted;
            flier.uncounted = 0;
        }
        go_to(target, TargetPhase::results);
        add_target_cue(world, TargetCue::results, 0);
        ask_party_record(world);
        return;
    }
    target.stage = static_cast<std::uint8_t>(target.round % target_stages);
    target.round += 1;
    world.started_stage = 0;
}

static void ask(World& world) {
    go_to(world.target, TargetPhase::ask);
}

// decomp: pilot_show_prize
static void step_prize(World& world) {
    Target& target = world.target;
    if (target.steps == 20) {
        place_prize(world);
        add_target_cue(world, TargetCue::prize, 0);
    }
    const bool guide = target.prize == TargetPrize::guide;
    if ((guide && target.steps > 120) || target.steps > 540 ||
        (target.steps > 60 && anyone_pressed(world, button_a))) {
        ask(world);
    }
}

// everyone who holds something answers at once. decomp: pilot_use_item_prompt
static void step_ask(World& world) {
    Target& target = world.target;
    bool waiting = false;
    bool used = false;
    for (int i = 0; i < max_players; ++i) {
        Flier& flier = target.fliers[i];
        if (!flier.flies) {
            continue;
        }
        if (flier.held == TargetPower::none) {
            used |= flier.answer == 2;
            continue;
        }
        const Player& player = world.players[i];
        if (flier.answer == 0 && target.steps >= 30) {
            const bool pushes = player.input.stick_x < -30 || player.input.stick_x > 30;
            const bool pushed = player.last_input.stick_x < -30 || player.last_input.stick_x > 30;
            if ((pushes && !pushed) || pressed(player, button_left | button_right)) {
                flier.wants ^= 1;
            }
            if (pressed(player, button_a) && target.steps > 38) {
                flier.answer = flier.wants ? 2 : 1;
            }
            if (flier.answer == 2) {
                flier.power = flier.held;
                flier.held = TargetPower::none;
                if (flier.power == TargetPower::no_wind) {
                    target.wind = {}; // everyone's: it is one sky
                }
                add_target_cue(world, TargetCue::power, i);
                flier.state_steps = static_cast<std::uint16_t>(target.steps);
            }
        }
        waiting |= flier.answer == 0;
        used |= flier.answer == 2;
    }
    if (waiting && target.steps < ask_steps) {
        return;
    }
    // let the last one used be heard
    for (const Flier& flier : target.fliers) {
        if (used && flier.flies && flier.answer == 2 && target.steps < flier.state_steps + 115) {
            return;
        }
    }
    go_to(target, TargetPhase::ready);
    add_target_cue(world, TargetCue::ready, 0);
}

// a flier nobody is steering, still at the start once the countdown has run out: the stick forward
// down the ramp, the wings open once it falls, then straight on with no steering
static void fly_for_them(World& world, int index) {
    Player& player = world.players[index];
    const Ball& ball = world.balls[index];
    player.input = {};
    player.input.stick_y = 60;
    if (!ball.on_ground && ball.vel.y < -0.1388889f) {
        player.input.stick_y = 0;
        player.input.held = button_a;
    }
}

// what is done with A, and when a player is down. decomp: pilot_ramp, pilot_fly
static void step_player(World& world, int index) {
    Flier& flier = world.target.fliers[index];
    Player& player = world.players[index];
    Ball& ball = world.balls[index];
    flier.state_steps = static_cast<std::uint16_t>(std::min(flier.state_steps + 1, 0xFFFF));
    const bool a = pressed(player, button_a);
    const bool falling = !ball.on_ground && ball.vel.y < -0.1388889f && flier.sea_steps == 0;
    switch (flier.state) {
    case FlierState::ramp:
        if (a && flier.state_steps > 60 &&
            (!ball.on_ground || !(length(ball.vel) < 0.1388888888888889))) {
            open_wings(world, index);
        } else if (falling && flier.state_steps % 30 == 1) {
            add_target_cue(world, TargetCue::shout, index);
        } else if (flier.state_steps > ramp_steps) {
            flier.state = FlierState::missed;
        }
        break;
    case FlierState::fly:
        if (flier.state_steps == 17) {
            add_target_cue(world, TargetCue::fly, index);
        }
        if (a && flier.spread >= 13.333333333333332) {
            flier.state = FlierState::drop;
            flier.state_steps = 0;
        }
        break;
    case FlierState::drop:
        if (falling && flier.spread == 0 && flier.state_steps % 30 == 1) {
            add_target_cue(world, TargetCue::shout, index);
        }
        break;
    case FlierState::crash:
    case FlierState::roll:
    case FlierState::landed:
    case FlierState::missed:
        break;
    }
    // the world leans while they steer
    const bool steers = flier.state == FlierState::ramp || flier.state == FlierState::fly;
    player.phase = steers ? PlayerPhase::play : PlayerPhase::waiting;
    if (!steers) {
        player.tilt_x = 0;
        player.tilt_z = 0;
    }
    const bool down = flier.state == FlierState::landed || flier.state == FlierState::missed ||
                      flier.sunk || flier.done_steps > 0;
    if (down && flier.done_steps < 0xFFFF) {
        flier.done_steps += 1;
    }
    if (flier.sunk && flier.sunk_steps < 0xFFFF) {
        flier.sunk_steps += 1;
    }
}

static void count_points(Flier& flier) {
    if (flier.uncounted > 0) {
        const int by = std::max(flier.uncounted / std::max<int>(flier.count_steps, 1), 1);
        const int some = flier.count_steps > 0 ? by : 1;
        flier.uncounted -= some;
        flier.score += some;
    }
    if (flier.count_steps > 0) {
        flier.count_steps -= 1;
    }
}

// decomp: pilot_score
static void add_up(World& world) {
    Target& target = world.target;
    for (int i = 0; i < max_players; ++i) {
        Flier& flier = target.fliers[i];
        if (flier.in && flier.state == FlierState::landed && !flier.sunk) {
            flier.uncounted += flier.points * power_times(flier);
            flier.count_steps = count_steps;
            add_target_cue(world, TargetCue::points, i);
        }
    }
    go_to(target, TargetPhase::over);
}

static void next_heat(World& world, const Stage& stage) {
    if (start_next_heat(world, stage)) {
        go_to(world.target, TargetPhase::turn);
    } else {
        add_up(world);
    }
}

static void step_phase(World& world, const Stage& stage) {
    Target& target = world.target;
    target.steps += 1;
    switch (target.phase) {
    case TargetPhase::start:
        if (const int lone = lone_flier(world); target.steps == call_steps && lone >= 0) {
            add_target_cue(world, TargetCue::turn, lone);
        }
        if (target.steps >= start_steps) {
            if (target.wheel_on) {
                start_wheel(world);
                go_to(target, TargetPhase::wheel);
            } else {
                ask(world);
            }
        }
        break;
    case TargetPhase::wheel:
        if (step_wheel(world)) {
            if (target.prize != TargetPrize::nothing) {
                go_to(target, TargetPhase::prize);
            } else {
                ask(world);
            }
        }
        break;
    case TargetPhase::prize:
        step_prize(world);
        break;
    case TargetPhase::turn:
        if (target.steps >= turn_steps) {
            ask(world);
        }
        break;
    case TargetPhase::ask:
        step_ask(world);
        break;
    case TargetPhase::ready:
        if (target.steps == 96) {
            for (int i = 0; i < max_players; ++i) {
                if (target.fliers[i].flies) {
                    add_target_cue(world, TargetCue::steady, i);
                }
            }
        }
        if (target.steps > ready_steps) {
            go_to(target, TargetPhase::play);
            add_target_cue(world, TargetCue::go, 0);
            for (Flier& flier : target.fliers) {
                if (flier.flies) {
                    flier.state_steps = 0;
                    flier.flown = 1;
                }
            }
        }
        break;
    case TargetPhase::play:
        for (int i = 0; i < max_players; ++i) {
            if (target.fliers[i].in) {
                step_player(world, i);
            }
        }
        if (heat_is_over(world)) {
            next_heat(world, stage);
        }
        break;
    case TargetPhase::over: {
        bool counting = false;
        for (Flier& flier : target.fliers) {
            counting |= flier.uncounted > 0;
            flier.done_steps += flier.in;
            flier.sunk_steps += flier.sunk;
        }
        const bool press = anyone_pressed(world, button_a);
        if (counting && press && target.steps > 30) {
            for (Flier& flier : target.fliers) {
                flier.score += flier.uncounted;
                flier.uncounted = 0;
            }
        } else if (target.steps > over_steps || (!counting && press && target.steps > 120) ||
                   (!counting && target.steps > count_steps + 90)) {
            next_round(world);
        }
        break;
    }
    case TargetPhase::results:
        if (step_party_commend(world)) {
            break;
        }
        if (target.steps > results_steps || (target.steps > 120 && anyone_pressed(world, button_a))) {
            if (!start_party_commend(world)) {
                go_to_menu(world);
            }
        }
        break;
    }
}

void step_target(World& world, GameData& data) {
    Target& target = world.target;
    if (target.round == 0) {
        next_round(world);
    }
    const Stage* stage = find_stage(data, target.game, (target.game == Game::two ? first_target_stage2 : first_target_stage) + target.stage);
    if (!stage) {
        return;
    }
    if (world.started_stage != stage->id) {
        start_round(world, *stage);
    } else {
        if (follow_party(world, *stage)) {
            next_heat(world, *stage);
        }
        for (int i = 0; i < max_players; ++i) {
            const Flier& flier = target.fliers[i];
            const bool waits = target.phase == TargetPhase::play && flier.in && flier.flies &&
                               flier.state == FlierState::ramp && others_in_party(world, i);
            if (count_idle_turn(world, i, waits)) {
                fly_for_them(world, i);
            }
        }
        step_phase(world, *stage);
        if (target.round == 0 || world.started_stage == 0) {
            return; // the next step starts it
        }
    }
    step_groups(world, *stage);
    step_gates(world);
    for (int i = 0; i < max_players; ++i) {
        if (!target.fliers[i].in) {
            continue;
        }
        step_tilt(world, *stage, i);
        step_flier(world, *stage, i);
        count_points(target.fliers[i]);
    }
    if (target.phase == TargetPhase::play) {
        bump_fliers(world);
    }
    step_target_items(world, *stage);
    for (int i = 0; i < max_players; ++i) {
        step_target_camera(world, *stage, i);
    }
}
