#include "input/party_bot.hpp"

#include <algorithm>
#include <cstdlib>
#include <memory>

#include "math/trig.hpp"
#include "world/billiards.hpp"
#include "world/golf.hpp"
#include "world/step.hpp"
#include "world/target.hpp"

// a button down this step only if it was up the last, so the world sees a press
static PadInput press(PartyBot& bot, PadInput pad, std::uint16_t button) {
    if ((bot.last_held & button) == 0) {
        pad.held = static_cast<std::uint16_t>(pad.held | button);
    }
    return pad;
}

// golf: every yaw near the aim and every gauge step, rolled out on a copy; the nearest the cup wins
static void plan_golf(PartyBot& bot, const World& world, const Stage& stage, int player) {
    auto copy = std::make_unique<World>(world);
    const Golfer& golfer = world.golf.golfers[player];
    const Ball start = world.balls[player];
    const bool tee = golfer.strokes[world.golf.hole] == 0;
    const int spread = tee ? 6 : 3;
    float best = 1e9f;
    bot.aim = golfer.yaw;
    bot.power = 0.5f;
    for (int turn = -spread; turn <= spread; ++turn) {
        for (int step = 2; step <= 40; ++step) {
            copy->balls[player] = start;
            copy->groups = world.groups;
            copy->stage_time = world.stage_time;
            Golfer& trial = copy->golf.golfers[player];
            trial = golfer;
            trial.yaw = static_cast<Angle>(golfer.yaw + turn * 0x100);
            const float power = static_cast<float>(step) / 40.0f;
            trial.shot = static_cast<float>(power * club_power(trial.club) / 100.0 * 1.3);
            trial.state = GolferState::roll;
            hit_ball(*copy, player);
            float left = 1e9f;
            for (int s = 0; s < 1200; ++s) {
                step_groups(*copy, stage); // lifts and turning greens move as it rolls
                turn_greens(*copy, stage);
                const bool flat = roll_golf_ball(*copy, stage, player);
                if (fell_out(*copy, stage, copy->balls[player])) {
                    left = 1e8f;
                    break;
                }
                if (stop_golf_ball(*copy, stage, player, flat)) {
                    left = cup_distance(*copy, player);
                    break;
                }
            }
            // short of the cup beats past it a little, and the middle of the aim beats its edges
            const float score = left + 0.01f * static_cast<float>(std::abs(turn));
            if (score < best) {
                best = score;
                bot.aim = trial.yaw;
                bot.power = power;
            }
        }
    }
}

static PadInput golf_pad(PartyBot& bot, const World& world, GameData& data, int player, PadInput pad) {
    const Golfer& golfer = world.golf.golfers[player];
    if (world.golf.replay != 0) {
        return pad; // A would skip the replay
    }
    const int key = world.golf.hole * 64 + golfer.strokes[world.golf.hole];
    if (golfer.state == GolferState::aim && golfer.state_steps > 20 && bot.plan_key != key) {
        const Stage* stage = find_stage(data, world.golf.game, golf_stage(world.golf.game, world.golf.hole));
        if (stage == nullptr) {
            return pad;
        }
        plan_golf(bot, world, *stage, player);
        bot.plan_key = key;
    }
    if (bot.plan_key != key) {
        return pad;
    }
    PadInput out = {};
    if (golfer.state == GolferState::aim) {
        const auto off = static_cast<std::int16_t>(static_cast<Angle>(bot.aim - golfer.yaw));
        if (off >= 0x80) {
            out.held = button_left;
        } else if (off <= -0x80) {
            out.held = button_right;
        } else {
            out = press(bot, out, button_a);
        }
        return out;
    }
    if (golfer.state == GolferState::power) {
        const int t = (golfer.state_steps + 2) % 80;
        const float next = t > 40 ? static_cast<float>(80 - t) / 40.0f : static_cast<float>(t) / 40.0f;
        if (std::abs(next - bot.power) < 0.001f) {
            out = press(bot, out, button_a);
        }
        return out;
    }
    if (golfer.state == GolferState::look || golfer.state == GolferState::wind_up) {
        return out;
    }
    return pad;
}

// target: what closing the wings now would score: the world run on, the wings shut this step
static int drop_points(const World& world, GameData& data, int player) {
    auto copy = std::make_unique<World>(world);
    Inputs inputs{};
    inputs.pads[static_cast<std::size_t>(player)].held = button_a;
    for (int s = 0; s < 900; ++s) {
        step_world(*copy, inputs, data);
        inputs.pads[static_cast<std::size_t>(player)].held = 0;
        const Flier& flier = copy->target.fliers[player];
        if (copy->target.phase != TargetPhase::play || flier.sunk || flier.state == FlierState::missed) {
            return 0;
        }
        if (flier.state == FlierState::landed) {
            return flier.points;
        }
    }
    return 0;
}

// target: down the ramp, wings open once it falls, steer for the middle, and close them once a
// drop from here scores its most
static PadInput target_pad(PartyBot& bot, const World& world, GameData& data, int player, PadInput pad) {
    const Flier& flier = world.target.fliers[player];
    const Ball& ball = world.balls[player];
    PadInput out = {};
    if (world.target.phase == TargetPhase::wheel || world.target.phase == TargetPhase::ask) {
        return world.target.steps % 30 == 20 ? press(bot, out, button_a) : out;
    }
    if (world.target.phase != TargetPhase::play) {
        return pad;
    }
    if (flier.state == FlierState::ramp) {
        bot.last_points = 0;
        out.stick_y = 60;
        if (!ball.on_ground && ball.vel.y < -0.1388889f && flier.state_steps > 60) {
            out.stick_y = 0;
            out = press(bot, out, button_a);
        }
        return out;
    }
    if (flier.state != FlierState::fly) {
        return pad;
    }
    // turn toward the middle: which side of the way it goes is it
    const float fx = ball.vel.x, fz = ball.vel.z;
    const float dx = -ball.pos.x, dz = -ball.pos.z;
    const float speed = square_root(fx * fx + fz * fz) + 1e-6f;
    const float reach = square_root(dx * dx + dz * dz) + 1e-6f;
    const float side = (dx * -fz + dz * fx) / (speed * reach);
    out.stick_x = static_cast<std::int8_t>(std::clamp(to_int(side * 90.0f), -45, 45));
    if (flier.spread >= 13.333333f && flier.state_steps % 4 == 0 && reach < 150) {
        const int points = drop_points(world, data, player);
        const bool past_best = bot.last_points > 0 && points < bot.last_points;
        bot.last_points = points;
        if (points >= 100 || past_best) {
            out.stick_x = 0;
            out = press(bot, out, button_a);
        }
    }
    return out;
}

// billiards: the computer's own plan on a copy (its best level, so no miss of its own), then the
// stick turns the aim there as a player's does
static PadInput billiards_pad(PartyBot& bot, const World& world, int player, PadInput pad) {
    const Billiards& billiards = world.billiards;
    const Shooter& shooter = billiards.shooters[player];
    const TableBall& ball = billiards.balls[cue_ball_of(billiards, player)];
    const bool place = shooter.state == CueState::place;
    const int key = (place ? 1 << 30 : 0) + to_int(ball.pos.x * 64) * 4096 + to_int(ball.pos.z * 64);
    const bool plans = place || shooter.state == CueState::aim || shooter.state == CueState::top;
    if (plans && bot.plan_key != key) {
        auto copy = std::make_unique<World>(world);
        copy->billiards_rules.level = 4;
        Shooter& trial = copy->billiards.shooters[player];
        trial.cpu_ready = 0;
        plan_computer_shot(*copy, player);
        bot.aim = trial.cpu_aim;
        bot.power = trial.cpu_power;
        bot.power_shot = trial.cpu_power_shot != 0;
        bot.spot = trial.cpu_spot;
        bot.plan_key = key;
    }
    PadInput out = {};
    switch (shooter.state) {
    case CueState::place: {
        const float dx = bot.spot.x - ball.pos.x, dz = bot.spot.z - ball.pos.z;
        out.stick_x = static_cast<std::int8_t>(std::clamp(to_int(dx * 60), -60, 60));
        out.stick_y = static_cast<std::int8_t>(std::clamp(to_int(-dz * 60), -60, 60));
        if ((dx * dx + dz * dz < 0.0625f && shooter.steps > 30) || shooter.steps > 600) {
            out = press(bot, PadInput{}, button_a);
        }
        return out;
    }
    case CueState::top:
        return press(bot, out, button_y);
    case CueState::aim: {
        const auto off = static_cast<std::int16_t>(static_cast<Angle>(bot.aim - shooter.aim));
        if (off == 0) {
            return shooter.steps > 30 ? press(bot, out, button_a) : out;
        }
        // the stick a quarter turn to the side it should go, as far as turns it no further than that
        const int need = std::abs(static_cast<int>(off));
        int mag = 10;
        for (int m = 16; m <= 59; ++m) {
            if (to_int(1.0888889f * static_cast<float>(m - 15)) <= need) {
                mag = m;
            }
        }
        const int camera = shooter.view_yaw + shooter.view_ofs;
        const int toward = shooter.aim + (off > 0 ? 0x4000 : -0x4000) + camera;
        out.stick_x = static_cast<std::int8_t>(to_int(static_cast<float>(mag) * cosine(toward)));
        out.stick_y = static_cast<std::int8_t>(to_int(-static_cast<float>(mag) * sine(toward)));
        return out;
    }
    case CueState::call:
        return shooter.steps > 31 ? press(bot, out, button_a) : out;
    case CueState::power: {
        if ((shooter.power_shot != 0) != bot.power_shot) {
            return shooter.steps % 8 == 1 ? press(bot, out, button_y) : out;
        }
        float next = shooter.power + shooter.power_step;
        next = next > 1.0222193f ? 1.0222223f : next < 3.0000001e-06f ? 0.0f : next;
        if (shooter.steps > 8 && std::abs(next - bot.power) < 0.0112f) {
            out = press(bot, out, button_a);
        }
        return out;
    }
    default:
        return pad;
    }
}

bool party_bot_plays(const World& world) {
    return world.screen == Screen::golf || world.screen == Screen::target || world.screen == Screen::billiards;
}

PadInput party_bot_pad(PartyBot& bot, const World& world, GameData& data, int player, PadInput pad) {
    // the script's presses only reach the scores and results, so nothing in play is skipped
    const bool scores = (world.screen == Screen::golf && world.golf.phase >= GolfPhase::card) ||
                        (world.screen == Screen::target && world.target.phase == TargetPhase::results) ||
                        (world.screen == Screen::billiards && (world.billiards.phase == PoolPhase::rack_end ||
                                                               world.billiards.phase == PoolPhase::results));
    PadInput out = scores ? pad : PadInput{};
    pad = out;
    if (player >= 0 && player < max_players) {
        if (world.screen == Screen::golf && world.golf.phase == GolfPhase::play) {
            out = golf_pad(bot, world, data, player, pad);
        } else if (world.screen == Screen::target) {
            out = target_pad(bot, world, data, player, pad);
        } else if (world.screen == Screen::billiards && world.billiards.phase == PoolPhase::aim) {
            out = billiards_pad(bot, world, player, pad);
        }
    }
    bot.last_held = out.held;
    return out;
}
