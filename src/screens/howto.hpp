#pragma once
// Game 2's how-to pages: the controls page with its tooltips pointing at the pad, and the rules
// pages, each row a coloured bar, a face or picture and two lines. Opened from the party game list
// (X) and from the pause menu's How to play. decomp2: help.c (docs/units/help.md)

struct Canvas;

// what moves, eased toward where it goes each step
struct HowMotion {
    float slide = 1;            // the title bar and arrows, off the screen at 1
    float frame_x = 0, frame_y = 1; // the tinted backing's width and height, to 100 and 80
    float pad = 0;              // the controller's scale
    float tips1_scale = 0, tips1_alpha = 0, tips2_scale = 0, tips2_alpha = 0;
    float rules_scale = 0, rules_slide = 1, rules_alpha = 0;
    float rules2_slide = 1, rules3_slide = 1; // from the right and the left
};

struct HowTo {
    bool open = false;
    int game_type = 0;  // decomp2: modeCtrl.gameType: 0 Challenge, 2 Practice, 14 Story, 3-16 the party games
    bool from_menu = false; // gameMode 1: every page; from the pause menu, the mode's own
    int mode = 0;       // the mode being played, as the menus' cursor the original reads from the pause menu
    int delay = 15;     // steps before a page can turn again
    int page = 0, section = 0, rules_delay = 0, shown_page = 0, title = 0, page_count = 0;
    HowMotion now, last;
    float pending = 0;  // of a step
    int queued_turn = 0; // pressed since the last step
};

// decomp2: create_how_to_sprite
void open_howto(HowTo& howto, int game_type, bool from_menu, int mode);
// decomp2: sprite_how_to_tick; turn is -1, 0 or 1. Returns true when the page turned (sound 0x169)
bool step_howto(HowTo& howto, int turn);
// decomp2: sprite_how_to_disp
void draw_howto(Canvas& canvas, const HowTo& howto);
