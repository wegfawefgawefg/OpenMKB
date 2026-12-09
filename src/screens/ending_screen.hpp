#pragma once
// Game 1's ending's speech, in game 1's text box, and its fades (world/ending.hpp has its clock).
#include "screens/draw.hpp"
#include "world/world.hpp"

void draw_ending_screen(Canvas& canvas, const Ending& ending, int monkey, float alpha);
