#include "screens/menus2.hpp"

#include "screens/pages.hpp"
#include "screens/story_board.hpp"
#include "screens/story_pictures.hpp"
#include "screens/ui.hpp"
#include "world/course2.hpp"


// Story's board of stages: the 2D around it. The board itself is story_board.cpp's. decomp2: scen_disp.c

bool is_menu2(MenuPage page) {
    return page == MenuPage::story_stages;
}

// where each stage is on the board, as it rests
ItemPlace item_place2(MenuPage page, int item) {
    if (page != MenuPage::story_stages) {
        return {};
    }
    return {story_places[item][0], story_places[item][1], 32, 32};
}

const char* page_title2(const World&) {
    return "";
}

std::string item_words2(Canvas& canvas, const World& world) {
    if (world.menu.page != MenuPage::story_stages) {
        return "";
    }
    const int floor = world.story_world * story_stages + world.menu.cursor + 1;
    return stage2_name(canvas, course_floors(Course::story)[static_cast<std::size_t>(floor - 1)].stage);
}

static Look centred(float x, float y, float scale, Colour colour = {}) {
    return {.x = x, .y = y, .align = Align::centre, .scale_x = scale, .scale_y = scale, .colour = colour};
}

// the world's tabs slide down from the top and the difficulty up from the bottom, and back after A.
// decomp2: sprite_world_disp, g_sprite_world_info_disp, sprite_story_difficulty_disp
static void draw_story_board(Canvas& canvas, const World& world, const StoryBoard& board) {
    const int at = world.story_world;
    const int floor = at * story_stages + world.menu.cursor + 1;
    const float part = board.pending;
    const float away = board.last_title_offset + (board.title_offset - board.last_title_offset) * part;

    // which world, from above
    const float y = 56 - away;
    draw_bitmap_part(canvas, bmp2_stm_title, {0, 0, 164, 56}, centred(132, y, 1));
    draw_words_fit(canvas, "Stage Select", 132, y, Align::centre, ui_bright, 1, 140);
    draw_bitmap_part(canvas, bmp2_stm_title, {172, 0, 368, 56}, centred(414, y, 1));
    draw_bitmap(canvas, bmp2_stm_world, {.x = 236, .y = y - 12});
    draw_bitmap_part(canvas, bmp2_stm_numbers,
                     {48 * static_cast<float>(at % 5), 64 * static_cast<float>(at / 5), 48, 64},
                     {.x = 292, .y = y - 30});
    draw_words_fit(canvas, story_world_name(at), 340, y, Align::left_centre, ui_bright, 1, 242);

    // how hard it is
    const float bottom = 410 + away;
    draw_wood(canvas, 112, bottom - 26, 416, 52);
    draw_words(canvas, "Difficulty", 136, bottom, Align::left_centre, ui_bright, 0.8f);
    for (int i = 0; i < 10; ++i) {
        const Colour lit = i < story_stars(floor) ? Colour{} : rgb(70, 70, 70);
        draw_bitmap(canvas, bmp2_stm_banana, centred(262 + 25 * static_cast<float>(i), bottom, 1, lit));
    }
}

void draw_page2(Canvas& canvas, const World& world, const StoryBoard& board) {
    if (world.menu.page == MenuPage::story_stages) {
        draw_story_board(canvas, world, board);
    }
}

// the stages' items are the board's own (story_board.cpp): the ape stands on the cursor's
void draw_item2(Canvas&, const ItemLook&, const World&, int) {}
