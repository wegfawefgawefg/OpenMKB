#pragma once
// Monkey Bowling's screen: the score card, the pins left, the power and spin, what a roll was, the
// results.
#include "screens/draw.hpp"
#include "world/world.hpp"

// what `player` of this machine sees
void draw_bowling_hud(Canvas& canvas, const World& world, int player, float alpha);

// bowling_banners.cpp
void draw_bowling_banner(Canvas& canvas, const World& world, int watched, const Bowler& bowler, float alpha);
void draw_bowling_picker(Canvas& canvas, const World& world, const Bowler& bowler);
void draw_bowling_final_frame(Canvas& canvas, const World& world);
void draw_bowling_challenge_end(Canvas& canvas, const World& world, int player, int steps);
// a piece of a picture by its texture coordinates, at its own size times the scale
void bowling_put(Canvas& canvas, Bitmap bitmap, float x, float y, float u0, float v0, float u1, float v1,
                 Colour colour = {}, float scale_x = 1, float scale_y = 1);
