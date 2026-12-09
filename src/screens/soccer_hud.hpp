#pragma once
// Monkey Soccer's screen: the score, the clock, whose man is whose, the calls, the results.
#include "screens/draw.hpp"
#include "world/world.hpp"

void draw_soccer_hud(Canvas& canvas, const World& world, int player, float alpha);
