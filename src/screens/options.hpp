#pragma once
// The game options' names, values, words and icons, for the menus' options pages and the pause
// menu's Game options alike. Which rows there are: world/options.hpp.
#include "screens/icons.hpp"
#include "world/options.hpp"

#include <string>

const char* option_label(Option option);
std::string option_text(const World& world, Option option); // its value now
const char* option_words(const World& world, Option option); // what it is for
Icon option_icon(Option option);
// a row of a party game's options page in the menus: the icon, the name, the value, the arrows
void draw_option_row(Canvas& canvas, const World& world, Option option, float x, float y, bool picked, float alpha);
inline constexpr float option_row_width = 300, option_row_height = 32;
