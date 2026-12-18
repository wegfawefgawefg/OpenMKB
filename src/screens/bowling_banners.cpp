// Monkey Bowling's big words, the challenge's pattern picker and the end frames.
// decomp: mini_bowling_6.c (the banners), bowl_draw_pattern_picker, bowl_draw_hud
#include "screens/bowling_hud.hpp"

#include "render/renderer.hpp"
#include "render/sprite_frame.hpp"
#include "screens/target_hud.hpp"
#include "screens/text.hpp"
#include "screens/ui.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <string>

static constexpr float half_turn = 3.14159265f;
static constexpr float banner_scale = 0.85f;
static constexpr int banner_steps = 180;
static constexpr int fall_out_steps = 120;
static const Colour good = rgb(255, 255, 0);
static const Colour bad = rgb(255, 0, 0);
static const Colour orange = rgb(255, 140, 0);

// the banner letters at the banners' size, narrower when the words would leave the screen
static void draw_big_words(Canvas& canvas, std::string_view words, float y, Colour colour, float scale_x) {
    const float width = text_width(Font::asc_72x64, words) * scale_x * canvas.zoom;
    const float fit = width > 600 ? 600 / width : 1.0f;
    draw_text(canvas, Font::asc_72x64, words,
              {.x = 320, .y = y, .align = Align::centre, .scale_x = scale_x * fit, .scale_y = banner_scale * fit,
               .colour = colour});
}

// drops in, bounces twice, holds, fades. decomp: bowl_banner_good_func
static void draw_popup(Canvas& canvas, std::string_view words, Colour colour, float elapsed, int steps) {
    if (elapsed < 0 || elapsed >= steps) {
        return;
    }
    const float left = static_cast<float>(steps) - elapsed;
    float y = 120;
    float opacity = 1;
    if (elapsed < 30) {
        opacity = elapsed / 30;
        y = 120.0f - (30 - elapsed) * 6;
    } else if (elapsed < 60) {
        y = 120.0f - 32.0f * std::sin(half_turn * (elapsed - 30) / 30);
    } else if (elapsed < 90) {
        y = 120.0f - 8.0f * std::sin(half_turn * (elapsed - 60) / 30);
    } else if (left <= 15) {
        opacity = left / 15;
    }
    // a little lower than the original's, so it never crosses the card at the top
    colour.a = opacity;
    draw_big_words(canvas, words, std::max(y + 30, 100.0f), colour, banner_scale);
}

// START, or whose: fades in and out and stretches. decomp: bowl_banner_start_func
static void draw_start(Canvas& canvas, const World& world, int watched, const Bowler& bowler, float alpha) {
    const int steps = 60;
    const float elapsed = static_cast<float>(bowler.steps - 1) + alpha;
    if (elapsed < 0 || elapsed >= steps) {
        return;
    }
    const float s = std::sin(half_turn * elapsed / steps);
    const float scale_x = elapsed > static_cast<float>(steps) / 2 ? banner_scale * (1.5f - 0.5f * s) : banner_scale;
    const std::string words =
        count_bowlers(world) > 1 ? std::to_string(watched + 1) + "P START" : std::string("START");
    Colour colour = orange;
    colour.a = s;
    draw_big_words(canvas, words, 240, colour, scale_x);
}

// what the roll was. decomp: bowl_show_roll_result, bowl_show_challenge_result
static void draw_roll_result(Canvas& canvas, const World& world, const Bowler& bowler, float alpha) {
    const float elapsed = static_cast<float>(bowler.steps - 1) + alpha;
    if (!bowler.reached) {
        draw_popup(canvas, "FALL OUT", bad, elapsed, world.bowling.challenge ? banner_steps : fall_out_steps);
        return;
    }
    if (world.bowling.challenge) {
        const bool clear = bowler.standing == 0;
        draw_popup(canvas, clear ? "CLEAR[" : "TRY AGAIN", clear ? good : bad, elapsed, banner_steps);
        return;
    }
    static const char* const strikes[] = {"[",           "STRIKE\\",     "DOUBLE\\",     "TURKEY\\",
                                          "4TH STRIKE\\", "5TH STRIKE\\", "6TH STRIKE\\", "7TH STRIKE\\",
                                          "8TH STRIKE\\", "9TH STRIKE\\", "10TH STRIKE\\", "11TH STRIKE\\",
                                          "PERFECT\\"};
    const ScoreCard& card = bowler.card;
    const auto at = static_cast<std::size_t>(last_roll(world.bowling, card));
    switch (card.kinds[at]) {
    case RollKind::strike: {
        // game 2's Strike counts on to the twentieth. decomp2: bowl_show_strike_result
        if (world.bowling.strike) {
            const int run = std::min<int>(card.strikes, strike_frames);
            const std::string words = run >= strike_frames ? "PERFECT\\"
                                      : run < 4            ? std::string(strikes[run])
                                                           : std::to_string(run) + "TH STRIKE\\";
            draw_popup(canvas, words, good, elapsed, banner_steps);
            break;
        }
        const bool punch_out = card.frame == bowling_frames && card.ball == 3 && card.strikes >= 3 && card.strikes < 12;
        draw_popup(canvas, punch_out ? "PUNCH OUT\\" : strikes[std::min<int>(card.strikes, 12)], good, elapsed,
                   banner_steps);
        break;
    }
    case RollKind::spare:
        draw_popup(canvas, "SPARE[", good, elapsed, banner_steps);
        break;
    case RollKind::pins:
    case RollKind::split:
        if (card.pins[at] > 0) {
            draw_popup(canvas, card.pins[at] == 1 ? std::string("1 PIN") : std::to_string(card.pins[at]) + " PINS",
                       orange, elapsed, banner_steps);
        }
        break;
    default:
        draw_popup(canvas, "MISS", bad, elapsed, banner_steps);
        break;
    }
}

// game 2's REPLAY picture and its arrows, one more every 32 steps of the replay's clock, right edges at
// 515 + 32 n and centred on 446 (NLSPR_DISP_RC). decomp2: bowl_draw_hud's bowlSprReplay0-3
static void draw_replay2(Canvas& canvas, int timer) {
    static constexpr int replay_word = 2, replay_arrow = 20; // in game 2's bmp_bwl.tpl
    const int lit = (std::max(timer, 0) >> 5) & 3;
    canvas.zoom_about = Zoom::corners;
    for (int i = 0; i < 4; ++i) {
        if (i > 0 && lit >= 4 - i) {
            continue;
        }
        const int picture = i == 0 ? replay_word : replay_arrow;
        draw_bitmap(canvas, static_cast<Bitmap>(bank_bwl2 << 8 | picture),
                    {.x = 515.0f + 32.0f * static_cast<float>(i), .y = 446, .align = Align::right_centre});
    }
}

void draw_bowling_banner(Canvas& canvas, const World& world, int watched, const Bowler& bowler, float alpha) {
    if (bowler.state == BowlerState::intro) {
        draw_start(canvas, world, watched, bowler, alpha);
    }
    if (bowler.state == BowlerState::result) {
        draw_roll_result(canvas, world, bowler, alpha);
    }
    if (bowler.state == BowlerState::replay && canvas.bowl2) {
        draw_replay2(canvas, bowler.timer);
    } else if (bowler.state == BowlerState::replay) {
        canvas.zoom_about = Zoom::corners;
        draw_text(canvas, Font::asc_20x20, "REPLAY", {.x = 472, .y = 432});
    }
}

// the blue bar and the game's name over the top. decomp: bowlSprBar, bowlSprTitle, bowlSprLabel
static void draw_title_bar(Canvas& canvas, bool challenge) {
    // the bar goes the whole width of a wide window
    const SpriteFrame frame = sprite_frame(static_cast<int>(static_cast<float>(canvas.renderer.width) * canvas.rect[2]),
                                           static_cast<int>(static_cast<float>(canvas.renderer.height) * canvas.rect[3]));
    const Picture bar = find_picture(canvas, bmp_bwl_result_line);
    if (bar.width > 0) {
        // bowlSprBar's 0xFF0000FF is A, R, G, B: blue, as Dolphin shows it
        bowling_put(canvas, bmp_bwl_result_line, -frame.spread, 24, 0, 0, 1, 1, {0, 0, 1, 0.5f},
                    (640 + 2 * frame.spread) / static_cast<float>(bar.width), 6);
    }
    bowling_put(canvas, bmp_bwl_result_mb, 47, 37, 0, 0, 1, 1);
    if (challenge) {
        bowling_put(canvas, bmp_bwl_result_mode, 423, 46, 0, 1.0f / 3, 1, 2.0f / 3);
    } else {
        bowling_put(canvas, bmp_bwl_result_mode, 428, 46, 0, 0, 0.962963f, 1.0f / 3);
    }
    bowling_put(canvas, bmp_bwl_result_mode, 538, 46, 0, 2.0f / 3, 0.5f, 1);
}

// game 2's names it in words: MONKEY BOWLING 2, and the mode at the right. decomp2: bowl_draw_hud
static void draw_title_words2(Canvas& canvas, const Bowling& bowling) {
    const SpriteFrame frame = sprite_frame(static_cast<int>(static_cast<float>(canvas.renderer.width) * canvas.rect[2]),
                                           static_cast<int>(static_cast<float>(canvas.renderer.height) * canvas.rect[3]));
    const Picture bar = find_picture(canvas, bmp_bwl_result_line);
    if (bar.width > 0) {
        bowling_put(canvas, bmp_bwl_result_line, -frame.spread, 24, 0, 0, 1, 1, {1, 0, 0, 0.5f},
                    (640 + 2 * frame.spread) / static_cast<float>(bar.width), 6);
    }
    draw_text(canvas, Font::text2, "MONKEY BOWLING 2", {.x = 47, .y = 37});
    static const char* const levels[] = {"Level 1", "Level 2", "Level 3"};
    const char* mode = bowling.special ? "SPECIAL MODE" : "NORMAL MODE";
    const char* kind = bowling.special ? levels[std::clamp(bowling.special - 1, 0, 2)]
                       : bowling.nine  ? "9 pins"
                       : bowling.strike ? "Strike"
                                        : nullptr;
    const float right = 611;
    if (!kind) {
        draw_text(canvas, Font::text2, mode, {.x = right, .y = 44.2f, .align = Align::right_top, .scale_x = 0.7f, .scale_y = 0.7f});
        return;
    }
    draw_text(canvas, Font::text2, mode, {.x = right, .y = 33, .align = Align::right_top, .scale_x = 0.7f, .scale_y = 0.7f});
    draw_text(canvas, Font::text2, kind, {.x = right, .y = 50, .align = Align::right_top, .scale_x = 0.7f, .scale_y = 0.7f});
}

// the whole card's frame at the end of ten frames, under the card
void draw_bowling_final_frame(Canvas& canvas, const World& world) {
    draw_dim(canvas, 0.5f);
    if (world.bowling.game == Game::two) {
        draw_title_words2(canvas, world.bowling);
        return;
    }
    draw_title_bar(canvas, false);
}

// the challenge is over: ALL CLEAR or GAME OVER, and how it went. decomp: bowl_challenge_end
void draw_bowling_challenge_end(Canvas& canvas, const World& world, int player, int steps) {
    const ScoreCard& card = world.bowling.bowlers[player].card;
    draw_dim(canvas, 0.5f);
    draw_title_bar(canvas, true);
    const int cleared = std::popcount(card.cleared);
    const bool all = cleared == bowling_patterns;
    Colour colour = all ? good : rgb(255, 0, 32);
    colour.a = std::min(1.0f, static_cast<float>(steps) / 30);
    draw_text(canvas, Font::asc_72x64, all ? "ALL CLEAR" : "GAME OVER",
              {.x = 320, .y = 240, .align = Align::centre, .colour = colour});
    const std::string balls = "Number of balls left " + std::to_string(card.balls_left);
    const std::string patterns_done = "Number of patterns cleared " + std::to_string(cleared);
    const float right = 168 + text_width(Font::text, patterns_done);
    draw_target_text(canvas, right, 384, balls, good, Align::right_top);
    draw_target_text(canvas, right, 408, patterns_done, good, Align::right_top);
}

// the ten patterns and the cursor round the one picked. decomp: bowl_draw_pattern_picker
void draw_bowling_picker(Canvas& canvas, const World& world, const Bowler& bowler) {
    static constexpr float px[bowling_patterns] = {36, 156, 276, 396, 516, 36, 156, 276, 396, 516};
    static constexpr float py[bowling_patterns] = {120, 120, 120, 120, 120, 214, 214, 214, 214, 214};
    static constexpr float spots[pin_count][2] = {{44, 52.8f},   {35.2f, 38.4f}, {52.8f, 38.4f}, {25.6f, 24},
                                                  {44, 24},      {62.4f, 24},    {16.8f, 9.6f},  {35.2f, 9.6f},
                                                  {52.8f, 9.6f}, {71.2f, 9.6f}};
    const ScoreCard& card = bowler.card;
    const float pulse = static_cast<float>(0.8 + 0.2 * std::sin((static_cast<double>(world.tick) + canvas.part) * 0.1047));
    draw_dim(canvas, 0.5f);
    const Picture pins = find_picture(canvas, bmp_bwl_pins_num);
    const float pin_w = static_cast<float>(pins.width) * 0.16f, pin_h = static_cast<float>(pins.height) * 0.4f;
    for (int i = 0; i < bowling_patterns; ++i) {
        const bool cleared = (card.cleared >> i & 1) != 0;
        const Colour tint = cleared              ? rgb(0x60, 0x60, 0x60)
                            : card.pattern == i ? Colour{pulse, pulse, pulse, 1}
                                                : Colour{1, 1, 1, 1};
        bowling_put(canvas, bmp_bwl_pins_base, px[i], py[i], 0, 0, 1, 1, tint, 0.8f, 0.8f);
        for (int pin = 0; pin < pin_count; ++pin) {
            if (!(patterns[i].pins >> pin & 1)) {
                continue;
            }
            const float u = 0.2f * static_cast<float>(pin % 5);
            const float v = pin < 5 ? 0 : 0.5f;
            bowling_put(canvas, bmp_bwl_pins_num, px[i] + spots[pin][0] - pin_w / 2,
                        py[i] + spots[pin][1] - pin_h / 2, u, v, u + 0.2f, v + 0.5f, tint, 0.8f, 0.8f);
        }
    }
    // the cursor: round corners and straight sides
    const float left = px[card.pattern] - 11, top = py[card.pattern] - 13;
    const Colour lit = {1, pulse, pulse, pulse};
    const Picture corner = find_picture(canvas, bmp_bwl_cha_waku_r);
    const float half = static_cast<float>(corner.width) / 2;
    const float corners[4][3] = {{0, 0, 0}, {104, 0, 90}, {104, 88, 180}, {0, 88, 270}};
    for (const auto& at : corners) {
        Look look;
        look.x = left + at[0] + half;
        look.y = top + at[1] + half;
        look.align = Align::centre;
        look.turn = at[2];
        look.colour = lit;
        draw_bitmap(canvas, bmp_bwl_cha_waku_r, look);
    }
    bowling_put(canvas, bmp_bwl_cha_waku_s, left + 8, top, 0, 0, 1, 1, lit, 12, 1);
    bowling_put(canvas, bmp_bwl_cha_waku_s, left + 8, top + 88, 0, 0, 1, 1, lit, 12, 1);
    for (const float x : {left, left + 104}) {
        Look look;
        look.x = x + half;
        look.y = top + 8 + 40;
        look.align = Align::centre;
        look.turn = 90;
        look.scale_x = 10;
        look.colour = lit;
        draw_bitmap(canvas, bmp_bwl_cha_waku_s, look);
    }
    // which, how many are left, and the question
    const Colour pink = rgb(0xF0, 0xC0, 0xC0);
    draw_target_text(canvas, 16, 352,
                     "Pattern" + std::to_string(card.pattern + 1) + " " + patterns[card.pattern].name, pink,
                     Align::left_top);
    const int left_count = bowling_patterns - std::popcount(card.cleared);
    draw_target_text(canvas, 624, 352, std::to_string(left_count) + " Pattern", pink, Align::right_top);
    bowling_put(canvas, bmp_bwl_kiwaku, 76, 398, 0, 0, 1, 1);
    draw_target_text(canvas, 144, 408, "Which will you challenge", good, Align::left_top);
    Look mark = {.x = 498, .y = 420, .align = Align::centre, .colour = good};
    mark.turn = 11.25f * std::sin(canvas_steps(canvas) * 0.05236f);
    draw_text(canvas, Font::text, "?", mark);
}
