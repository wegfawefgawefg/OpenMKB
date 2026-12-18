#include "screens/menus2.hpp"

#include "screens/icons.hpp"
#include "screens/pages.hpp"
#include "screens/prompts.hpp"
#include "screens/story_board.hpp"
#include "screens/story_pictures.hpp"
#include "screens/ui.hpp"
#include "world/course2.hpp"

#include <SDL3/SDL_scancode.h>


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
static float title_away(const StoryBoard& board) {
    const float part = board.pending;
    return board.last_title_offset + (board.title_offset - board.last_title_offset) * part;
}

static void draw_story_board(Canvas& canvas, const World& world, const StoryBoard& board) {
    const int at = world.story_world;
    const int floor = at * story_stages + world.menu.cursor + 1;
    const float away = title_away(board);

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

// ours: the board's own buttons beside the Difficulty plank and under Stage Select, as they rest: x, y,
// width, height. The bottom two slide with the plank, the scene's with the titles
static constexpr float story_button_rects[story_buttons][4] = {
    {8, 384, 96, 52}, {536, 384, 96, 52}, {50, 89, 112, 36}};

int story_button_at(float x, float y) {
    for (int b = 0; b < story_buttons; ++b) {
        const float* r = story_button_rects[b];
        if (x >= r[0] && x < r[0] + r[2] && y >= r[1] && y < r[1] + r[3]) {
            return b;
        }
    }
    return -1;
}

std::uint16_t story_button_press(int button) {
    static constexpr std::uint16_t presses[story_buttons] = {button_l, button_r, button_y};
    return button >= 0 && button < story_buttons ? presses[button] : 0;
}

void draw_story_buttons(Canvas& canvas, const StoryBoard& board, int lit) {
    const float away = title_away(board);
    // on the keys the menus' bumpers are Q and E, whatever the keys for play are (screens/ui.cpp)
    const bool keys = canvas.prompts && canvas.prompts->seats[static_cast<std::size_t>(canvas.seat & 3)] ==
                                            PadKind::keyboard;
    static const std::string key_q = "{key:" + std::to_string(SDL_SCANCODE_Q) + "}";
    static const std::string key_e = "{key:" + std::to_string(SDL_SCANCODE_E) + "}";
    for (int b = 0; b < story_buttons; ++b) {
        const float* r = story_button_rects[b];
        const float y = r[1] + (b == story_button_watch ? -away : away);
        const Colour light = b == lit ? Colour{0.22f, 0.18f, 0.04f, 0} : Colour{0, 0, 0, 0};
        draw_wood(canvas, r[0], y, r[2], r[3], 1, light);
        const float middle = y + r[3] / 2;
        switch (b) {
        case story_button_back:
            draw_icon(canvas, Icon::menu, r[0] + 30, middle, 30);
            draw_prompt_words(canvas, canvas.seat, keys ? key_q : "{spin_left}", r[0] + 68, middle, Align::centre,
                              ui_bright, 1);
            break;
        case story_button_next:
            draw_prompt_words(canvas, canvas.seat, keys ? key_e : "{spin_right}", r[0] + 28, middle, Align::centre,
                              ui_bright, 1);
            draw_icon(canvas, Icon::play, r[0] + 66, middle, 30);
            break;
        default:
            draw_prompt_words(canvas, canvas.seat, "{watch}", r[0] + 17, middle, Align::centre, ui_bright, 0.9f);
            draw_words_fit(canvas, "Watch story", r[0] + 32, middle, Align::left_centre, ui_bright, 0.62f, r[2] - 38);
            break;
        }
    }
}
