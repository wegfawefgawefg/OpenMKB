#pragma once
// Monkey Baseball's HUD, as `player` sees it (baseball_hud.cpp)
#include "screens/draw.hpp"
#include "world/world.hpp"

// `last` the world a step before, for what moves between steps
void draw_baseball_hud(Canvas& canvas, const World& last, const World& world, int player);
