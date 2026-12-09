#pragma once
// Game 1's ending's motions as numbers: how long each is and how it goes round, read from the monkeys'
// files when the ending starts. The world plays them as numbers and waits on their frames
// (world/ending_actors.cpp). The same on every machine, so not part of World.
#include "disc/disc.hpp"

#include <array>
#include <cstdint>

// the ending's motion codes (chara->unk8): 0-17 its own, 18 on the idle ones
inline constexpr int ending_motion_codes = 36;

struct EndingMotion {
    std::uint16_t motion = 0; // in the motion file; 0 none
    std::uint16_t frames = 0;
    std::uint16_t loop_frame = 1;
    float rate = 1; // frames a step
    std::uint16_t blend_frames = 0; // from the one before, when it starts
};

struct EndingMotions {
    bool loaded = false;
    std::array<std::array<EndingMotion, ending_motion_codes>, 4> monkeys{};
};

// where a code's choice is among a monkey's choices. decomp: new_ape_stat_motion (group 7),
// mot_ape_8008BAA8
int ending_motion_choice(int code);
// reads them on the first call
const EndingMotions& ending_motions(EndingMotions& motions, const Disc& disc1);
