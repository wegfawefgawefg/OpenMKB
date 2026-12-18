#pragma once
// Game 2's GAME OVER after name entry, then the play points box: on black, text box 1 (style 13) at (320, 360) with this
// game's points and this machine's total. Only shown: nothing is bought with them.
#include "screens/draw.hpp"

// phase 1 GAME OVER (timer from name2_over_steps), 2 the box (timer from name2_points_steps)
void draw_play_points_box(Canvas& canvas, int phase, int timer, int points, int total);
void draw_game_over2(Canvas& canvas, int timer);
