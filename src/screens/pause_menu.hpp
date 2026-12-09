#pragma once
// The pause panel as game 2's: it drops in from the top, the player's own monkey face points and
// glides, a taken row flashes, and the ways out fade. decomp2: pause_menu.c; hud.c
// hud_show_pause_menu, pause_menu_sprite_main, pause_menu_sprite_draw
#include <string>
#include <vector>

struct State;
struct Ui;

enum class PauseExit : unsigned char {
    none,
    black, // Exit game: 60 steps to black, the panel easing off down
    white, // Stage select: 60 steps to white
};

struct PauseRow {
    std::string label;
    bool usable = true;
    PauseExit exit = PauseExit::none;
};

struct PauseMotion {
    bool open = false;   // up last frame
    float y = -128;      // the panel's middle
    float face_y = 0;    // the cursor's
    float last_y = -128, last_face_y = 0; // a step before: drawn between them and these
    float pending = 0;   // of a step
    int taken = -1;      // the row taken, flashing
    int wait = 0;        // steps till it acts
    int leaving = 0;     // steps of a way out left
    float alpha = 1;
};

// the row taken once its flash and fade are over, -1 meanwhile; B and Start take row 0 (Continue)
int run_pause_menu(State& state, Ui& ui, const std::vector<PauseRow>& rows, float seconds);
