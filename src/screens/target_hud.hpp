#pragma once
// Monkey Target's screen: the gauges, the scores, the wheel, the results.
#include "screens/draw.hpp"
#include "world/world.hpp"

// what `player` of this machine sees, `alpha` of the way to the next step
void draw_target_hud(Canvas& canvas, const World& world, int player, float alpha);

// target_gauges.cpp: the wind, the height, the radar, the speed of `player`
void draw_target_gauges(Canvas& canvas, const World& world, int player, float steps);
// target_hud2.cpp: game 2's, in its own places
void draw_target_gauges2(Canvas& canvas, const World& world, int player, float steps);
void draw_round_banner2(Canvas& canvas, const World& world, float alpha);
void draw_landing2(Canvas& canvas, const Flier& flier, float t);
// target_panels.cpp
void draw_target_wheel(Canvas& canvas, const World& world, int player, float steps);
void draw_target_results(Canvas& canvas, const World& world, float steps);

// the pieces they share
Bitmap monkey_face(int monkey, bool smiles);
Bitmap target_bitmap(const World& world, Bitmap one); // game 2's own where it has one
Colour target_ball_colour(int index);
int target_colour_row(int ball_colour); // in the pictures that come in four colours
void draw_target_text(Canvas& canvas, float x, float y, std::string_view text, Colour colour,
                      Align align);
