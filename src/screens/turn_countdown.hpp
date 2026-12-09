#pragma once
// The countdown over a turn nobody is taking (world/turn_clock.cpp), on every view that shows it.
#include "screens/draw.hpp"

struct World;

// centred on x 320 with its top at `top`, if `player`'s turn is counting down; the height it took, or 0
float draw_turn_countdown(Canvas& canvas, const World& world, int player, float top);
