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

// ours: Story's board's buttons, which the mouse clicks as the pad's: the world before (L), after (R),
// and its scene (Y)
enum StoryButton : int { story_button_back, story_button_next, story_button_watch, story_buttons };
// the button at a point of the 640x480 screen, -1 none
int story_button_at(float x, float y);
// the pad's button it gives
std::uint16_t story_button_press(int button);
// over the board; `lit` the one under the mouse, -1 none
void draw_story_buttons(Canvas& canvas, const StoryBoard& board, int lit);
