#include "screens/icons.hpp"

#include <algorithm>

// game 2's white icons, 4 x 2 cells of 56x48
enum IconCell { cell_note, cell_replay, cell_numbers, cell_crown, cell_list, cell_pad, cell_points, cell_gift };

static void draw_cell(Canvas& canvas, int cell, float x, float y, float height, float alpha) {
    static constexpr float cell_width = 56, cell_height = 48;
    Look look;
    look.x = x;
    look.y = y;
    look.align = Align::centre;
    look.scale_x = look.scale_y = height / cell_height;
    look.colour.a = alpha;
    draw_bitmap_part(canvas, bmp2_sel_icons,
                     {static_cast<float>(cell % 4) * cell_width, static_cast<float>(cell / 4) * cell_height,
                      cell_width, cell_height},
                     look);
}

// a whole picture, as tall as asked, no wider than half again
static void draw_fitted(Canvas& canvas, Bitmap bitmap, float x, float y, float height, float alpha,
                        bool flip = false) {
    const Picture picture = find_picture(canvas, bitmap);
    if (picture.height == 0) {
        return;
    }
    Look look;
    look.x = x;
    look.y = y;
    look.align = Align::centre;
    look.scale_x = look.scale_y = std::min(height / static_cast<float>(picture.height),
                                           height * 1.5f / static_cast<float>(picture.width));
    look.colour.a = alpha;
    look.flip_x = flip;
    draw_bitmap(canvas, bitmap, look);
}

void draw_icon(Canvas& canvas, Icon icon, float x, float y, float height, int monkey, float alpha) {
    switch (icon) {
    case Icon::none:
        return;
    case Icon::video:
        draw_fitted(canvas, bmp2_sel_picture, x, y, height * 0.85f, alpha);
        return;
    case Icon::sound:
        draw_cell(canvas, cell_note, x, y, height, alpha);
        return;
    case Icon::controls:
        draw_cell(canvas, cell_pad, x, y, height, alpha);
        return;
    case Icon::enhancements:
        draw_fitted(canvas, bmp_rnk_mini_icon_star, x, y, height, alpha);
        return;
    case Icon::leaderboards:
        draw_cell(canvas, cell_crown, x, y, height, alpha);
        return;
    case Icon::party:
        draw_cell(canvas, cell_numbers, x, y, height, alpha);
        return;
    case Icon::monkey:
        draw_fitted(canvas, static_cast<Bitmap>(bmp2_sel_faces + (monkey & 3)), x, y, height, alpha);
        return;
    case Icon::options:
        draw_cell(canvas, cell_list, x, y, height, alpha);
        return;
    case Icon::rules:
        draw_cell(canvas, cell_gift, x, y, height, alpha);
        return;
    case Icon::find:
        draw_cell(canvas, cell_list, x, y, height, alpha);
        return;
    case Icon::invade:
        draw_fitted(canvas, bmp_com_icon_gol_angry01, x, y, height, alpha); // GonGon, cross
        return;
    case Icon::menu:
        draw_fitted(canvas, bmp_how_arrow, x, y, height * 0.85f, alpha);
        return;
    case Icon::play:
        draw_fitted(canvas, bmp_how_arrow, x, y, height * 0.85f, alpha, true);
        return;
    case Icon::skip:
        draw_fitted(canvas, bmp_how_arrow, x - height * 0.2f, y, height * 0.75f, alpha, true);
        draw_fitted(canvas, bmp_how_arrow, x + height * 0.2f, y, height * 0.75f, alpha, true);
        return;
    case Icon::retry: // rewind
        draw_fitted(canvas, bmp_how_arrow, x - height * 0.2f, y, height * 0.75f, alpha);
        draw_fitted(canvas, bmp_how_arrow, x + height * 0.2f, y, height * 0.75f, alpha);
        return;
    case Icon::quit:
        draw_fitted(canvas, bmp2_sel_cross, x, y, height * 0.7f, alpha);
        return;
    case Icon::players:
        draw_fitted(canvas, bmp2_sel_pads, x, y, height, alpha);
        return;
    case Icon::mode:
        draw_cell(canvas, cell_points, x, y, height, alpha);
        return;
    case Icon::balls:
        draw_fitted(canvas, bmp2_nml_ball, x, y - height * 0.2f, height * 0.55f, alpha);
        draw_fitted(canvas, bmp2_nml_ball, x - height * 0.27f, y + height * 0.2f, height * 0.55f, alpha);
        draw_fitted(canvas, bmp2_nml_ball, x + height * 0.27f, y + height * 0.2f, height * 0.55f, alpha);
        return;
    case Icon::glove:
        draw_fitted(canvas, bmp_how_item_fgt_big, x, y, height, alpha);
        return;
    case Icon::bump:
        draw_fitted(canvas, bmp2_nml_ball, x - height * 0.25f, y, height * 0.6f, alpha);
        draw_fitted(canvas, bmp2_nml_ball, x + height * 0.25f, y, height * 0.6f, alpha);
        return;
    case Icon::clock:
        draw_fitted(canvas, bmp2_nml_clock, x, y, height * 0.9f, alpha);
        return;
    case Icon::flag:
        draw_fitted(canvas, bmp_glf_miniflag, x, y, height * 0.9f, alpha);
        return;
    case Icon::target:
        draw_fitted(canvas, bmp_tgt_radar_target, x, y, height * 0.9f, alpha);
        return;
    case Icon::pins:
        draw_fitted(canvas, bmp_bwl_pins_base, x, y, height, alpha);
        return;
    case Icon::pool:
        draw_fitted(canvas, bmp_bil_miniball, x, y, height * 0.8f, alpha);
        return;
    case Icon::items:
        draw_fitted(canvas, bmp_how_item_rac_box, x, y, height, alpha);
        return;
    case Icon::laps:
        draw_fitted(canvas, bmp2_nml_ring, x, y, height * 0.9f, alpha);
        return;
    }
}
