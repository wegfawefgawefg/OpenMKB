#include "screens/cutscene_screen.hpp"

#include "screens/draw.hpp"
#include "screens/ui.hpp"
#include "screens/text.hpp"
#include "view/cutscene.hpp"

#include <algorithm>
#include <cmath>

// the whole window in a colour, by its alpha
static void cover(Canvas& canvas, Colour colour) {
    if (colour.a <= 0) {
        return;
    }
    draw_fill(canvas, 0, 0, 640, 480, colour);
    canvas.frame.sprites.back().stretch = true;
}

// decomp2: dialog.c dialogColors
static constexpr Colour letter_colours[9] = {
    {0, 0, 0, 1}, {0, 0, 1, 1}, {0, 1, 0, 1}, {0, 1, 1, 1}, {1, 0, 0, 1},
    {1, 0, 1, 1}, {1, 1, 0, 1}, {1, 1, 1, 1}, {1, 0.75f, 0, 1},
};
// font 3's line, and font 0x15's pieces
static constexpr float letter_line = 28, piece = 24;

// the widest line of the whole text, marks left out. decomp2: textbox_text_width
static float widest(const std::string& text) {
    std::string plain;
    float wide = 0;
    for (std::size_t at = 0; at <= text.size(); ++at) {
        if (at == text.size() || text[at] == '\n' || (text[at] == '\\' && at + 1 < text.size() && text[at + 1] == 'l')) {
            wide = std::max(wide, text_width(Font::text2, plain));
            plain.clear();
            at += at < text.size() && text[at] == '\\' ? 1 : 0;
            continue;
        }
        if (text[at] == '\\' && at + 1 < text.size()) {
            at += 2;
            while (at < text.size() && ((text[at] >= '0' && text[at] <= '9') || text[at] == '.')) {
                ++at;
            }
            --at;
            continue;
        }
        plain.push_back(text[at]);
    }
    return wide;
}

// how a window is placed: grown about the speaker's head, then turned and sized about its middle.
// decomp2: textbox_draw's matrix
struct WindowPlace {
    float grow, middle_x, middle_y, cos, sin, wide, high;
    Vec3 target;
};

static WindowPlace window_place(const CutsceneLine& line) {
    WindowPlace w;
    w.grow = line.scale2;
    w.target = line.target;
    w.middle_x = line.target.x + (line.pos.x - line.target.x) * w.grow;
    w.middle_y = line.target.y + (line.pos.y - line.target.y) * w.grow;
    const float a = static_cast<float>(static_cast<std::int16_t>(line.angle)) * (3.14159265f / 32768);
    w.cos = std::cos(a);
    w.sin = std::sin(a);
    w.wide = line.scale_x;
    w.high = line.scale_y;
    return w;
}

// a point of the window (the 640x480 screen before it is placed) where it is drawn
static void place_point(const WindowPlace& w, const CutsceneLine& line, float x, float y, float& out_x, float& out_y) {
    // about the head, then about the middle
    const float gx = line.target.x + (x - line.target.x) * w.grow, gy = line.target.y + (y - line.target.y) * w.grow;
    const float dx = (gx - w.middle_x) * w.wide, dy = (gy - w.middle_y) * w.high;
    out_x = w.middle_x + dx * w.cos - dy * w.sin;
    out_y = w.middle_y + dx * w.sin + dy * w.cos;
}

// a piece of font 0x15 with its top left at x, y, stretched
static void put_piece(Canvas& canvas, const WindowPlace& w, const CutsceneLine& line, char glyph, float x, float y,
                      float stretch_x, float stretch_y, const Look& base) {
    Look look = base;
    place_point(w, line, x, y, look.x, look.y);
    look.scale_x = stretch_x * w.grow * w.wide;
    look.scale_y = stretch_y * w.grow * w.high;
    draw_text(canvas, Font::box2, std::string(1, glyph), look);
}

// a window, its tail and its letters. decomp2: textbox_draw, dialog_draw_frame, dialog_draw_tail
static void draw_line(const CutsceneLine& line, Canvas& canvas) {
    if (line.scale_x <= 0 || line.scale_y <= 0 || line.scale2 <= 0) {
        return;
    }
    const WindowPlace w = window_place(line);
    const float turn = std::atan2(w.sin, w.cos) * 180 / 3.14159265f;
    const float width = line.box_width, height = letter_line * static_cast<float>(line.lines);
    const float left = line.pos.x - 0.5f * width, top = line.pos.y - 0.5f * height;
    const float right = left + width, bottom = top + height;
    // the frame: white, half see-through
    const Colour frame = {1, 1, 1, 0.5f};
    if (line.style != 0) {
        if (line.tail_shown) {
            // a triangle from the tip to the window's middle, as wide as a twentieth of the window
            const float reach = 0.05f * width;
            const float mx = line.pos.x, my = line.pos.y;
            const float tx = line.pos.x + line.tail_tip.x, ty = line.pos.y + line.tail_tip.y;
            float sx = mx - tx, sy = my - ty;
            const float far = std::sqrt(sx * sx + sy * sy);
            if (far > 0) {
                sx *= reach / far;
                sy *= reach / far;
                // the original draws it first and the window doesn't draw over it (both at one depth), so it is
                // seen once: here it stops at the edge of the window it enters
                const float base[2][2] = {{mx - sy, my + sx}, {mx + sy, my - sx}};
                const bool across = tx < left || tx > right;
                const bool down = ty < top || ty > bottom;
                const float enter_x = across ? ((tx < left ? left : right) - tx) / (mx - tx) : 0;
                const float enter_y = down ? ((ty < top ? top : bottom) - ty) / (my - ty) : 0;
                const bool by_x = enter_x > enter_y; // the side it comes in through
                const float edge = by_x ? (tx < left ? left : right) : (ty < top ? top : bottom);
                float corners[3][2];
                place_point(w, line, tx, ty, corners[0][0], corners[0][1]);
                for (int i = 0; i < 2; ++i) {
                    const float along = by_x ? base[i][0] - tx : base[i][1] - ty;
                    const float t = along != 0 ? std::clamp((edge - (by_x ? tx : ty)) / along, 0.0f, 1.0f) : 1;
                    place_point(w, line, tx + (base[i][0] - tx) * t, ty + (base[i][1] - ty) * t, corners[i + 1][0],
                                corners[i + 1][1]);
                }
                const std::size_t had = canvas.frame.sprites.size();
                draw_fill(canvas, corners[0][0], corners[0][1], 0, 0, frame);
                if (canvas.frame.sprites.size() == had) {
                    return;
                }
                Sprite& tail = canvas.frame.sprites.back();
                tail.shift[2] = corners[1][0] - corners[0][0];
                tail.shift[3] = corners[1][1] - corners[0][1];
                tail.shift[4] = tail.shift[6] = corners[2][0] - corners[0][0];
                tail.shift[5] = tail.shift[7] = corners[2][1] - corners[0][1];
            }
        }
        Look look;
        look.colour = frame;
        look.turn = turn;
        put_piece(canvas, w, line, 0x01, left - piece, top - piece, 1, 1, look);
        put_piece(canvas, w, line, 0x03, right, top - piece, 1, 1, look);
        put_piece(canvas, w, line, 0x0B, left - piece, bottom, 1, 1, look);
        put_piece(canvas, w, line, 0x0D, right, bottom, 1, 1, look);
        put_piece(canvas, w, line, 0x02, left, top - piece, width / piece, 1, look);
        put_piece(canvas, w, line, 0x0C, left, bottom, width / piece, 1, look);
        put_piece(canvas, w, line, 0x06, left - piece, top, 1, height / piece, look);
        put_piece(canvas, w, line, 0x08, right, top, 1, height / piece, look);
        put_piece(canvas, w, line, 0x07, left, top, width / piece, height / piece, look);
    }
    // the letters, in the frame (a line scrolled up out of it goes)
    const float first_y = top - letter_line * line.scroll;
    float pen = 0;
    int pen_line = -1;
    for (const CutsceneLetter& letter : line.letters) {
        if (letter.line != pen_line) {
            pen = 0;
            pen_line = letter.line;
        }
        const float advance = text_width(Font::text2, letter.glyph);
        if (letter.scale > 0 && letter.line >= static_cast<int>(line.scroll) &&
            letter.line < static_cast<int>(line.scroll) + line.lines + (line.scroll > static_cast<int>(line.scroll) ? 1 : 0)) {
            Look look;
            place_point(w, line, left + pen, first_y + letter_line * (static_cast<float>(letter.line) + 0.8f * (1 - letter.scale)),
                        look.x, look.y);
            look.scale_x = letter.scale * w.grow * w.wide;
            look.scale_y = letter.scale * w.grow * w.high;
            look.turn = turn;
            look.colour = letter_colours[std::clamp(letter.colour, 0, 8)];
            draw_text(canvas, Font::text2, letter.glyph, look);
        }
        pen += advance;
    }
}

void draw_cutscene_screen(Cutscene& cutscene, Canvas& canvas) {
    const float zoom = canvas.zoom;
    canvas.zoom = 1;
    // decomp2: scnplay_draw_obj SCNOBJ_FADE (sprite 0x4B over the screen)
    for (const Colour& colour : cutscene_fade_colours(cutscene)) {
        cover(canvas, colour);
    }
    for (CutsceneLine& line : cutscene.lines) {
        // decomp2: dialog_set_line: as wide as the text when the line gives no width
        line.box_width = line.width > 0 ? static_cast<float>(line.width) : widest(line.text);
        draw_line(line, canvas);
    }
    // decomp2: author_story_init's fade in from black, author_story_tick's out; an ending's out is to
    // white (author_ending_tick)
    const float white = cutscene.white && (cutscene.fading || cutscene.done) ? 1.0f : 0.0f;
    cover(canvas, {white, white, white, cutscene_fade(cutscene)});
    canvas.zoom = zoom;
}
