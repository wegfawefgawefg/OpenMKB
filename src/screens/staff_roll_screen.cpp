// Game 1's staff roll's words and pictures: SUPER MONKEY BALL STAFF, READY, GO, the banana count,
// GOAL, the monkey level, the AV and SEGA logos and the copyright, and the fades from and to white.
// decomp: credits_draw (its sprites and sprite_printf), credits_init's and its fades.
#include "screens/staff_roll_screen.hpp"

#include "screens/bitmaps.hpp"
#include "screens/text.hpp"

#include <algorithm>
#include <cstdio>

static void cover(Canvas& canvas, float alpha) {
    if (alpha <= 0) {
        return;
    }
    Sprite& sprite = canvas.frame.sprites.emplace_back();
    sprite.width = 640;
    sprite.height = 480;
    sprite.colour = {1, 1, 1, std::min(alpha, 1.0f)};
    sprite.stretch = true;
}

static void words(Canvas& canvas, Font font, std::string_view text, float x, float y, Colour colour,
                  Align align = Align::left_top, float size = 1) {
    if (colour.a <= 0) {
        return;
    }
    Look look;
    look.x = x;
    look.y = y;
    look.align = align;
    look.scale_x = look.scale_y = size;
    look.colour = colour;
    draw_text(canvas, font, text, look);
}

static void picture(Canvas& canvas, Bitmap bitmap, float x, float y, float alpha, float size = 1) {
    if (alpha <= 0) {
        return;
    }
    Look look;
    look.x = x;
    look.y = y;
    look.align = Align::centre;
    look.scale_x = look.scale_y = size;
    look.colour.a = std::min(alpha, 1.0f);
    draw_bitmap(canvas, bitmap, look);
}

// before the start: the title dropping in, then READY and GO
static void draw_start(Canvas& canvas, float roll, int page) {
    const Colour cyan = rgb(0x75, 0xFF, 0xF3);
    if (roll < -40 && roll >= -85) {
        Colour staff = cyan;
        staff.a = roll < -60 ? 1.0f : 1.0f - (60 + roll) / 20;
        words(canvas, Font::asc_72x64, "STAFF", 140, 228, staff);
        Colour top = cyan;
        top.a = roll < -55 ? 1.0f : 1.0f - (55 + roll) / 15;
        const float super_y = std::min(-45 + 15 * (90 + roll), 150.0f);
        const float monkey_y = std::min(-50 + 18 * (90 + roll), 190.0f);
        words(canvas, Font::asc_72x64, "SUPER", 320, super_y, top, Align::centre, 0.6f);
        words(canvas, Font::asc_72x64, "MONKEY BALL", 320, monkey_y, top, Align::centre, 0.6f);
    }
    if (roll >= -30 && roll <= -10) {
        words(canvas, Font::asc_72x64, "READY", 140, 208, {1, 1, 1, roll < -20 ? 1.0f : 1.0f - (20 + roll) / 10});
    }
    if (page <= 1 && roll >= 0 && roll < 1) {
        words(canvas, Font::asc_72x64, "G", 248, 208, {1, 1, 1, 1});
        words(canvas, Font::asc_72x64, "O", 320, 208, {1, 1, 1, 1});
    }
}

// the monkey level, the logos and the copyright, by the steps since the goal
static void draw_after_goal(Canvas& canvas, const RollHud& hud, float since) {
    if (!hud.skipped && since >= 20 && since < 400) {
        const float in = since < 60 ? (since - 20) / 40 : 1.0f;
        words(canvas, Font::text, "Your Monkey Level", 183, 143, {0, 0, 0, in});
        words(canvas, Font::text, "Your Monkey Level", 180, 140, rgb(0xF7, 0xF3, 0x25, in));
    }
    if (!hud.skipped && since >= 50 && since < 400) {
        const float in = since <= 60 ? (since - 20) / 40 : 1.0f;
        const char* name = roll_level_names[roll_level(hud.score)];
        words(canvas, Font::text, name, 323, 203, {0, 0, 0, in}, Align::centre);
        words(canvas, Font::text, name, 320, 200, rgb(0xF7, 0xF3, 0x25, in), Align::centre);
    }
    if (since >= 540 && since <= 800) {
        float in = 1;
        if (since <= 580) {
            in = (since - 540) / 40;
        } else if (since >= 760) {
            in = (800 - since) / 40;
        }
        picture(canvas, bmp_end_av_02, 322, 210, in);
    }
    if (since >= 800 && since <= 1070) {
        const float in = since <= 840 ? (since - 800) / 40 : 1.0f;
        picture(canvas, bmp_end_segalogo, 320, 209, in);
        picture(canvas, bmp_com_copyright_02, 190, 365, in);
        words(canvas, Font::asc_8x16, "AMUSEMENT VISION, LTD./SEGA,2001", 205, 360, {1, 1, 1, in});
    }
}

void draw_staff_roll_screen(Canvas& canvas, const RollHud& hud, float alpha) {
    if (hud.done) {
        cover(canvas, 1);
        return;
    }
    const float by = hud.roll - hud.last_roll;
    const float roll = by > -1 && by < 1 ? hud.last_roll + by * alpha : hud.roll;
    const float since = static_cast<float>(hud.goal_steps) + alpha;
    // the middle words grow about the screen's middle, no bigger than at 100% (stage_hud.cpp's
    // middle_words): about the corners, STAFF and READY at x 140 grew from the left edge
    const float hud_zoom = canvas.zoom;
    const Zoom hud_about = canvas.zoom_about;
    canvas.zoom = std::min(hud_zoom, 1.0f);
    canvas.zoom_about = Zoom::centre;
    draw_start(canvas, roll, hud.page);
    if (roll >= 0) {
        if (roll >= 2900 && roll < 2930 && !hud.goal) {
            words(canvas, Font::asc_72x64, "GOAL", 176, 208, rgb(0x9E, 0xF8, 0xFF, (roll - 2900) / 10));
        }
        if (hud.goal) {
            draw_after_goal(canvas, hud, since);
        }
    }
    canvas.zoom = hud_zoom;
    canvas.zoom_about = hud_about;
    // the banana count, top left
    if (roll <= 3500 && (!hud.goal || since < 400)) {
        const float in = roll < -10 ? 0.0f : roll < 0 ? (10 + roll) / 10 : 1.0f;
        picture(canvas, bmp_com_banana_01, 40, 40, in, 0.35f);
        char digits[16];
        std::snprintf(digits, sizeof digits, "%d", hud.score);
        words(canvas, Font::text, digits, 65, 30, {0, 0, 0, in});
        words(canvas, Font::text, digits, 62, 30, hud.score >= 0 ? rgb(0xFD, 0xE9, 0x00, in) : rgb(0x6B, 0xFF, 0xF7, in));
    }
    // in from white over 27 steps (credits_init's fade of 30), out to white over 37 at the end
    const float steps = static_cast<float>(hud.steps) + alpha;
    cover(canvas, 1 - steps / 27);
    if (hud.goal && since >= roll_white_steps) {
        cover(canvas, (since - roll_white_steps) / 37);
    }
}
