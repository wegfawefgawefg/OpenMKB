#pragma once
// Game 2's play points box after name entry: on black, text box 1 (style 13) at (320, 360) with this
// game's points and this machine's total. Only shown: nothing is bought with them.
#include "screens/draw.hpp"

// phase 1 the white going to black over name2_points_black, 2 the box (timer from name2_points_steps)
void draw_play_points_box(Canvas& canvas, int phase, int timer, int points, int total);
