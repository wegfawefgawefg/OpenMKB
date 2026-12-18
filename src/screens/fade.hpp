#pragma once
// The whole window fading to a colour (black, white) or back from it, over everything, with the
// music going down with it when asked. A screen's logic starts one; it steps on the game's 60 Hz
// steps (main.cpp: the world's, or the pause menu's way out) and is drawn between them. decomp2: sprite.c start_screen_fade,
// u_draw_screen_fade_mask; sound.c g_fade_track_volume
#include "render/frame.hpp"

struct Canvas;

enum class FadeKind : unsigned char {
    none,
    in,   // from the colour to the picture
    out,  // from the picture to the colour
    hold, // the colour, till a fade in (decomp2: FADE_UNK2 after a fade out)
};

struct ScreenFade {
    FadeKind kind = FadeKind::none;
    Colour colour = {0, 0, 0, 1};
    int timer = 0, timer_max = 0;
    float part = 0;         // of the next step, drawn between
    bool music = false;     // the music goes down as it goes out (and up as it comes back)
    float music_least = 0;  // and as far as this, 0-1
    int held_screen = -1;   // World::screen when it went to hold, for whoever fades it back in
    int back_in = 30;       // and how many steps it comes back in over then
};

// decomp2: start_screen_fade. An in only takes the colour of the fade before it
void start_screen_fade(ScreenFade& fade, FadeKind kind, Colour colour, int steps, bool music = false);
// `steps` of 60 Hz taken this frame, `part` of the next one; `screen` the World::screen seen now
void step_screen_fade(ScreenFade& fade, int steps, float part, int screen);
// how much of the colour covers the picture now, 0-1
float screen_fade_amount(const ScreenFade& fade);
// what the music is turned to, 0-1
float screen_fade_music(const ScreenFade& fade);
// over everything drawn so far, the whole window. decomp2: u_draw_screen_fade_mask
void draw_screen_fade(const ScreenFade& fade, Canvas& canvas);
