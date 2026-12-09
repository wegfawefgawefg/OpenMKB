// Monkey Soccer's 2D screen, in bmp_fut2's pictures where the original places them: the clock with
// its halves' lamps, the score, the tactics bars, the penalties' board, the big calls.
// decomp2: mini_futsal.c (futsal_draw_hud, futsal_tactics_*, futsal_clock_*, futsal_score_*,
// futsal_pk_board_*, futsal_pk_result_main, futsal_draw_title)
#include "render/sprite_frame.hpp"
#include "screens/soccer_hud.hpp"

#include "screens/text.hpp"
#include "screens/ui.hpp"

#include <algorithm>
#include <string>

// bmp_fut2.tpl's pictures (0x1100 on in the original)
static Bitmap fut2(int index) {
    return static_cast<Bitmap>((bank_fut2 << 8) + index);
}
enum : int {
    fut2_lamp = 0,      // a half's lamp, 40x24
    fut2_digits = 1,    // 0 to 9 in 5 by 2 cells of 28x40
    fut2_mark = 2,      // the tactics mark, three parts
    fut2_bar = 3,       // the tactics bar
    fut2_colon = 4,     //
    fut2_board_l = 6,   // the penalties' board: its left end,
    fut2_board_m = 7,   // a column,
    fut2_board_r = 8,   // its right end
    fut2_pk_in = 9,     // a penalty in
    fut2_pk_none = 10,  // not taken
    fut2_pk_miss = 11,  // missed
};

static const Colour brown = rgb(0x60, 0x39, 0x13);
static const Colour title_colour = rgb(0x00, 0xC0, 0xC0);
static const char* const tactics_names[3] = {"DEFE.", "NORM.", "OFFE."};
static const char* const round_names[4] = {"FIRST MATCH", "SECOND MATCH", "SEMIFINAL MATCH", "FINAL MATCH"};

static bool hud_gone(const Soccer& soccer) {
    const SoccerStage state = soccer.state.state;
    return state == SoccerStage::gameover || state == SoccerStage::pk || state == SoccerStage::pk_coin ||
           state == SoccerStage::pk_restart;
}

// a picture's part, its top left at x, y
static void draw_part(Canvas& canvas, int picture, Part part, float x, float y, float scale_x, float scale_y,
                      Colour colour = {1, 1, 1, 1}) {
    draw_quad(canvas, fut2(picture), part, x, y, part.width * scale_x, part.height * scale_y, {.colour = colour});
}

// decomp2: futsal_clock_main (cases 0 to 3), futsal_score_main: one of the 5 by 2 digits
static void draw_digit(Canvas& canvas, int n, float x, float y) {
    const Picture picture = find_picture(canvas, fut2(fut2_digits));
    const float w = static_cast<float>(picture.width) / 5, h = static_cast<float>(picture.height) / 2;
    draw_part(canvas, fut2_digits, {w * static_cast<float>(n % 5), h * static_cast<float>(n / 5), w, h}, x, y, 1, 1);
}

static void draw_whole(Canvas& canvas, int picture, float x, float y, float scale, Colour colour = {1, 1, 1, 1}) {
    const Picture found = find_picture(canvas, fut2(picture));
    draw_part(canvas, picture, {0, 0, static_cast<float>(found.width), static_cast<float>(found.height)}, x, y, scale,
              scale, colour);
}

// font 3 squeezed to `width` across, centred on x, y
static void draw_label(Canvas& canvas, std::string_view text, float x, float y, float width, float scale_y,
                       Colour colour = brown) {
    const float measured = std::max(1.0f, text_width(Font::text2, text));
    draw_text(canvas, Font::text2, text,
              {.x = x, .y = y, .align = Align::centre, .scale_x = width / measured, .scale_y = scale_y, .colour = colour});
}

// decomp2: futsal_clock_create, futsal_clock_main; the "1ST" "2ND" words of futsal_draw_hud
static void draw_clock(Canvas& canvas, const Soccer& soccer) {
    canvas.group_x = 320;
    canvas.group_y = 24;
    const int time = std::max(soccer.match.time, 0) + 59;
    const int digits[4] = {time / 36000 % 10, time / 3600 % 10, time / 600 % 6, time / 60 % 10};
    const float xs[4] = {278, 307, 349, 378};
    for (int i = 0; i < 4; ++i) {
        draw_digit(canvas, digits[i], xs[i], 24);
    }
    draw_whole(canvas, fut2_colon, 337, 24, 1);
    const Colour lit = {1, 1, 1, 1}, dim = rgb(128, 128, 128);
    draw_whole(canvas, fut2_lamp, 234, 24, 1, soccer.match.half == 0 ? lit : dim);
    draw_whole(canvas, fut2_lamp, 234, 44, 1, soccer.match.half != 0 ? lit : dim);
    std::string first = "1ST", second = "2ND";
    if (soccer.match.half == 2) {
        first = "2ND";
        second = "OT1";
    } else if (soccer.match.half > 2) {
        first = "OT" + std::to_string(std::min(soccer.match.half - 2, 999));
        second = "OT" + std::to_string(std::min(soccer.match.half - 1, 999));
    }
    draw_label(canvas, first, 254, 34, 32, 0.5f);
    draw_label(canvas, second, 254, 54, 32, 0.5f);
    canvas.group_x = canvas.group_y = -1;
}

// decomp2: futsal_score_create, futsal_score_main: the team on the left first
static void draw_score(Canvas& canvas, const Soccer& soccer) {
    for (int place = 0; place < 2; ++place) {
        const int team = soccer.state.side[0] < 0 ? place : 1 - place;
        const int score = static_cast<int>(std::min<std::uint32_t>(soccer.match.score[team & 1], 99));
        // beside its team's plate, which the view puts 0.855 of the way to the screen's edge (wider on a
        // wide screen): 72 and 511 on the original's 4:3
        const float plate = 0.855f * (320 + screen_spread(canvas));
        const float x = place == 0 ? 320 - plate + 26 : 320 + plate - 87; // 511 on 4:3, a few pixels off its plate
        draw_digit(canvas, score / 10, x, 24);
        draw_digit(canvas, score % 10, x + 29, 24);
    }
}

// decomp2: futsal_tactics_create, _bar_main, _mark_main and futsal_draw_hud's names under them
static void draw_tactics(Canvas& canvas, const Soccer& soccer) {
    const Picture mark = find_picture(canvas, fut2(fut2_mark));
    const float mark_w = static_cast<float>(mark.width), mark_h = static_cast<float>(mark.height);
    // each third of the mark: where it starts on the picture and how much of it
    static constexpr float from[3] = {0.0f, 0.3392857f, 0.66071427f};
    static constexpr float to[3] = {0.3392857f, 0.66071427f, 1.0f};
    static constexpr float offset[3] = {8, 46, 82};
    for (int team = 0; team < 2; ++team) {
        const int tactics = soccer.match.tactics[team];
        const float x = soccer.state.side[team] < 0 ? 72.0f : 440.0f;
        // the original stretches its HUD with a wide screen (no pivots set): the bar goes where its middle does
        canvas.anchor = pivot_anchor(x + 64);
        canvas.group_x = x + 64;
        canvas.group_y = 436;
        draw_whole(canvas, fut2_bar, x, 416, 1);
        if (tactics < 0 || tactics > 2) {
            continue;
        }
        draw_part(canvas, fut2_mark, {mark_w * from[tactics], 0, mark_w * (to[tactics] - from[tactics]), mark_h},
                  x + offset[tactics], 424, 1, 1, {1, 1, 1, 0.75f});
        for (int i = 0; i < 3; ++i) {
            draw_label(canvas, tactics_names[i], x + 28 + 36 * static_cast<float>(i), 436, 32, 0.75f);
        }
    }
    canvas.anchor = 0;
    canvas.group_x = canvas.group_y = -1;
}

// decomp2: futsal_pk_board_create, _main, futsal_pk_result_main and futsal_draw_hud's board words
static void draw_pk_board(Canvas& canvas, const Soccer& soccer) {
    const SoccerPlay& play = soccer.play;
    const float x = 414, y = 386, s = 0.6f;
    canvas.group_x = 520;
    canvas.group_y = 420;
    draw_whole(canvas, fut2_board_l, x, y, s);
    for (int i = 0; i < 5; ++i) {
        draw_whole(canvas, fut2_board_m, x + (72 + 40 * static_cast<float>(i)) * s, y, s);
    }
    draw_whole(canvas, fut2_board_r, x + 272 * s, y, s);
    const int first = play.kick < 5 ? 0 : static_cast<int>(play.kick) - 4;
    for (int team = 0; team < 2; ++team) {
        for (int column = 0; column < 5; ++column) {
            const std::uint8_t bit = static_cast<std::uint8_t>(1 << ((first + column) % 5));
            if (!(play.taken[team] & bit) && soccer.state.state != SoccerStage::gameover) {
                continue;
            }
            const bool in = play.in[team] & bit;
            const int picture = in ? fut2_pk_in : (play.taken[team] & bit) ? fut2_pk_miss : fut2_pk_none;
            const Picture found = find_picture(canvas, fut2(picture));
            const float w = static_cast<float>(found.width) * s, h = static_cast<float>(found.height) * s;
            draw_whole(canvas, picture, x + (91 + 40 * static_cast<float>(column)) * s - w / 2,
                       y + (48 + 40 * static_cast<float>(team)) * s - h / 2, s, in ? Colour{1, 1, 1, 1} : brown);
        }
    }
    const auto words = [&](std::string_view text, float px, float py, float sx, float sy) {
        draw_text(canvas, Font::text2, text,
                  {.x = x + px * s, .y = y + py * s, .align = Align::centre, .scale_x = sx * s, .scale_y = sy * s,
                   .colour = brown});
    };
    words("1P", 39, 48, 1, 1);
    if (soccer.match.com[1]) {
        words("COM", 38, 88, 0.75f, 1);
    } else {
        words("2P", 39, 88, 1, 1);
    }
    words(std::to_string(std::min<std::uint32_t>(play.score[0], 99)), 300, 48, 1, 1);
    words(std::to_string(std::min<std::uint32_t>(play.score[1], 99)), 300, 88, 1, 1);
    for (int i = 0; i < 5; ++i) {
        words(std::to_string(std::min(first + 1 + i, 99)), 92 + 40 * static_cast<float>(i), 18, 0.6666667f,
              0.6666667f);
    }
    canvas.group_x = canvas.group_y = -1;
}

// decomp2: futsal_draw_title: font 9 with a drop shadow, centred
static void draw_title(Canvas& canvas, std::string_view text, float y, float scale) {
    const Look look = {.x = 320, .y = y, .align = Align::centre, .scale_x = scale, .scale_y = scale,
                       .colour = title_colour};
    Look shadow = look;
    shadow.x += 4 * scale;
    shadow.y += 4 * scale;
    shadow.colour = {0, 0, 0, 0.5f};
    draw_text(canvas, Font::asc2_72x64, text, shadow);
    draw_text(canvas, Font::asc2_72x64, text, look);
}

void draw_soccer_hud(Canvas& canvas, const World& world, int player, float alpha) {
    (void)player;
    (void)alpha;
    const Soccer& soccer = world.soccer;
    switch (soccer.state.state) {
    case SoccerStage::versusdisp:
        if (soccer.state.mode == 1) {
            draw_title(canvas, round_names[std::clamp<int>(soccer.state.round, 0, 3)], 80, 0.6f);
        } else {
            draw_title(canvas, soccer.state.mode == 2 ? "PK BATTLE" : "EXHIBITION MATCH", 80, 0.6f);
        }
        break;
    case SoccerStage::halftime:
        draw_title(canvas, soccer.match.half == 0 ? "HALF TIME" : "OVER TIME", 224, 0.75f);
        break;
    case SoccerStage::gameover:
        if (soccer.play.score[0] != 0 || soccer.play.score[1] != 0) {
            draw_title(canvas, "GAME SET", 224, 0.75f);
        } else {
            draw_title(canvas, soccer.match.half <= 1 ? "TIME UP" : "GOLDEN GOAL", 224, 0.75f);
        }
        break;
    case SoccerStage::kickoff:
    case SoccerStage::game:
    case SoccerStage::replay:
    case SoccerStage::perform:
    case SoccerStage::restart:
    case SoccerStage::pk_coin:
    case SoccerStage::pk_restart:
    case SoccerStage::pk:
    case SoccerStage::ver_restart:
    case SoccerStage::commend:
    case SoccerStage::balltest:
    case SoccerStage::debugreplay:
    case SoccerStage::none:
        break;
    }
    if (soccer.match.pk_board) {
        draw_pk_board(canvas, soccer);
    } else if (soccer.match.hud) {
        draw_clock(canvas, soccer);
        draw_score(canvas, soccer);
        if (!hud_gone(soccer)) {
            draw_tactics(canvas, soccer);
        }
    }
}
