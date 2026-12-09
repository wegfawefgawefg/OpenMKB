#pragma once
// The shared pages of the party's menus, both games' together: the first page, every course of
// both, every party game of both. Each item shows the game it is from.
#include "screens/menus2.hpp"

// the plank along the bottom of the pages that list both games, and the width their grids keep in
inline constexpr float front_plank_left = 40, front_plank_width = 560;
// how much the picked course or party game grows
inline constexpr float main_grow = 1.22f, party_grow = 1.12f;

bool is_front(MenuPage page);
ItemPlace item_place_front(MenuPage page, int item, int count);
const char* page_title_front(MenuPage page);
std::string item_words_front(const World& world);
// behind the items: which game each row is
// logo_lift: each game's logo, 1 grown (the cursor is on its row) to -1 shrunk and dim
void draw_page_front(Canvas& canvas, const World& world, float shown, const float* logo_lift);
void draw_item_front(Canvas& canvas, const ItemLook& item, const World& world, int index);
