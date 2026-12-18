#pragma once
// The race HUD's layout by views, shared by game 1's (race_hud.cpp) and game 2's (race_hud2.cpp).
#include "screens/draw.hpp"

#include <string>

struct World;
struct Race;
struct Racer;

// A view's corner of the screen. The original lays its HUD out for a 640x480 screen, a 640x240 half
// or a 320x240 quarter, at the same size in all three; so does this, in whatever part of the window
// a view has. decomp: race_create_hud_1p, race_create_hud_2p, race_create_hud_quadrant
enum class Cell : std::uint8_t { whole, half, quarter };
enum class Side : std::uint8_t { left, middle, right };

struct Hud {
    Canvas& canvas;
    Cell cell = Cell::whole;
    float left = 0, top = 0; // the view's top left, in the canvas's 640x480
    float k = 1;             // the canvas's pixels to one of the original's
    float width = 640;       // the view, in the original's pixels
    float alpha = 0;         // of the way to the next step
    // game 2's: on a wide view its corner groups move out as its 16:9 mode pivots them (pivot_margin);
    // game 1's keep to the view's edges
    bool pivots = false;
};

Hud make_hud(Canvas& canvas);
// back to the HUD's own zoom about the screen's corners
void canvas_corners(Canvas& canvas);
// x as the original has it for its cell, kept to that side of a view of another width
Look at(const Hud& hud, float x, float y, Side side = Side::left, Align align = Align::left_top, float size = 1);
// three numbers by cell: whole, half, quarter
float by_cell(const Hud& hud, float whole, float half, float quarter);
// over the whole window, where 640x480 is the original's screen
Look at(float x, float y, Align align = Align::left_top, float size = 1);
std::string print(const char* format, int a, int b = 0, int c = 0);
std::string racer_name(const World& world, int racer);

// game 2's HUD in one view, and its results over the whole window. decomp2: race2_create_hud
void draw_race_hud2(Hud& hud, const World& world, int player);
// game 2's RETIRE under a view whose racer ran out of time
void draw_retire2(Hud& hud, const Race& race, const Racer& racer, int player);
void draw_race_results2(Canvas& canvas, const World& world);
