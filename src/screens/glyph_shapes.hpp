#pragma once
// The recipes of glyphs.hpp's pictures: each one's body (a round button, a bar, a stick...), its
// colour and its mark, and the shapes they are painted from, in units of the 24-high cell.
#include "screens/glyphs.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

struct Rgb {
    float r, g, b;
};

enum class Body : std::uint8_t {
    sphere,      // a round button, as the GameCube's A
    small_round, // Start, + and -
    kidney,      // the GameCube's X and Y; which: 0 leans right, 1 left
    bar,         // the GameCube's L and R: grey, square
    box,         // a shoulder button, Z, a trigger
    dome,        // a stick: a ridged dome on a coloured skirt
    dpad,
    diamond, // four buttons, `which` lit: 0 south, 1 east, 2 west, 3 north
    keycap,
    mouse,
};

enum class Mark : std::uint8_t {
    none, letters, cross, ring, square, triangle, lines, two_squares, share, create, touchpad, plus, minus,
    mouse_buttons,
};

struct Recipe {
    float width;  // units
    Body body;
    Rgb colour;
    Mark mark = Mark::none;
    const char* letters = "";
    Rgb ink = {0, 0, 0};
    Rgb halo = {1, 1, 1};
    float halo_width = 0.9f; // units; 0 none
    int which = 0; // Body::dome: 1 has the cap in the colour, as the GameCube's C stick
    float box_height = 16; // Body::box
};

inline constexpr Rgb white = {1, 1, 1}, black = {0, 0, 0};

inline float clamp01(float v) {
    return std::clamp(v, 0.0f, 1.0f);
}
inline float length(float x, float y) {
    return std::sqrt(x * x + y * y);
}
inline Rgb mix(Rgb a, Rgb b, float t) {
    return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t};
}
inline Rgb times(Rgb c, float f) {
    return {std::min(c.r * f, 1.0f), std::min(c.g * f, 1.0f), std::min(c.b * f, 1.0f)};
}

Recipe recipe_of(GlyphCell cell);
// the body's edge, negative inside, and its colour there; x, y in units from the cell's top left
float body_distance(const Recipe& recipe, float x, float y);
Rgb body_colour(const Recipe& recipe, float x, float y);
// the same for a drawn mark (not letters)
float mark_distance(const Recipe& recipe, float x, float y);
