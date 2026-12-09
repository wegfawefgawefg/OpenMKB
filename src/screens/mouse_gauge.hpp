#pragma once
// Player 1's mouse on screen: in the tilt mode a small gauge of how far it is from the middle (the
// virtual stick), and in the look mode the wheel moving the camera in and out, with a bar while it does.
#include "screens/draw.hpp"

struct State;

struct MouseShow {
    float gauge = 0;          // how much the tilt gauge shows, 0 to 1
    float distance = 0;       // the camera distance as drawn, eased to the setting's (percent; 0 till first set)
    float distance_shown = 0; // how much its bar shows, 0 to 1
    float distance_seconds = 0; // since the wheel last turned it
    bool distance_unsaved = false;
};

// the wheel, while playing in the look mode; the eased distance into the view. Every frame
void step_mouse_show(State& state, float seconds);
// over one view, after its HUD: only the view of the seat that has the mouse
void draw_mouse_show(State& state, Canvas& canvas, int seat);
