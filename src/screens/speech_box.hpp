#pragma once
// Game 1's text box: white, round, a tail under it pointing down at who speaks, black letters
// typed in two a step. It grows in over 30 steps, shrinks away over 30. decomp: textbox.c
// (TEXTBOX_STYLE_CENTER_DOWN), drawn by the screens that use it from their own clocks.
#include "screens/draw.hpp"

#include <span>
#include <string>

enum class SpeechPhase : std::uint8_t {
    none,
    opening, // growing in; no letters yet
    shown,   // the letters typed in
    closing, // the letters fading, then the box shrinking
};

struct SpeechBox {
    float x = 320, y = 200; // the tail's tip is about 18 below y
    int rows = 2;
    std::span<const std::string> lines;
    SpeechPhase phase = SpeechPhase::none;
    float steps = 0;   // into the phase
    int typed = -1;    // letters typed in all told, -1 for all
    bool two = false;  // game 2's: its window pieces and letters
    bool up = false;   // under who speaks, the tail on top pointing up (TEXTBOX_STYLE_CENTER_UP)
    bool spiky = false; // TEXTBOX_STYLE_SPIKY's pieces
    bool plain = false; // TEXTBOX_STYLE_PLAIN: no tail, the letters about y
    bool thin = false;  // TEXTBOX_STYLE_THIN_BORDER: plain, its edges half as thick
    float width = 0;    // the letters' room, 0 for the widest line's (a line wider is squeezed)
    float scroll = 0;   // TEXTBOX_STATE_SCROLL: the letters gone up so far, the first row fading
};

// letters typed after `steps` of showing, `each` a step (game 1 two, game 2 one), a line at a time.
// decomp: update_textbox
int speech_typed(std::span<const std::string> lines, int steps, int each = 2);
// decomp: draw_textbox
void draw_speech_box(Canvas& canvas, const SpeechBox& box);
