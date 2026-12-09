#pragma once
// Prompts: a game action drawn as the button, key or stick of the device a seat plays with now
// (src/input/prompts.hpp says which), in the pictures of glyphs.hpp. Words can carry them inline:
//   "{accept} Choose  {back} Back"
// tokens: {accept} {back} {pause} {retry} {move} {spin_left} {spin_right} {look}, {pad:N} for SDL gamepad
// button N on the seat's pad, {key:N} for scancode N. Lay out by prompt_words_width, not text_width.
#include "screens/draw.hpp"
#include "screens/text.hpp"

#include <string_view>

// 24 high at scale 1
float prompt_width(const Canvas& canvas, int seat, Action action);
// look.x, look.y, look.align, look.scale_y (scale_x follows it) and the colour's alpha are used
void draw_prompt(Canvas& canvas, int seat, Action action, const Look& look);

// words in Font::text with the originals' shadow (as draw_words), the tokens as pictures; one line
float prompt_words_width(const Canvas& canvas, int seat, std::string_view text, float scale);
// most > 0: squeezed across to fit that width
void draw_prompt_words(Canvas& canvas, int seat, std::string_view text, float x, float y, Align align,
                       Colour colour, float scale, float most = 0);

// the line along the bottom of a menu that says which buttons do what
void draw_footer(Canvas& canvas, std::string_view text);

// every picture, for a capture (--glyphs)
void draw_glyph_sheet(Canvas& canvas);
