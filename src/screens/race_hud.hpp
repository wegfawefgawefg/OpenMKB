#pragma once
// What is drawn over a Monkey Race, all from the world as it is.
#include "screens/draw.hpp"

struct World;

// `last` is the world a step before, `alpha` of the way from it
void draw_race_hud(Canvas& canvas, const World& last, const World& world, int player, float alpha);
// game 1's rows under the prize-giving
void draw_race_commend_rows(Canvas& canvas, const World& world);
