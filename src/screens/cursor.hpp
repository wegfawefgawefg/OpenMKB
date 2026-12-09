#pragma once
// The mouse's cursor over the menus and the pages: the game's own (game 1's arrow with AiAi in his
// ball, game 2's pointing hand), or the system's arrow and hand. It shows while the mouse is what
// was used last, and never in play.
#include <SDL3/SDL.h>

struct State;
struct Canvas;

struct MouseCursor {
    SDL_Cursor* arrow = nullptr; // the system's, made when first wanted
    SDL_Cursor* hand = nullptr;
    SDL_Cursor* set = nullptr;
    bool system_shown = true; // SDL starts with it
    float roll = 0;  // AiAi's ball, degrees, while over something that takes a click
    float press = 0; // 0 to 1, while the button is down
    float tap = 0;   // the hand's finger, seconds of pointing
};

// over everything else, last; seconds since the last frame
void draw_cursor(State& state, Canvas& canvas, float seconds);
void cursor_stop(MouseCursor& cursor);
