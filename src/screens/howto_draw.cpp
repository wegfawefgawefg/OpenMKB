// Game 2's how-to pages drawn: the tinted backing, the title bar, the page arrows and hints, the
// controller with its tooltips, and up to three rules pages. decomp2: help.c sprite_how_to_disp,
// g_how_to_sprite_draw_controller_tooltips, g_how_to_sprite_draw_rules_page
#include "screens/howto.hpp"
#include "screens/howto_text.hpp"

#include "screens/draw.hpp"
#include "screens/text.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

// one nlSprPut: x, y its top left (or middle), its picture's size times zm
struct HowSprite {
    int number = 0; // the original's: 0xC00 on bmp_how.tpl, under 0x100 bmp_com.tpl
    float x = 0, y = 0;
    float zm_x = 1, zm_y = 1;
    bool centre = false;
    std::uint32_t colour = 0xFFFFFF;
    float alpha = 1;
    float turn = 0; // degrees, clockwise
    float u0 = 0, u1 = 1;
    bool flip = false;
    std::uint32_t add = 0;
};

static Colour colour_of(std::uint32_t colour, float alpha) {
    return rgb(static_cast<int>(colour >> 16 & 0xFF), static_cast<int>(colour >> 8 & 0xFF),
               static_cast<int>(colour & 0xFF), alpha);
}

static void put(Canvas& canvas, const HowSprite& s) {
    const Bitmap bitmap = static_cast<Bitmap>((s.number >> 8) == 0xC ? (bank_how2 << 8) + (s.number & 0xFF)
                                                                      : (bank_com2 << 8) + s.number);
    const Picture picture = find_picture(canvas, bitmap);
    if (picture.width == 0 || s.zm_x == 0 || s.zm_y == 0) {
        return;
    }
    const float width = static_cast<float>(picture.width);
    const Part part = {s.u0 * width, 0, (s.u1 - s.u0) * width, static_cast<float>(picture.height)};
    Look look;
    look.x = s.x;
    look.y = s.y;
    look.align = s.centre ? Align::centre : Align::left_top;
    look.scale_x = width * s.zm_x / part.width;
    look.scale_y = s.zm_y;
    look.turn = s.turn;
    look.flip_x = s.flip;
    look.colour = colour_of(s.colour, s.alpha);
    look.add = colour_of(s.add, 0);
    draw_bitmap_part(canvas, bitmap, part, look);
}

// textdraw_print_and_fit_to_width: squeezed across when wider than `most`
static void words(Canvas& canvas, std::string_view text, float x, float y, Align align, Colour colour,
                  float sx, float sy, float most = 0) {
    const float width = text_width(Font::text2, text) * sx;
    if (most > 0 && width > most) {
        sx *= most / width;
    }
    draw_text(canvas, Font::text2, text, {.x = x, .y = y, .align = align, .scale_x = sx, .scale_y = sy, .colour = colour});
}

static float degrees_of(float dx, float dy) {
    return std::atan2(dx, dy) * 180 / 3.14159265f;
}

// a line from x0, y0 by dx, dy with an arrow head at its end
static void draw_arrow(Canvas& canvas, float x0, float y0, float dx, float dy, float head_x, float head_y,
                       std::uint32_t colour, float alpha) {
    const float turn = -degrees_of(dx, dy);
    put(canvas, {.number = 0xC2B, .x = x0 + 0.5f * dx, .y = y0 + 0.5f * dy + 10, .zm_y = 0.125f * std::sqrt(dx * dx + dy * dy),
                 .centre = true, .colour = colour, .alpha = alpha, .turn = turn});
    put(canvas, {.number = 0xC2A, .x = head_x, .y = head_y + 10, .centre = true, .colour = colour, .alpha = alpha,
                 .turn = turn + 180});
}

// baseball and tennis use their own tooltips. -1 for none
static int tip_index(const HowTo& howto, int index) {
    if (howto.game_type == 15 || howto.game_type == 16) {
        index = index == 0x22 ? 1 : index + 0x11;
    }
    return index >= 0 && index < 72 ? index : -1;
}

static void draw_tip_plate(Canvas& canvas, int index, float scale, float alpha) {
    const HowTip& tip = how_tips[index];
    const HowButton& button = how_buttons[std::clamp(tip.button, 0, 25)];
    float x = static_cast<float>(tip.x);
    x += 0.05f * (244 - x);
    const float y = static_cast<float>(tip.y) + 10;
    const std::uint32_t add = index == 42 ? 0x200080 : index == 43 ? 0x80 : index == 44 ? 0x400080 : 0;
    put(canvas, {.number = button.bitmap, .x = x - 11.4f, .y = y, .zm_x = 1.15f, .zm_y = scale, .add = add});
    if (alpha < 0.01f) {
        return;
    }
    for (int line = 0; line < 18 && tip.lines[line] != nullptr; ++line) {
        // the heading is the player's own button now: a picture, drawn bigger than the name was
        const bool button_heading = line == 0 && tip.lines[0][0] == 'p' && tip.lines[0][1] == '/';
        const float size = button_heading ? 0.75f : line == 0 ? 0.541666f : 0.58f;
        const Colour colour = line == 0 ? rgb(255, 255, 255, alpha) : rgb(0, 0, 0, alpha);
        words(canvas, tip.lines[line], 76 + x, y + button.line_y[line] - (button_heading ? 3.0f : 0.0f),
              Align::centre_top, colour, button_heading ? size : 0.8f * size, size, 165);
    }
}

static void draw_tip_arrows(Canvas& canvas, int index, float alpha) {
    const HowArrow& arrow = how_arrows[index];
    if (alpha < 0.01f || arrow.colour == 0) {
        return;
    }
    const float x0 = arrow.x0 + 0.15f * (320 - arrow.x0);
    const float dy = arrow.y1 - arrow.y0;
    draw_arrow(canvas, x0, arrow.y0, arrow.x1 - x0, dy, arrow.x1, arrow.y1, arrow.colour, alpha);
    // both sticks: a second arrow 140 to the right; two buttons get a fixed one
    if (index == 0x16 || index == 0x2A || index == 0x2F || index == 0x3C) {
        draw_arrow(canvas, x0, arrow.y0, 140 + arrow.x1 - x0, dy, 140 + arrow.x1, arrow.y1, arrow.colour, alpha);
    } else if (index == 0x25 || index == 0x40) {
        const bool right = index == 0x25;
        draw_arrow(canvas, x0, arrow.y0, right ? 70.0f : -70.0f, right ? 21.0f : 36.0f, right ? 390.0f : 250.0f, 161,
                   arrow.colour, alpha);
    }
}

// decomp2: g_how_to_sprite_draw_controller_tooltips
static void draw_tips(Canvas& canvas, const HowTo& howto, int set, float scale, float alpha) {
    if (scale <= 0) {
        return;
    }
    // the arrows first: they are behind the plates (decomp2: their z is the plates' + 0.001)
    const signed char* list = how_tip_lists[howto.game_type + set * 17];
    for (int pass = 0; pass < 2; ++pass) {
        for (int i = 0; list[i] != -1; ++i) {
            const int index = tip_index(howto, list[i]);
            if (index < 0) {
                continue;
            }
            if (pass == 0) {
                draw_tip_arrows(canvas, index, alpha);
            } else {
                draw_tip_plate(canvas, index, scale, alpha);
            }
        }
    }
}

// rows that start with a picture's frame; the others go on from the row above
static bool icon_row(int section, int row) {
    return section == 0 || ((section == 3 || section == 5 || section >= 103) && row == 0) ||
           (section == 6 && (row == 0 || row == 3));
}

// the row's picture, by the original's number: -1 none, 0 the row's number
static int row_icon(const HowTo& howto, int section, int row, int set) {
    if (section == 0 || (howto.game_type == 15 && row == 0)) {
        return how_faces_a[set][row];
    }
    if (howto.game_type == 15) {
        return how_party_icons[std::min(section, 4) - 3][row];
    }
    if (section >= 100) {
        return how_rows3_icons[section - 100][row];
    }
    return how_rows2_icons[section][row];
}

static HowLine row_text(const HowTo& howto, int section, int at) {
    const HowRules* rules = howto.game_type >= 15 ? &how_party_rules[howto.game_type - 15]
                            : section == 0        ? &how_rules[howto.game_type]
                            : section >= 100      ? &how_rules3[howto.game_type]
                                                  : &how_rules2[howto.game_type];
    if (at < 0 || at >= rules->count) {
        return {nullptr, nullptr};
    }
    HowLine line = rules->rows[at];
    // decomp2: sprite_how_to_disp rewrites tennis's deuce row from the setting
    if (howto.game_type == 16 && at == 4) {
        line = howto.mode == 0 ? HowLine{"If both players win the determined number of games,",
                                         "you will continue play until the difference is 2 games"}
                               : HowLine{"If both players get the determined number of the games, you",
                                         "will have a tie break. The player who gets the last game wins."};
    }
    return line;
}

// decomp2: g_how_to_sprite_draw_rules_page
static void draw_rules(Canvas& canvas, const HowTo& howto, const HowMotion& m, int section, int rows, int per_page,
                       int set, int page) {
    for (int row = 0; row < rows; ++row) {
        const float row_y = how_row_y[rows][row];
        // the pages to the sides go far enough to be off a wide screen too
        const float away = 640 * std::max(1.0f, screen_spread(canvas)) / std::max(canvas.zoom, 0.1f);
        float x = 42;
        float y = row_y;
        if (section == 0) {
            y += 400 * m.rules_slide / std::max(canvas.zoom, 0.1f); // off a small UI scale's screen too
        } else if (section >= 100) {
            x -= away * m.rules3_slide;
        } else {
            x += away * m.rules2_slide;
        }
        const std::uint32_t colour = section == 0      ? how_row_colours[row]
                                     : section >= 100 ? how_rows3_colours[section - 100][row]
                                                      : how_rows2_colours[section][row];
        const float scale = rows == 6 ? 0.86666f : 1;
        const float grow = section == 0 ? m.rules_scale : 1;
        // the bar: its left end, its middle stretched, its right end
        const bool framed = icon_row(section, row);
        put(canvas, {.number = 0xC01, .x = x, .y = y, .zm_x = 0.333333f, .zm_y = scale, .colour = colour,
                     .u0 = framed ? 0 : 0.333333f, .u1 = framed ? 0.333333f : 0.666666f});
        put(canvas, {.number = 0xC01, .x = 32 + x, .y = y, .zm_x = grow * 14.775f * 0.99401f * 1.046875f * 0.333333f,
                     .zm_y = scale, .colour = colour, .u0 = 0.333333f, .u1 = 0.666666f});
        put(canvas, {.number = 0xC01, .x = 32 + x + 491.99704f * grow, .y = y, .zm_x = 0.333334f, .zm_y = scale,
                     .colour = colour, .u0 = 0.666666f, .u1 = 1});
        y += 2;
        if (framed) {
            put(canvas, {.number = 0xC02, .x = 3 + x, .y = y, .zm_x = scale, .zm_y = scale});
        }

        // the face, picture or number
        int icon = row_icon(howto, section, row, set);
        float ix = 3 + x;
        float iy = y + (rows == 6 ? 6 : 7);
        const float text_y = iy;
        float zx = 0.4f * scale, zy = 0.26f * scale;
        if (section != 0 && icon != 15) {
            ix += 3;
            zx = zy = howto.game_type == 15 ? 0.6875f : 1;
            if (howto.game_type != 15) {
                switch (section) {
                case 1:
                case 101:
                    ix += row > 0 ? 3 : 2;
                    iy -= row == 0 ? 2 : 0;
                    break;
                case 2:
                    ix += row > 0 ? 4 : 2;
                    iy -= row == 0 ? 2 : 0;
                    break;
                case 3: iy -= 3; break;
                case 5:
                case 105: iy -= 1; break;
                case 6:
                case 103: ix += 4; break;
                default: break;
                }
            }
        }
        if (icon > 0) {
            if (section == 0 || icon == 15) {
                // the faces blink, each row on its own beat
                switch ((((canvas.tick >> 2) + static_cast<unsigned>(row) * 4) & 0xF)) {
                case 10:
                case 15: icon = how_faces_b[set][row]; break;
                case 11:
                case 14: icon = how_faces_c[set][row]; break;
                case 12:
                case 13: icon = how_faces_d[set][row]; break;
                default: icon = how_faces_a[set][row]; break;
                }
            }
            put(canvas, {.number = icon, .x = ix, .y = iy, .zm_x = zx, .zm_y = zy});
        } else if (icon == 0) {
            words(canvas, std::to_string(row + 1), 16 + 9 + ix, 4 + iy, Align::centre_top, rgb(0, 0, 0), 1.3f, 1.3f);
        }

        // its two lines
        const float alpha = section == 0 ? m.rules_alpha : 1;
        const float tx = 3 + x;
        if (alpha < 0.01f || tx < -away + 90 || tx > away - 40 || text_y > 480) {
            continue;
        }
        const HowLine line = row_text(howto, section, row + per_page * page);
        const Colour ink = rgb(255, 255, 192, alpha);
        const float left = tx + (rows == 6 ? 50 : 56);
        if (line.first != nullptr) {
            words(canvas, line.first, left, text_y - 1, Align::left_top, ink, 0.68f, 0.7f, 482);
        }
        if (line.second != nullptr) {
            words(canvas, line.second, left, text_y + (rows == 6 ? 16 : 21), Align::left_top, ink, 0.68f, 0.7f, 482);
        }
    }
}

static HowMotion between(const HowMotion& a, const HowMotion& b, float t) {
    const auto mix = [t](float from, float to) { return from + (to - from) * t; };
    return {mix(a.slide, b.slide),           mix(a.frame_x, b.frame_x),         mix(a.frame_y, b.frame_y),
            mix(a.pad, b.pad),               mix(a.tips1_scale, b.tips1_scale), mix(a.tips1_alpha, b.tips1_alpha),
            mix(a.tips2_scale, b.tips2_scale), mix(a.tips2_alpha, b.tips2_alpha), mix(a.rules_scale, b.rules_scale),
            mix(a.rules_slide, b.rules_slide), mix(a.rules_alpha, b.rules_alpha), mix(a.rules2_slide, b.rules2_slide),
            mix(a.rules3_slide, b.rules3_slide)};
}

// decomp2: sprite_how_to_disp's page for the first rules page, its rows and face set
static void first_rules(const HowTo& howto, int& rows, int& per_page, int& set, int& page) {
    const bool menu = howto.from_menu;
    const int shown = howto.shown_page;
    rows = 4;
    per_page = 4;
    page = 0;
    set = howto.game_type == 0 || howto.game_type == 8 ? 1 : 0;
    switch (howto.game_type) {
    case 3:
        page = !menu ? howto.mode : shown > 0 ? std::min(shown - 1, 2) : 0;
        break;
    case 4:
        page = !menu ? howto.mode : shown > 0 ? std::min(shown - 1, 1) : 0;
        break;
    case 6:
        page = !menu ? howto.mode : shown > 1 ? std::min(shown - 2, 3) : 0;
        break;
    case 7: {
        static constexpr int pages[5] = {0, 3, 4, 2, 1};
        page = !menu ? howto.mode : shown > 0 ? pages[std::min(shown - 1, 4)] : 0;
        per_page = 5;
        if (page != 1) {
            rows = 5;
            set = 2;
        }
        break;
    }
    case 8:
        page = !menu ? howto.mode : shown > 1 ? shown - 1 : 0;
        break;
    case 10:
        page = !menu ? howto.mode : shown > 0 ? std::min(shown - 1, 2) : 0;
        set = 3;
        per_page = 5;
        rows = page != 2 ? 5 : 4;
        break;
    case 12:
        page = !menu ? howto.mode : shown > 0 ? shown - 1 : 0;
        per_page = 5;
        rows = page != 2 ? 5 : 4;
        break;
    case 9:
        rows = per_page = 6;
        break;
    case 13:
        page = !menu ? howto.mode : shown > 0 ? std::min(shown - 1, 1) : 0;
        per_page = 6;
        rows = page == 0 ? 6 : 5;
        break;
    case 15:
        rows = per_page = 5;
        break;
    case 16:
        rows = 6;
        break;
    default: break;
    }
}

// decomp2: sprite_how_to_disp
void draw_howto(Canvas& canvas, const HowTo& howto) {
    const HowMotion m = between(howto.last, howto.now, std::clamp(howto.pending, 0.0f, 1.0f));

    // the backing, tinted, and the title bar
    // as wide as the screen, which a wide one is more than the original's
    const float wide = std::max(1.0f, screen_spread(canvas)) / std::max(canvas.zoom, 0.1f);
    put(canvas, {.number = 0x4B, .x = 320.1f, .y = 240.1f, .zm_x = m.frame_x * wide,
                 .zm_y = m.frame_y / std::max(canvas.zoom, 0.1f), .centre = true,
                 .colour = 0xC0C030, .alpha = 0.6666f});
    const float bar_y = 22 - 56 * m.slide;
    put(canvas, {.number = 0xC00, .x = 112, .y = bar_y});
    if (howto.page_count != 0) {
        const char* title = how_titles[howto.game_type][std::clamp(howto.title, 0, 7)];
        if (title != nullptr) {
            words(canvas, title, 322, 17 + bar_y, Align::centre_top, rgb(0, 0, 0, 0.5f), 1, 1, 384);
            words(canvas, title, 320, 15 + bar_y, Align::centre_top, rgb(255, 128, 0), 1, 1, 384);
        }
    }
    char pages[32];
    std::snprintf(pages, sizeof pages, "%d/%d\npages", howto.page + 1, howto.page_count);
    words(canvas, pages, 550, 15 + bar_y, Align::centre_top, rgb(0, 0, 0), 0.5f, 0.5f, 34);

    // the page arrows, Back and Next
    const float back_x = 44 - 40 * m.slide, next_x = 596 + 40 * m.slide;
    put(canvas, {.number = 0xC27, .x = back_x, .y = 46, .centre = true});
    words(canvas, "Back", back_x, 78, Align::centre, rgb(0, 0, 0), 0.6f, 0.6f, 45);
    put(canvas, {.number = 0xC27, .x = next_x, .y = 46, .centre = true, .flip = true});
    words(canvas, "Next", next_x, 78, Align::centre, rgb(0, 0, 0), 0.6f, 0.6f, 45);

    // the hints at the bottom: the player's own stick and B
    const float move_width = text_width(Font::text2, "Movement") * 0.8f;
    const float move_x = 20 - (20 + move_width) * m.slide;
    words(canvas, "p/LEVER/a/", move_x, 440, Align::left_top, rgb(255, 255, 255), 0.8f, 1);
    words(canvas, "Movement", 30 + move_x, 440, Align::left_top, rgb(0, 0, 0), 0.8f, 1);
    const float back_width = text_width(Font::text2, "Return") * 0.8f;
    const float return_x = 620 - back_width + (20 + back_width) * m.slide;
    words(canvas, "Return", return_x, 440, Align::left_top, rgb(0, 0, 0), 0.8f, 1);
    words(canvas, "p/BUTTON_B/a/", return_x - 28, 440, Align::left_top, rgb(255, 255, 255), 0.8f, 1);
    if (howto.page_count == 0) {
        return;
    }

    // the controller, spinning in, and its tooltips
    put(canvas, {.number = 0xC28, .x = 320, .y = 264, .zm_x = m.pad, .zm_y = m.pad, .centre = true,
                 .turn = -360 * (1 - m.pad)});
    draw_tips(canvas, howto, 0, m.tips1_scale, m.tips1_alpha);
    draw_tips(canvas, howto, 1, m.tips2_scale, m.tips2_alpha);

    // the rules pages: the first, then the ones from the right and from the left
    int rows = 4, per_page = 4, set = 0, page = 0;
    first_rules(howto, rows, per_page, set, page);
    draw_rules(canvas, howto, m, 0, rows, per_page, set, page);
    int section = 0;
    page = 0;
    switch (howto.game_type) {
    case 3: section = 1; rows = per_page = 5; break;
    case 4: section = 2; rows = per_page = 4; break;
    case 5: section = 3; rows = per_page = 6; break;
    case 9: section = 5; rows = per_page = 4; break;
    case 10: section = 4; rows = per_page = 5; break;
    case 13: section = 6; rows = per_page = 4; break;
    case 15: section = 3; rows = per_page = 5; page = 1; break;
    default: break;
    }
    if (section != 0) {
        draw_rules(canvas, howto, m, section, rows, per_page, set, page);
    }
    section = 0;
    page = 0;
    switch (howto.game_type) {
    case 3: section = 101; rows = per_page = 5; break;
    case 9: section = 105; rows = per_page = 4; break;
    case 15: section = 104; rows = per_page = 5; page = 2; break;
    default: break;
    }
    if (section != 0) {
        draw_rules(canvas, howto, m, section, rows, per_page, set, page);
    }
}
