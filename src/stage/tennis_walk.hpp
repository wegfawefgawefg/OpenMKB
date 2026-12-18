#pragma once
// Monkey Tennis's walk-on path (ballAnims[20]: a 710-step loop beside the court), read from the
// disc's program (mkb2.tennis.rel) when first asked for. The same on every machine, so not part of
// World. decomp2: tn_ball.c ballAnims, tn_ball_data.inc (ballKeys), tn_key.c
#include "math/vec.hpp"

#include <array>
#include <vector>

struct GameData;

// decomp2: struct TnKey; times in steps, tangents per second
struct TennisKey {
    float time, value, slope_in, slope_out;
};

struct TennisWalk {
    bool read = false;
    bool ok = false;
    std::array<std::vector<TennisKey>, 3> channels; // x, y, z
};

inline constexpr float tennis_walk_length = 710; // decomp2: ballAnims[20].length

// read when first asked for
const TennisWalk& tennis_walk(GameData& data);
// decomp2: tn_key_float: the hermite between the keys either side of `time`, the last key's value after it
float tennis_key(const TennisKey* keys, int count, float time);
// decomp2: tn_ball_anim_pos(20, ...)
Vec3 tennis_walk_at(const TennisWalk& walk, float time);
