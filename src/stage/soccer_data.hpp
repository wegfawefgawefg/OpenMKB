#pragma once
// Monkey Soccer's motion lengths, read from the apes' files when soccer starts: the world plays the
// motions as numbers and needs to know when one has ended (the ape's flag 0x2000). The same on
// every machine, so not part of World.
#include "disc/disc.hpp"

#include <array>
#include <cstdint>

inline constexpr int soccer_motion_states = 16, soccer_motion_subs = 16;

struct SoccerMotions {
    bool loaded = false;
    // [chara 0..3][0: scene 0, 1: scene 0x15][state][sub]: frames, 0 none or not read
    std::array<std::array<std::array<std::array<std::uint16_t, soccer_motion_subs>, soccer_motion_states>, 2>, 4>
        frames{};
};

// reads them on the first call
const SoccerMotions& soccer_motions(SoccerMotions& motions, const Disc& disc2);
// a motion's frames; 0 when it isn't known (it never ends)
int soccer_motion_frames(const SoccerMotions& motions, int chara, int scene, int state, int sub);
