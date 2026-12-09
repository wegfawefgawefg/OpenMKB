#pragma once
// Monkey Boat's HUD: laps, place, speed, items, the oar bars, the map dots, GOAL and the results,
// from game 2's boat pictures (bmp_boa). decomp2: boat_hud.c
#include "screens/draw.hpp"

struct World;

void draw_boat_hud(Canvas& canvas, const World& world, int player, float alpha);
