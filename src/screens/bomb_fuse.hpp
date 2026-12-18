#pragma once
// Game 1's clock: the bomb's fuse burning along the top of the screen as the time goes, and the
// spark at its end. A model in front of the camera, placed by the bomb's picture.
#include "screens/draw.hpp"

#include <cstdint>

// the spark's own motion, a step at a time. decomp: bombSpark
struct BombSpark {
    int state = 0;       // 0 waiting for the clock, 1 popping, 2 burning, 3 and 4 stopping
    std::uint32_t angle = 0, last_angle = 0;
    std::int32_t turn = 0; // a step
    float scale = 1, last_scale = 1;
    float grow = 0; // a step
    std::uint32_t seed = 0; // the first turn's speed is random
};

// the part of the clock's time left
inline float fuse_left(float clock, float full) {
    return full > 0 ? clock / full : 0;
}

// one step; `left` is the part of the clock's time left (0 to 1), `running` the clock went down.
// decomp: draw_timer_bomb_fuse's spark
void step_bomb_spark(BombSpark& spark, float left, bool running);
// the fuse with the bomb's picture at x, y of the 640x480 screen (anchored as canvas.anchor has it).
// decomp: draw_timer_bomb_fuse
void draw_bomb_fuse(Canvas& canvas, const BombSpark& spark, float left, float x, float y);
