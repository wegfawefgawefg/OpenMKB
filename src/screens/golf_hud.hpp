#pragma once
// What is drawn over Monkey Golf, from the disc's golf pictures where the original puts them: the
// shot and par panel, the distance to the cup, the hole plate and map, the shot panel, the banners,
// the score card and the results.
#include "screens/draw.hpp"

#include <string>
#include <string_view>

struct World;
struct Golfer;

// what `player` of this machine sees
void draw_golf_hud(Canvas& canvas, const World& world, int player, float alpha);

// golf_card.cpp: everyone's strokes, after a hole and after the last (`final`)
void draw_golf_card(Canvas& canvas, const World& world, bool final);

// golf_panel.cpp: the bottom left while `player` aims and swings
void draw_shot_panel(Canvas& canvas, const World& world, int player);

// the pieces they share
// a cell of a picture cut into `columns` x `rows`, top left at x, y
void draw_cell(Canvas& canvas, Bitmap bitmap, int columns, int rows, int index, const Look& look);
// a whole number in a digit picture of 5 x `rows` cells, `step` apart; returns where it ends
float draw_digits(Canvas& canvas, Bitmap bitmap, int rows, int number, float x, float y, float step,
                  Colour colour, bool shadow);
// "1P" in the player's colour, 28 x 16, top left at x, y
void draw_golf_tag(Canvas& canvas, const World& world, int player, float x, float y, float scale = 1,
                   float alpha = 1);
// the monkey's face as the hole goes for them: 0 good, 1 even, 2 bad; centred on x, y
void draw_golf_face(Canvas& canvas, int monkey, int grade, float x, float y, float scale_x,
                    float scale_y, float alpha = 1);
int golf_grade(const World& world, int player);
// in the big shiny letters, top left at x, y
void draw_banner_text(Canvas& canvas, std::string_view text, float x, float y, float scale_x,
                      float scale_y, Colour colour);

// golf_hud2.cpp: game 2's own pieces
void draw_shot_panel2(Canvas& canvas, const World& world, int player, float dy, float alpha);
void draw_cup_info2(Canvas& canvas, const World& world, int player);
void draw_wind2(Canvas& canvas, const World& world, int player);
std::string golf_call2(const World& world, const Golfer& golfer);
// a short round at or under par: the box, its lines, EVEN PAR or UNDER PAR and the name plate
void draw_golf_round_end(Canvas& canvas, const World& world, int player);
