#pragma once
// Monkey Tennis's HUD, as `player` sees it (tennis_hud.cpp)
#include "screens/draw.hpp"
#include "world/world.hpp"

void draw_tennis_hud(Canvas& canvas, const World& world, int player);
