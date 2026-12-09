#pragma once
// Game 2's pages of the party's menus, for menus.cpp.
#include "screens/draw.hpp"
#include "screens/story_board.hpp"
#include "world/world.hpp"

// where an item is and how far the mouse reaches
struct ItemPlace {
    float x, y, half_width, half_height;
};

// how an item looks right now
struct ItemLook {
    float x, y, scale;
    Colour colour, add;
};

bool is_menu2(MenuPage page);
ItemPlace item_place2(MenuPage page, int item);
const char* page_title2(const World& world);
std::string item_words2(Canvas& canvas, const World& world);
// behind the items
void draw_page2(Canvas& canvas, const World& world, const StoryBoard& board);
void draw_item2(Canvas& canvas, const ItemLook& item, const World& world, int index);
