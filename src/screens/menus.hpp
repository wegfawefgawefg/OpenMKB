#pragma once
// The menus the party goes through together (world/menu.cpp), as game 1's select screens look.
#include "screens/theme.hpp"
#include "screens/ui.hpp"
#include "world/world.hpp"

#include <memory>
#include <vector>

struct State;
struct StoryBoard;

// a row taken on an earlier page, shrunk along the top. decomp2: sprite_menu_basic_stack_tick
struct TrailRow {
    std::shared_ptr<const World> world; // as it was when taken, to draw the row as it was
    float x = 320, y = 220, scale = 1, flash = 0;
};

// how each item is moving to where it belongs
struct MenuMotion {
    MenuPage page = MenuPage::first;
    float steps = 0;   // 60 a second since the page came up: its rows grow in
    float typed = 0;   // letters of the description typed in
    int typed_key = -1; // the page and row they are of
    std::shared_ptr<const World> taking; // the world as a row was taken, for the trail
    std::vector<TrailRow> trail;
    TrailRow returning;  // going back: the trail's row of this page flying back to its place
    float returning_steps = 0; // left of its flight
    std::string title, old_title; // the title drawn, and the last page's while it swaps out
    float title_steps = 16;       // since the page came up: the swap takes 16
    float lift[80] = {}; // 0 resting, 1 picked; Practice has up to 70 floors
    float shown = 0;    // 0 to 1, as the page comes up
    MenuPage left = MenuPage::count; // the page just gone back from, for the mouse's forward button
    float logo[2] = {}, logo_speed[2] = {}; // the games' logos on the pages listing both: see draw_page_front
};

// draws the page the party is on; the leader's mouse can pick
void run_menu(State& state, Canvas& canvas, float seconds);
// the menus' song follows the backdrop
// `story_song`: the song of the stage behind Story's board, -1 none
void play_menu_sounds(Audio& audio, const World& world, const Backdrop& backdrop, int story_song);
// what Story's board asked for since the last
void play_story_board_sounds(Audio& audio, StoryBoard& board);
