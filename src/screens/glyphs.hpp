#pragma once
// The buttons' pictures for prompts, every kind of pad's, in the look of the disc's own GameCube
// ones (bmp_com_icon_button: glossy round buttons, black letters ringed in white, grey bars for
// L and R). They are painted from shapes and the disc's text font when first drawn, four times the
// size the screen needs, with mipmaps, so they stay sharp at any UI scale (bank_glyphs).
#include "screens/draw.hpp"

#include <cstdint>

enum class GlyphCell : std::uint8_t {
    // GameCube
    gc_a, gc_b, gc_x, gc_y, gc_z, gc_l, gc_r, gc_start, gc_stick, gc_dpad, gc_c_stick,
    // Xbox
    xb_a, xb_b, xb_x, xb_y, xb_lb, xb_rb, xb_lt, xb_rt, xb_view, xb_menu,
    // PlayStation
    ps_cross, ps_circle, ps_square, ps_triangle, ps_l1, ps_r1, ps_l2, ps_r2, ps_share, ps_create, ps_options,
    ps_touchpad,
    // Nintendo
    nt_a, nt_b, nt_x, nt_y, nt_l, nt_r, nt_zl, nt_zr, nt_plus, nt_minus,
    // Steam Deck
    dk_a, dk_b, dk_x, dk_y, dk_l1, dk_r1, dk_l2, dk_r2, dk_view, dk_menu,
    // a pad we don't know: where the button is
    gen_south, gen_east, gen_west, gen_north, gen_l1, gen_r1, gen_l2, gen_r2, gen_back, gen_start,
    // every pad but the GameCube's
    stick, stick_left_press, stick_right_press, dpad, home, other,
    // the keyboard: one key, stretched to its name
    keycap,
    mouse,
    count
};
inline constexpr int glyph_cells = static_cast<int>(GlyphCell::count);

// in the 640x480 screen's units at scale 1; every one is 24 high
float glyph_width(GlyphCell cell);
// the cell's part of bank_glyphs, in its pixels
Part glyph_part(GlyphCell cell);
// paints bank_glyphs' one picture (on any thread: it only reads the disc's font)
Texture paint_glyphs(const Disc& disc);
