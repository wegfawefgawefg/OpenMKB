#pragma once
// The pads shaking where the originals' did (docs/fidelity/rumble.md). Read from the seen world's cues and
// from state compared with the step before, like the sounds, so a step stepped again never shakes twice.
// Never changes the world; what to do with an ask (a pad, or a capture's log) is main.cpp's.
#include "world/world.hpp"

#include <array>
#include <cstdint>
#include <vector>

// a pad's motor, as the original's vibration_control asks: on for some frames, or stopped
struct RumbleAsk {
    std::uint8_t player;
    std::uint8_t stop;   // 1: the motor stops now (vibration state 3 or 4)
    std::int16_t frames; // the original's count: the motor runs frames - 2 of them
};

struct Rumble {
    std::array<std::int32_t, max_players> letter_hits{}; // game 2's staff roll, a step ago
    std::array<std::uint8_t, max_players> in_whirl{};    // Monkey Boat: in someone's vortex a step ago
    std::uint8_t billiards_waiting = 0; // a shot was taken and its first ball isn't met yet
    // the balls a step ago, for what the world gives no cue for (Golf 2's tee, Dogfight's bumps)
    std::array<Vec3, max_balls> ball_pos{}, ball_vel{};
    std::array<std::uint8_t, max_balls> ball_used{};
};

// this step's asks, at most one a player (the longest, or a stop). decomp: vibration_control
void step_rumble(Rumble& rumble, const World& seen, std::vector<RumbleAsk>& asks);
// how long the motor runs for an ask, in milliseconds. decomp: ev_vibration_main
int rumble_ms(const RumbleAsk& ask);
