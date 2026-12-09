#pragma once
// Game 1's name entry (name_entry.c, game.c submode_game_nameentry_*): after the ending, those whose
// score takes a place in their own machine's records roll on stage 199 onto the ring of letter
// buttons; three letters, then the goal or the clock ends it, and the ranking shows. The buttons,
// the names and the clock are here; the letters over the buttons are the view's
// (view/name_entry_view.cpp), the words and the ranking the HUD's (screens/name_entry_screen.cpp).
#include "math/vec.hpp"

#include <cstdint>

inline constexpr int name_entry_stage = 199;
inline constexpr int name_entry_song = 66;
inline constexpr int name_buttons = 48;
inline constexpr int name_ready_steps = 300; // submode_game_nameentry_ready: the drop and the look round
inline constexpr int name_clock = 60 * 60;   // ev_info_init's for SMD_GAME_NAMEENTRY_READY_INIT
inline constexpr int name_over_steps = 120;  // submode_game_over: GAME OVER, to white
inline constexpr char name_backspace = '\b';

// decomp: s_buttonLetters; 0 where there is no button
inline constexpr char name_button_letters[name_buttons] = {
    0,   0,   ' ', 'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J', 'K', 'L', 'M',
    'N', 'O', 'P', 'Q', 'R', 'S', 'T', 'U', 'V', 'W', 'X', 'Y', 'Z', '!', '&', '-',
    '.', '?', '@', '9', '8', '7', '6', '5', '4', '3', '2', '1', '0', '\b', 0,  0,
};

enum class NameState : std::uint8_t {
    load,    // stage 199 comes in
    ready,   // the ball drops, the camera looks round (submode_game_nameentry_ready_main)
    play,    // rolling onto the letters (ev_name_entry_main states 4-6)
    ranking, // the table, A to close it (states 8-10)
    over,    // GAME OVER, to white, then the menus
    gone,    // nobody took a place: GAME OVER over the staff roll's white, then the menus
};

// one button. decomp: struct Stobj (SOT_NAMEENT_BTN) and struct NameEntryButton's colour
struct NameButton {
    Vec3 offset; // localPos less where it rests (unkA8)
    Vec3 vel;    // unk64
    float color[3];
    std::int8_t counter;
    std::uint8_t solid; // STOBJ_FLAG_TANGIBLE
    std::uint8_t pad[2];
};

// a player's name. decomp: s_nameEntry's name, cursorPos and unk10
struct NameRow {
    char name[4];
    std::int8_t cursor; // -2 waiting, -1 the letters lighting, 0-3 the next letter
    std::uint8_t state; // name_row_*
    std::uint8_t place; // 0-4 in its machine's table
    std::uint8_t camera; // 0 round the ball (camera_func_36), 1 from the goal (camera_func_37)
};
inline constexpr std::uint8_t name_row_out = 0;      // didn't rank: no ball
inline constexpr std::uint8_t name_row_entering = 1;
inline constexpr std::uint8_t name_row_done = 2;     // goal or time

struct NameEntry {
    NameButton buttons[name_buttons];
    NameRow rows[8];
    std::int16_t timer;   // modeCtrl.submodeTimer, then s_nameEntry.counter
    std::int16_t counter; // s_nameEntry.counter in the drop
    std::uint16_t steps;  // in this state
    std::uint16_t anim;   // globalAnimTimer: the buttons' flashing
    NameState state;
    std::uint8_t pad[3];
};

// the world counts where a button rests: around the middle at 17.5
Vec3 name_button_rest(int button);
// decomp: (s16)(-65536 * (0.5 + i) / 48)
int name_button_yaw(int button);
// those with a place go to stage 199; with none, GAME OVER over white
struct World;
struct Stage;
void start_name_entry(World& world);
void step_name_entry(World& world, const Stage& stage);
bool name_entry_is_sound(const NameEntry& names);
