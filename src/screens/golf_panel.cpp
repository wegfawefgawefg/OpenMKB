// The shot panel, bottom left: the monkey's face, the club and the power bar.
// decomp: golf_draw_shot_panel, golf_draw_shot_panel_slide, golf_draw_shot_panel_leave,
// golf_draw_shot_type_picker
#include "screens/golf_hud.hpp"
#include "render/sprite_frame.hpp"
#include "screens/ui.hpp"

#include "world/world.hpp"

#include <algorithm>

// by club, putt first. decomp: spr_0370, spr_0050, spr_2D00, spr_04B0..spr_05A0
static constexpr Bitmap power_words[golf_clubs] = {bmp_glf_power_d, bmp_glf_power_c, bmp_glf_power_b,
                                                   bmp_glf_power_a};
static constexpr Bitmap power_bars[golf_clubs] = {bmp_glf_power_gauge_d, bmp_glf_power_gauge_c,
                                                  bmp_glf_power_gauge_b, bmp_glf_power_gauge_a};
static Colour reach_colour(int club) {
    static const int colours[golf_clubs] = {0x9999FF, 0x66FF66, 0xFF6600, 0xFF3333};
    const int c = colours[club];
    return rgb(c >> 16, (c >> 8) & 0xFF, c & 0xFF);
}

void draw_shot_panel(Canvas& canvas, const World& world, int player) {
    const Golfer& golfer = world.golf.golfers[player];
    // it slides up as the aim starts, and fades once the club swings (sliding off would run into
    // the view under this one)
    float dy = 0;
    float alpha = 1;
    switch (golfer.state) {
    case GolferState::aim: {
        const float t = std::max(0.0f, 1 - static_cast<float>(golfer.state_steps) / 15);
        dy = 60 * t * t;
        alpha = 1 - t;
        break;
    }
    case GolferState::wind_up:
    case GolferState::power:
        break;
    case GolferState::swing:
        alpha = std::max(0.0f, 1 - static_cast<float>(golfer.state_steps) / 30);
        if (alpha <= 0) {
            return;
        }
        break;
    default:
        return;
    }
    if (world.golf.game == Game::two) {
        // stretched with a wide screen in the original (no pivots): kept together about the face disc
        canvas.anchor = pivot_anchor(100);
        const Zoom was = canvas.zoom_about;
        canvas.zoom_about = Zoom::own;
        draw_shot_panel2(canvas, world, player, dy, alpha);
        canvas.anchor = 0;
        canvas.zoom_about = was;
        return;
    }
    const bool two = false;
    const int c = golfer.club;
    const int club = two ? (c < 3 ? 3 : c < 8 ? 2 : c < 12 ? 1 : 0) : std::min<int>(c, golf_clubs - 1);
    const Colour white = {1, 1, 1, alpha};
    Colour reach = reach_colour(club);
    reach.a = alpha;
    canvas.anchor = -1;
    // grown about the bottom left as one: each piece about its own place, put where the zoom puts it
    const float z = canvas.zoom;
    const Zoom about = canvas.zoom_about;
    canvas.zoom_about = Zoom::own;
    const auto px = [&](float x) { return x * z; };
    const auto py = [&](float y) { return 480 - (480 - y) * z; };
    draw_bitmap(canvas, bmp_glf_power_waku, {.x = px(148), .y = py(427 + dy), .colour = white});
    draw_bitmap(canvas, bmp_glf_face_base, {.x = px(76), .y = py(382 + dy), .colour = white});
    draw_bitmap(canvas, power_words[club], {.x = px(158), .y = py(431 + dy), .colour = white});
    draw_golf_tag(canvas, world, player, px(103), py(388 + dy), 1, alpha);
    // the bar: the club's colours as far as the power, and a banana every 14; while aiming, the
    // club's whole bar and no bananas (decomp: golf_draw_shot_type_picker)
    const Picture fill = find_picture(canvas, power_bars[club]);
    const bool aiming = golfer.state == GolferState::aim;
    const float power = aiming ? 0 : std::clamp(golfer.power, 0.0f, 1.0f);
    const float filled = aiming ? 1 : power;
    if (fill.width > 0 && filled > 0) {
        const float w = static_cast<float>(fill.width) * filled;
        draw_bitmap_part(canvas, power_bars[club], {0, 0, w, static_cast<float>(fill.height)},
                         {.x = px(242), .y = py(433 + dy), .colour = white});
    }
    for (int n = static_cast<int>(308 * power), x = 245; n > 0; n -= 14, x += 14) {
        const float part = static_cast<float>(std::min(n, 14));
        draw_bitmap_part(canvas, bmp_glf_power_banana, {0, 0, part, 16},
                         {.x = px(static_cast<float>(x)), .y = py(432 + dy), .colour = white});
    }
    draw_golf_face(canvas, world.players[player].monkey, golf_grade(world, player), px(117), py(420 + dy),
                   0.421875f, 0.28125f, alpha);
    // how far the club reaches: "80yd(S)"
    if (two) {
        draw_words(canvas, club_name2(c), px(94), py(449 + dy), Align::centre, reach, 0.55f * z);
    } else {
        draw_cell(canvas, bmp_glf_power_kyori_e, 1, 4, golf_clubs - 1 - club,
                  {.x = px(94), .y = py(441 + dy), .scale_x = 0.85f, .scale_y = 1, .colour = reach});
    }
    if (!two) {
        draw_bitmap_part(canvas, bmp_glf_score_shot, {0, 0, 12, 16},
                         {.x = px(135), .y = py(447 + dy), .scale_x = 0.64f, .scale_y = 0.8f, .colour = reach});
    }
    canvas.anchor = 0;
    canvas.zoom_about = about;
}
