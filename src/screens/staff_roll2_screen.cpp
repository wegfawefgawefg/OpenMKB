// Game 2's staff roll's words and pictures: READY and GO, the score and its banana, the side strips,
// GOAL, the result box and its lines, the monkey rating, the three pictures of the outro, and the
// fades. decomp2: staff_roll.c game_roll_draw_func, staff_roll_results_draw_*, fn_2_1C0E4,
// fn_2_1D368, fn_2_1D3D0, fn_2_1D574, fn_2_1D74C, fn_2_1E134
#include "screens/staff_roll2_screen.hpp"

#include "screens/banners.hpp"
#include "screens/bitmaps.hpp"
#include "screens/text.hpp"

#include <algorithm>
#include <cstdio>

static Bitmap com2(int index) {
    return static_cast<Bitmap>((bank_com2 << 8) + index);
}

static void cover(Canvas& canvas, Colour colour, float alpha) {
    if (alpha <= 0) {
        return;
    }
    Sprite& sprite = canvas.frame.sprites.emplace_back();
    sprite.width = 640;
    sprite.height = 480;
    sprite.colour = {colour.r, colour.g, colour.b, std::min(alpha, 1.0f)};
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

// font 3 with its shadow 3 px down and right
static void shadowed(Canvas& canvas, std::string_view text, float x, float y, Colour colour, Align align,
                     float size = 1) {
    words(canvas, Font::text2, text, x + 3, y + 3, {0, 0, 0, colour.a}, align, size);
    words(canvas, Font::text2, text, x, y, colour, align, size);
}

static void picture(Canvas& canvas, Bitmap bitmap, float x, float y, float alpha, float sx = 1, float sy = 1) {
    if (alpha <= 0) {
        return;
    }
    Look look;
    look.x = x;
    look.y = y;
    look.align = Align::centre;
    look.scale_x = sx;
    look.scale_y = sy;
    look.colour.a = std::min(alpha, 1.0f);
    draw_bitmap(canvas, bitmap, look);
}

// decomp2: fn_2_1D368: the result screen's fade out
static float result_alpha(float timer) {
    return timer >= 540.0f && timer <= 600.0f ? (timer - 600.0f) / -60.0f : 1.0f;
}

static const char* rank_name(std::int32_t score) {
    for (int i = 0; i < 60; ++i) {
        if (score >= roll2_ranks[i].score) {
            return roll2_ranks[i].name;
        }
    }
    return roll2_ranks[60].name;
}

// decomp2: staff_roll_results_draw_*: the box's lines
static void draw_result(Canvas& canvas, const Roll2Player& roll) {
    const float alpha = result_alpha(roll.timer);
    draw_ui_box(canvas, com2(0x5F), 320, roll.box_y, 1.3f, 1.5f, alpha);
    const Colour yellow = rgb(0xFD, 0xE9, 0x00, alpha);
    char line[64];
    if (roll.timer >= 60.0f) {
        if (roll.bananas >= 880) {
            std::snprintf(line, sizeof line, "You got all the bananas. +%d", 10000);
        } else if (roll.bananas == 0) {
            std::snprintf(line, sizeof line, "You got no bananas.");
        } else {
            std::snprintf(line, sizeof line, "You got %d bananas.", roll.bananas);
        }
        shadowed(canvas, line, 320, 130, yellow, Align::centre, 0.9f);
    }
    if (roll.timer >= 120.0f) {
        if (roll.bunches != 0 && roll.bunches >= 30) {
            std::snprintf(line, sizeof line, "You got all the big bananas.+%d", 100);
        } else if (roll.bunches == 0) {
            std::snprintf(line, sizeof line, "You got no big bananas.");
        } else {
            std::snprintf(line, sizeof line, "You got %d big bananas.", roll.bunches);
        }
        shadowed(canvas, line, 320, 160, yellow, Align::centre, 0.9f);
    }
    if (roll.timer >= 180.0f) {
        if (roll.stars >= roll2_stars && roll.stars != 0) {
            std::snprintf(line, sizeof line, "You got all the immortal stars. +%d", 100);
        } else if (roll.stars == 0) {
            std::snprintf(line, sizeof line, "You got no immortal stars.");
        } else {
            std::snprintf(line, sizeof line, "You got %d immortal stars.", roll.stars);
        }
        shadowed(canvas, line, 320, 190, yellow, Align::centre, 0.9f);
    }
    if (roll.timer >= 240.0f) {
        if (roll.letter_hits >= roll.letter_count) {
            std::snprintf(line, sizeof line, "You hit all the letters.+%d", 10000);
        } else if (roll.letter_hits == 0) {
            std::snprintf(line, sizeof line, "You did not hit a letter.+%d", 100);
        } else {
            std::snprintf(line, sizeof line, "You hit the letters %d times.", roll.letter_hits);
        }
        shadowed(canvas, line, 320, 220, yellow, Align::centre, 0.9f);
    }
    if (roll.timer >= 300.0f) {
        shadowed(canvas, "Your Monkey Rating", 320, 270, yellow, Align::centre);
        shadowed(canvas, rank_name(roll.final_score), 320, 300, yellow, Align::centre, 0.9f);
        std::snprintf(line, sizeof line, "%6d", roll.shown_final);
        const Colour number = roll.final_score >= 0 ? yellow : rgb(0x6B, 0xFF, 0xF7, alpha);
        shadowed(canvas, "SCORE", 320, 340, yellow, Align::right_centre);
        shadowed(canvas, line, 320, 340, number, Align::left_centre);
    }
}

// decomp2: staff_roll_results_draw_final_score's roll part: the banana and the score, top left
static void draw_score(Canvas& canvas, const Roll2Player& roll) {
    float in = 1;
    if (roll.state == Roll2State::roll_end) {
        in = std::max(0.0f, static_cast<float>(1.0 - roll.timer / 60.0));
    }
    picture(canvas, com2(12), 40, 40, in, 0.35f, 0.35f);
    char digits[16];
    std::snprintf(digits, sizeof digits, "%4d", roll.shown_score);
    words(canvas, Font::text2, digits, 60, 30, roll.score >= 0 ? rgb(0xFD, 0xE9, 0x00, in) : rgb(0x6B, 0xFF, 0xF7, in));
}

// decomp2: fn_2_1E134: bitmap 0x304 down both sides, 31 tiles, fading in as the roll starts
static void draw_strips(Canvas& canvas, const Roll2Player& roll) {
    const Bitmap strip = static_cast<Bitmap>((bank_rnk2 << 8) + 4);
    const float in = roll.state == Roll2State::roll && roll.countdown < 60 ? static_cast<float>(roll.countdown / 60.0) : 1.0f;
    for (int i = 0; i < 31; ++i) {
        picture(canvas, strip, -9, static_cast<float>(i * 16), in);
        picture(canvas, strip, 649, static_cast<float>(i * 16), in);
    }
}

// decomp2: fn_2_1D3D0, fn_2_1D574, fn_2_1D74C: each fades in and out over 45 steps
static float outro_alpha(float t, float from, float to) {
    if (t >= from && t <= from + 45) {
        return (t - from) / 45.0f;
    }
    if (t > from + 45 && t < to - 45) {
        return 1;
    }
    if (t >= to - 45 && t <= to) {
        return (t - to) / -45.0f;
    }
    return 0;
}

static void draw_outro(Canvas& canvas, float t) {
    const Bitmap end2 = static_cast<Bitmap>(bank_end2 << 8);
    if (t <= 300.0f) {
        picture(canvas, static_cast<Bitmap>(end2 + 2), 322, 210, outro_alpha(t, 60, 300));
    } else if (t <= 600.0f) {
        const float in = outro_alpha(t, 305, 600);
        picture(canvas, com2(13), 180, 240, in);
        words(canvas, Font::asc2_8x16, "AMUSEMENT VISION/SEGA,2001,2002", 320, 240, {1, 1, 1, in}, Align::centre);
    } else if (t <= 900.0f) {
        picture(canvas, end2, 320, 209, outro_alpha(t, 605, 900));
    }
}

void draw_staff_roll2_screen(Canvas& canvas, const Roll2Player& roll, float alpha) {
    const Colour black = {0, 0, 0, 1};
    if (!roll.used) {
        return;
    }
    if (roll.done) {
        cover(canvas, black, 1);
        return;
    }
    switch (roll.state) {
    case Roll2State::intro_init:
        cover(canvas, {1, 1, 1, 1}, 1);
        return;
    case Roll2State::intro: {
        // READY at 180 left, GO at 60 (create_player_num_and_ready_sprites, create_go_sprite)
        const float left = static_cast<float>(roll.countdown) - alpha;
        if (left <= 180 && left > 60) {
            draw_ready_banner(canvas, 180 - left, true);
        }
        if (left <= 60) {
            draw_go_banner(canvas, 60 - left, true);
        }
        cover(canvas, {1, 1, 1, 1}, (left - 540) / 60); // in from white
        return;
    }
    case Roll2State::roll:
        draw_score(canvas, roll);
        break;
    case Roll2State::roll_end: {
        draw_score(canvas, roll);
        const float t = roll.timer;
        const float in = t < 10.0f ? t / 10.0f : t < 60.0f ? 1.0f : static_cast<float>(1.0 - (t - 60.0f) / 60.0f);
        words(canvas, Font::asc2_72x64, "GOAL", 320, 240, {1, 1, 1, in}, Align::centre, 0.8f);
        break;
    }
    case Roll2State::result_init:
        break;
    case Roll2State::result:
    case Roll2State::outro: {
        // the box and its lines, and the outro's pictures, grow as one about the middle and no bigger
        // than at 100% (under Zoom::corners the box, its first line and the rest parted at 0.7)
        const float zoom = canvas.zoom;
        canvas.group_x = 320;
        canvas.group_y = 240;
        canvas.zoom = std::min(zoom, 1.0f);
        if (roll.state == Roll2State::result) {
            draw_result(canvas, roll);
        } else {
            draw_outro(canvas, roll.timer + alpha);
        }
        canvas.group_x = canvas.group_y = -1;
        canvas.zoom = zoom;
        break;
    }
    case Roll2State::exit:
        cover(canvas, black, (60 - roll.timer + alpha) / 60);
        break;
    case Roll2State::skip: {
        const float t = roll.timer + alpha;
        cover(canvas, black, t < 30 ? t / 29 : 1 - (t - 30) / 30);
        break;
    }
    }
    draw_strips(canvas, roll);
}
