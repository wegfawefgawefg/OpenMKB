#pragma once
// Monkey Billiards' screen: the score, the ball to hit and the balls down, the power and spin,
// fouls and trick shots, the racks and the results.
#include "screens/draw.hpp"
#include "world/world.hpp"

void draw_billiards_hud(Canvas& canvas, const World& world, int player);
