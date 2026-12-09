#pragma once
// The "1P" to "8P" badges, in a ball's colour. The discs draw only 1P to 4P in red, blue, yellow and
// green; the rest are built from the discs' own pictures when first drawn (player_badge.cpp).
#include "screens/draw.hpp"

enum class BadgeFamily : std::uint8_t {
    big,   // 28x16: bmp_rac_player, the same picture as tgt, rnk_mini, glf, fgt and bil
    small, // 16x10: bmp_nml_game_player, pale, a pixel font
};

// a badge's size in the picture's pixels, before the look's scale
float badge_width(BadgeFamily family);
float badge_height(BadgeFamily family);

inline constexpr int badge_computer = 8; // as the player: COM, big only

// player 0 to 7, colour a ball colour 0 to 9 (red, blue, yellow, green, then ball.cpp's order)
void draw_player_badge(Canvas& canvas, BadgeFamily family, int player, int colour, const Look& look);

// paints bank_badges' pictures (on any thread: it only reads the disc)
std::vector<Texture> paint_player_badges(const Disc& disc);
