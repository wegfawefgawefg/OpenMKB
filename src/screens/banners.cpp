#include "screens/banners.hpp"
#include "render/sprite_frame.hpp"

#include "screens/text.hpp"

#include <algorithm>
#include <cmath>
#include <string>

// the sine of an angle where 0x10000 is a full turn
static float wave(float angle) {
    return std::sin(angle * (6.28318531f / 65536));
}

static float clamp01(float value) {
    return std::clamp(value, 0.0f, 1.0f);
}

// how see-through something is in its last 15 steps
static float fade_out(float left) {
    return clamp01(left / 15);
}

static Look banner_look(Colour colour) {
    Look look;
    look.x = 320;
    look.y = 240;
    look.align = Align::centre;
    look.colour = colour;
    return look;
}

// decomp: floor_intro_sprite_draw
void draw_floor_banner(Canvas& canvas, std::string_view text, bool extra, float t) {
    const float leaving = std::max(t - floor_banner_steps, 0.0f);
    if (leaving >= 15) {
        return;
    }
    const int space = static_cast<int>(text.rfind(' '));
    const auto count = static_cast<int>(text.size());

    for (int i = 0; i < count; i += 1) {
        if (i == space) {
            continue;
        }
        // the first letter slides in alone, the others out of the one before, the number last
        float start = 0;
        float slide = 0;
        float alpha = 1;
        if (i == 0) {
            slide = -5 * std::max(30 - t, 0.0f);
        } else if (i < space) {
            start = 30 + static_cast<float>(i - 1) * 16;
            slide = -3.6f * std::max(start + 16 - t, 0.0f);
            alpha = (t - start) / 16;
        } else {
            start = 30 + static_cast<float>(space) * 16;
            slide = -28;
            alpha = (t - start) / 16;
        }
        if (t < start) {
            continue;
        }

        // they leave up and down, every other one, and stretch
        float rise = leaving * ((i & 1) != 0 ? 8.0f : -8.0f);
        if (i > space) {
            rise = -rise;
        }
        Look look = banner_look(rgb(255, 255, 0, std::min(clamp01(alpha), fade_out(15 - leaving))));
        if (extra) {
            look.add = rgb(32, 32, 32, 0);
        }
        look.align = Align::left_top;
        look.x = 320 - static_cast<float>(count * 57 / 2) + 14.4f + 57.6f * static_cast<float>(i) +
                 slide;
        look.y = 240 - 25.6f + rise;
        look.scale_x = 0.79f;
        look.scale_y = 0.8f + 0.01f * std::abs(rise);
        draw_text(canvas, Font::asc_72x64, text.substr(i, 1), look);
    }
}

// a banner under the floor's name moves to the bottom right corner from 120 to 150 steps
// the banner grows with the HUD about its own middle, as one piece (its letters are drawn one by one,
// and each would otherwise grow about its own third of the screen and part from the rest)
static Zoom move_to_corner(Canvas& canvas, Look& look, float t) {
    const float part = clamp01((t - 120) / 30);
    look.x = 320 + 180 * part;
    look.y = 300 + 152 * part;
    look.scale_x = look.scale_y = 0.5f - 0.2f * part;
    canvas.anchor = part;
    const Zoom was = canvas.zoom_about;
    canvas.zoom_about = Zoom::own;
    canvas.group_x = look.x;
    canvas.group_y = look.y;
    return was;
}

static void leave_corner(Canvas& canvas, Zoom was) {
    canvas.anchor = 0;
    canvas.zoom_about = was;
    canvas.group_x = canvas.group_y = -1;
}

// decomp: final_floor_sprite_main, final_floor_sprite_draw
void draw_final_floor_banner(Canvas& canvas, std::string_view text, int difficulty, bool two, float t) {
    const Font font = two ? Font::asc2_72x64 : Font::asc_72x64;
    Colour colour = difficulty == 0   ? rgb(0, 208, 0)
                    : difficulty == 1 ? rgb(0, 0, 224)
                                      : rgb(255, 192, 0);
    if (t >= 150) {
        const float flash = wave((t - 150) * 512) * 64 / 255;
        colour.r = clamp01(colour.r + flash);
        colour.g = clamp01(colour.g + flash);
        colour.b = clamp01(colour.b + flash);
    }
    Look look = banner_look(colour);
    const Zoom was = move_to_corner(canvas, look, t);

    if (t > 120) {
        draw_text(canvas, font, text, look);
        leave_corner(canvas, was);
        return;
    }

    // a letter every 10 steps, squashed in from far away
    float x = look.x - text_width(font, text) * look.scale_x / 2;
    for (int i = 0; i < static_cast<int>(text.size()); i += 1) {
        const std::string_view letter = text.substr(i, 1);
        const float width = text_width(font, letter) * look.scale_x;
        const float arrived = clamp01((t - 10 * static_cast<float>(i)) / 10);
        const float stretch = 1 + 5 * (1 - arrived);
        Look placed = look;
        placed.x = x + width / 2;
        placed.scale_x *= i % 2 == 0 ? stretch : 1;
        placed.scale_y *= i % 2 == 0 ? 1 : stretch;
        placed.colour.a = arrived;
        draw_text(canvas, font, letter, placed);
        x += width;
    }
    leave_corner(canvas, was);
}

// decomp: bonus_floor_sprite_main
void draw_bonus_floor_banner(Canvas& canvas, bool two, float t) {
    const std::string_view text = two ? "BONUS STAGE" : "BONUS FLOOR";
    const Font font = two ? Font::asc2_72x64 : Font::asc_72x64;
    Look look = banner_look(rgb(255, 128, 0, clamp01(t / 60)));
    const Zoom was = move_to_corner(canvas, look, t);

    // each letter spins about its own top left
    const float width = text_width(font, text) * look.scale_x;
    float x = look.x - width / 2;
    look.y -= line_height(font) * look.scale_y / 2;
    look.align = Align::left_top;
    look.turn = t < 60 ? -(60 - t) * 1.5f : 0;
    for (std::size_t i = 0; i < text.size(); i += 1) {
        look.x = x;
        draw_text(canvas, font, text.substr(i, 1), look);
        x += text_width(font, text.substr(i, 1)) * look.scale_x;
    }
    leave_corner(canvas, was);
}

// decomp: ready_sprite_main
// decomp: ready_sprite_main, for READY and for name entry's NAME ENTRY
static void draw_ready_words(Canvas& canvas, Font font, std::string_view text, Look look, float t) {
    const float left = ready_banner_steps - t;
    if (t < 30) {
        look.colour.a = t / 30;
        look.scale_y = wave(t * 0x222);
    } else if (t < 60) {
        look.scale_y = 1 - wave((t - 30) * 0x444) * 0.2f;
    } else if (left <= 15) {
        look.colour.a = fade_out(left);
        look.scale_x = fade_out(left);
    }
    draw_text(canvas, font, text, look);
}

void draw_ready_banner(Canvas& canvas, float t, bool two) {
    draw_ready_words(canvas, two ? Font::asc2_72x64 : Font::asc_72x64, "READY", banner_look(rgb(255, 200, 0)), t);
}

// decomp: hud_show_name_entry_banner: NAME over the middle, ENTRY under it
void draw_name_entry_banner(Canvas& canvas, float t) {
    Look look = banner_look(rgb(0, 255, 160));
    look.align = Align::centre_bottom;
    draw_ready_words(canvas, Font::asc_72x64, "NAME", look, t);
    look.align = Align::centre_top;
    draw_ready_words(canvas, Font::asc_72x64, "ENTRY", look, t);
}

// decomp: go_sprite_main, go_sprite_draw
void draw_go_banner(Canvas& canvas, float t, bool two) {
    const Font font = two ? Font::asc2_72x64 : Font::asc_72x64;
    const float left = go_banner_steps - t;
    float alpha = 1;
    float scale_x = 1;
    float scale_y = 1;
    float apart_x = 0;
    float apart_y = 0;
    float flash = 0;
    if (t < 15) {
        // the letters come in from the sides
        alpha = t / 15;
        scale_x = 1 + (15 - t) * 0.1f;
        scale_y = 1 - (15 - t) * 0.04f;
        apart_x = 320 * wave((15 - t) * 0x444);
    } else if (t < 45) {
        // wobble
        flash = (canvas.tick >> 1 & 1) != 0 ? 192.0f / 255 : 0;
        if (t < 30) {
            const float wobble = wave((t - 15) * 0x888);
            scale_x = 1 - wobble * 0.5f;
            scale_y = 1 + wobble;
        } else {
            const float wobble = wave((t - 30) * 0x888);
            scale_x = 1 + wobble * 0.75f;
            scale_y = 1 - wobble * 0.375f;
        }
    } else {
        // and go up and down
        alpha = fade_out(left);
        scale_x = 1 - (15 - left) * 0.04f;
        scale_y = 1 + (15 - left) * 0.1f;
        apart_y = 240 * wave((15 - left) * 0x444);
    }

    Look look = banner_look(rgb(0, 128, 255, alpha));
    look.add = {flash, flash, flash, 0};
    look.scale_x = 1.5f * scale_x;
    look.scale_y = 1.5f * scale_y;
    const float half = 36 * look.scale_x;
    look.x = 320 - half - apart_x;
    look.y = 240 - apart_y;
    draw_text(canvas, font, "G", look);
    look.x = 320 + half + apart_x;
    look.y = 240 + apart_y;
    draw_text(canvas, font, "O", look);
}

// decomp: goal_sprite_draw
// decomp2: sprite_goal_disp (game 2's picture, 0x511)
void draw_goal_banner(Canvas& canvas, bool two, float t) {
    const Bitmap picture = two ? bmp2_nml_goal : bmp_nml_game_goal;
    Look look = banner_look({});
    look.y = 320;

    // four see-through ones come together from the corners
    if (t < 30) {
        const float apart = (30 - t) / 30;
        look.colour.a = t / 60;
        for (int corner = 0; corner < 4; corner += 1) {
            look.x = 320 + apart * ((corner & 1) != 0 ? 216.0f : -216.0f);
            look.y = 320 + apart * ((corner & 2) != 0 ? 192.0f : -192.0f);
            draw_bitmap(canvas, picture, look);
        }
        return;
    }

    // flash, then off to the bottom right
    if (t < 45) {
        const float flash = wave((t - 30) * 0x888);
        look.add = {flash, flash, flash, 0};
    }
    const float part = clamp01((t - 180) / 30);
    look.x = 320 + 241 * part;
    look.y = 320 + 100 * part;
    look.scale_x = look.scale_y = 1 - 0.5f * part;
    look.colour.a = fade_out(goal_banner_steps - t);
    canvas.anchor = part;
    draw_bitmap(canvas, picture, look);
    canvas.anchor = 0;
}

// where JUMP TO FLOOR floats
static void place_jump_banner(Look& look, float t) {
    look.x = 320 + 20 * wave(t * 512);
    look.y = 240 + 10 * wave(t * 256 + 0x4000);
}

// decomp: warp_sprite_main, warp_echo_sprite_main
void draw_jump_banner(Canvas& canvas, int floor, float t) {
    const std::string text = "JUMP TO FLOOR " + std::to_string(floor);
    Look look = banner_look(rgb(0, 192, 255));

    // the echoes it leaves every other step, the oldest at the back
    for (int age = 16; age > 0; age -= 1) {
        const int left_at = static_cast<int>(t) - age;
        if (left_at < 0 || left_at % 2 == 0) {
            continue;
        }
        place_jump_banner(look, static_cast<float>(left_at));
        look.add = rgb(0, 96 + 6 * age, 127 + 7 * age, 0);
        look.scale_x = 1 + 0.008f * static_cast<float>(age);
        look.scale_y = 0.6f + 0.008f * static_cast<float>(age);
        look.colour.a = 0.5f - 0.03125f * static_cast<float>(age);
        draw_text(canvas, Font::asc_32x32, text, look);
    }

    place_jump_banner(look, t);
    look.add = {0, 0, 0, 0};
    look.scale_x = 1;
    look.scale_y = 0.6f;
    look.colour.a = std::min(clamp01(t / 30), fade_out(goal_banner_steps - t));
    draw_text(canvas, Font::asc_32x32, text, look);
}

// drops in and bounces twice
static float bounce_in_y(float t) {
    if (t < 30) {
        return 240 - (30 - t) * 6;
    }
    if (t < 60) {
        return 240 - 32 * wave((t - 30) * 0x444);
    }
    if (t < 90) {
        return 240 - 8 * wave((t - 60) * 0x444);
    }
    return 240;
}

// a banner that moves across the screen grows about its own place: by the HUD's corners it would jump
// as it passed from one third of the screen into the next
static Zoom own_place(Canvas& canvas) {
    const Zoom was = canvas.zoom_about;
    if (was == Zoom::corners) {
        canvas.zoom_about = Zoom::own;
    }
    return was;
}

// decomp: fall_out_sprite_main
void draw_fall_out_banner(Canvas& canvas, float t, float length, bool two) {
    const Font font = two ? Font::asc2_72x64 : Font::asc_72x64;
    const float left = length - t;
    if (length < fall_out_banner_steps) {
        t = std::min(t * 2, 90.0f);
    }
    Look look = banner_look(rgb(255, 140, 0));
    look.colour.a = std::min(clamp01(t / 30), fade_out(left));
    look.y = bounce_in_y(t);
    const float part = clamp01((t - 90) / 30);
    look.x = 320 + 176 * part;
    look.y += 180 * part;
    look.scale_x = look.scale_y = 1 - 0.5f * part;
    canvas.anchor = part;
    const Zoom was = own_place(canvas);
    draw_text(canvas, font, "FALL OUT", look);
    canvas.zoom_about = was;
    canvas.anchor = 0;
}

// decomp: time_over_sprite_main
// decomp2: sprite_time_over_tick (font 9)
void draw_time_over_banner(Canvas& canvas, bool two, float t) {
    Look look = banner_look(rgb(255, 140, 0));
    look.colour.a = std::min(clamp01(t / 30), fade_out(time_over_banner_steps - t));
    look.y = bounce_in_y(t);
    draw_text(canvas, two ? Font::asc2_72x64 : Font::asc_72x64, "TIME OVER", look);
}

// decomp: bonus_finish_sprite_main
static float finish_scale(float t) {
    return 5 - 4.2f * clamp01(t / 30);
}

void draw_bonus_finish_banner(Canvas& canvas, float t, bool two) {
    const Font font = two ? Font::asc2_72x64 : Font::asc_72x64;
    Look look = banner_look(rgb(255, 128, 0));
    look.scale_x = look.scale_y = finish_scale(t);
    draw_text(canvas, font, "BONUS FINISH", look);
}

void draw_perfect_banner(Canvas& canvas, float t, bool two) {
    const Font font = two ? Font::asc2_72x64 : Font::asc_72x64;
    Look look = banner_look({});
    look.scale_x = look.scale_y = finish_scale(t);
    draw_text(canvas, font, "PERFECT", look);
}

// decomp: hurry_up_sprite_main
void draw_hurry_up_banner(Canvas& canvas, float t) {
    // on and off every step, wandering
    const int step = static_cast<int>(t);
    if (step % 2 != 0) {
        return;
    }
    Look look = banner_look(rgb(255, 128, 0));
    std::uint32_t random = 1;
    for (int i = 0; i < step; i += 1) {
        random = random * 1103515245 + 12345;
        look.x += 4 * (static_cast<float>(random >> 16 & 0xFF) / 255 - 0.5f);
        look.y += 2 * (static_cast<float>(random >> 24) / 255 - 0.5f);
    }
    draw_text(canvas, Font::asc_32x32, "HURRY UP!", look);
}

// one line of the goal's score: the words from 60 steps, the number from 120. decomp:
// goal_score_text_setup
// decomp: oneup_sprite_main
void draw_one_up_banner(Canvas& canvas, float t) {
    static const Colour colours[4] = {rgb(0, 0, 0), rgb(255, 0, 0), rgb(255, 255, 255),
                                      rgb(255, 255, 0)};
    const float left = one_up_steps - t;
    Look look;
    look.x = 320;
    if (t < 30) {
        look.x += 320 * wave(t * 0x222 + 0x4000);
    } else if (left < 30) {
        look.x -= 320 * wave(left * 0x222 + 0x4000);
    }
    look.y = 300;
    look.align = Align::centre;
    look.colour = colours[static_cast<int>(t) / 2 % 4];
    look.colour.a = clamp01(std::min(t, left) / 30);
    const Zoom was = own_place(canvas);
    draw_text(canvas, Font::asc_72x64, "1UP", look);
    canvas.zoom_about = was;
}

static void draw_goal_score_line(Canvas& canvas, Font font, std::string_view words, std::string number,
                                 float y, Colour colour, Colour add, float t, float left) {
    if (t < 60) {
        return;
    }
    Look look;
    look.x = 24 + 5 * std::min(std::floor(t) - 90, 0.0f);
    look.y = y - 10;
    look.colour = colour;
    look.colour.a = std::min(clamp01((t - 60) / 30), fade_out(left));
    look.add = add;
    draw_text(canvas, font, words, look);
    if (t < 120) {
        return;
    }
    number.insert(0, number.size() < 6 ? 6 - number.size() : 0, ' ');
    look.x += text_width(font, words);
    look.colour.a = std::min(clamp01((t - 120) / 30), fade_out(left));
    draw_text(canvas, font, number, look);
}

// decomp: hud_show_goal_score_info, decomp2: create_postgoal_score_sprites (font 5, STAGE SCORE)
void draw_goal_score(Canvas& canvas, const GoalScore& score, bool two, float t) {
    const Font font = two ? Font::asc2_16x16_flat : Font::asc_16x16;
    const float left = goal_banner_steps - t;
    const Colour goal_colour = score.goal == 'R'   ? rgb(255, 96, 96)
                               : score.goal == 'G' ? rgb(96, 255, 96)
                                                   : rgb(96, 96, 255);
    const Colour none = {0, 0, 0, 0};
    const float flash = std::max(wave((t - 60) * 0x280), 0.0f);
    float y = 128;
    canvas.anchor = two ? pivot_anchor(96) : -1; // game 2's wide mode pivots it at 96
    // one group about the top left, no wider than the window
    const float zoom = canvas.zoom;
    const float wide = 24 + text_width(font, "CLEAR SCORE :       ") + 8;
    canvas.zoom = std::min(zoom, (640 + 2 * screen_spread(canvas)) / wide);
    canvas.group_x = 24;
    canvas.group_y = 0;
    draw_goal_score_line(canvas, font, "CLEAR SCORE : ", std::to_string(score.clear), y, goal_colour,
                         none, t, left);
    if (score.jump != 1) {
        y += 20;
        draw_goal_score_line(canvas, font, " WARP BONUS   ", "X " + std::to_string(score.jump), y,
                             rgb(0, 192, 255), none, t - 10, left);
    }
    if (score.half) {
        y += 20;
        draw_goal_score_line(canvas, font, " TIME BONUS   ", "X 2", y, rgb(255, 255, 0), none, t - 20,
                             left);
    }
    draw_goal_score_line(canvas, font, two ? "STAGE SCORE : " : "FLOOR SCORE : ", std::to_string(score.total), y + 24,
                         rgb(255, 128, 0), {flash, flash, flash, 0}, t - 60, left);
    canvas.anchor = 0;
    canvas.zoom = zoom;
    canvas.group_x = canvas.group_y = -1;
}

// in from the right 12 a step to 624, out again 8 a step. decomp: hud_show_replay_text,
// replay_sprite_main (FONT_ASC_20x20); decomp2: create_replay_sprite, sprite_replay_tick (font 5 at 1.25)
void draw_replay_text(Canvas& canvas, bool two, float t, float leave) {
    const float in = std::max(624.0f, 760 - 12 * (t + 1));
    const float at_leave = std::max(624.0f, 760 - 12 * (leave + 1));
    const float x = t <= leave ? in : at_leave + 8 * (t - leave);
    if (t < 0 || x >= 760) {
        return;
    }
    Look look;
    look.x = x;
    look.y = 460;
    look.align = Align::right_bottom;
    if (two) {
        look.scale_x = look.scale_y = 1.25f;
    }
    canvas.anchor = 1;
    draw_text(canvas, two ? Font::asc2_16x16_flat : Font::asc_20x20, "REPLAY", look);
    canvas.anchor = 0;
}
