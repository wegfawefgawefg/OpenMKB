#pragma once
// Game 1's staff roll's words and pictures (credits.c credits_draw's sprites).
#include "screens/draw.hpp"
#include "world/staff_roll.hpp"

// a player's roll, as the HUD shows it
struct RollHud {
    float roll = roll_start, last_roll = roll_start;
    int page = 1;
    int score = 0;
    int goal_steps = 0;
    int steps = 0; // of the whole roll: its fade in from white
    bool goal = false, skipped = false, done = false;
};

void draw_staff_roll_screen(Canvas& canvas, const RollHud& hud, float alpha);
