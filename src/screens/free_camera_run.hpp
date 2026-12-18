#pragma once
// The free camera at this machine: when it may open, its keys, buttons and mouse, and its line of
// prompts. The camera itself is view/free_camera.hpp. It's this machine's alone and never touches the
// World: alone it stands the world still (a scene goes on unless held); in a party it opens only
// while none of this machine's balls is in play, so it can't scout.
#include <SDL3/SDL.h>

struct State;
struct Canvas;

// a scene plays here (Story's, game 1's ending, the theatre's): the free camera leaves it running
bool free_camera_scene(const State& state);
// it may be on now
bool free_camera_allowed(const State& state);
// an event's keys and buttons for it; true if it took the event (the mouse's moves while it's on)
bool free_camera_event(State& state, const SDL_Event& event);
// once a frame, after the events: open, leave, fly. Its controls are kept from the game while it's on
void run_free_camera(State& state, float seconds);
// alone, the world stands while it's on, unless a scene plays and isn't held
bool free_camera_holds_world(const State& state);
// on, from the pause menu's row: the menu closes, and leaving comes back to it
void open_free_camera(State& state, bool from_pause);
void close_free_camera(State& state);
// its line of prompts, at the bottom
void draw_free_camera_prompt(State& state, Canvas& canvas);
