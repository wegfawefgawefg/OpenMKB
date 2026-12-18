// decomp: mini_pilot_4.c
#include "screens/target_hud.hpp"

#include "screens/banners.hpp"
#include "screens/player_badge.hpp"
#include "screens/text.hpp"
#include "screens/turn_countdown.hpp"

#include <algorithm>
#include <cstdio>
#include <string>

Bitmap monkey_face(int monkey, bool smiles) {
    static constexpr Bitmap faces[] = {bmp_com_icon_ape_00, bmp_com_icon_gal_00,
                                       bmp_com_icon_kid_00, bmp_com_icon_gol_00};
    static constexpr Bitmap smiling[] = {bmp_com_icon_smile02, bmp_com_icon_gal_smile02,
                                         bmp_com_icon_kid_smile02, bmp_com_icon_gol_smile02};
    return (smiles ? smiling : faces)[monkey & 3];
}

int target_colour_row(int ball_colour) {
    static constexpr int rows[] = {2, 1, 3, 0}; // red, blue, yellow, green
    return rows[ball_colour & 3];
}

// decomp: pilot_print_shadowed
// game 1's picture, or the same one in game 2's bmp_tgt.tpl, which has them in another order and
// lacks the roulette's
Bitmap target_bitmap(const World& world, Bitmap one) {
    static constexpr int order2[60] = {-1, -1, -1, -1, 41, 42, -1, 44, 0, 1, 2, 3, 4, 20, 21, 22, 23, -1, 25, 26, 27, 31, 30, 36, 29, 7, 15, 16, 17, 18, 19, -1, -1, -1, -1, 32, 33, 34, 35, -1, -1, 39, 40, -1, -1, -1, 43, 8, 9, 10, 11, 14, -1, 37, 6, 5, 38, 28, 47, -1};
    const int index = static_cast<int>(one) & 0xFF;
    if (world.target.game != Game::two || (static_cast<int>(one) >> 8) != bank_tgt || index >= 60 || order2[index] < 0) {
        return one;
    }
    return static_cast<Bitmap>(bank_tgt2 << 8 | order2[index]);
}

void draw_target_text(Canvas& canvas, float x, float y, std::string_view text, Colour colour,
                      Align align) {
    Look look = {.x = x + 2, .y = y + 2, .align = align, .colour = {0, 0, 0, colour.a}};
    draw_text(canvas, Font::text, text, look);
    look.x = x;
    look.y = y;
    look.colour = colour;
    draw_text(canvas, Font::text, text, look);
}

// decomp: pilot_draw_main_score
static void draw_score(Canvas& canvas, const World& world, int player) {
    char text[16];
    std::snprintf(text, sizeof text, "%5d", static_cast<int>(world.target.fliers[player].score));
    canvas.anchor = -1;
    draw_bitmap(canvas, monkey_face(world.players[player].monkey, false),
                {.x = 16, .y = 10, .scale_x = 0.5f, .scale_y = 0.325f});
    draw_player_badge(canvas, BadgeFamily::big, player, world.players[player].ball_colour, {.x = 84, .y = 10});
    draw_bitmap(canvas, target_bitmap(world, bmp_tgt_mainscore_moji), {.x = 124, .y = 11});
    draw_text(canvas, Font::target_score_num, text, {.x = 86, .y = 31, .colour = rgb(0, 0, 0)});
    draw_text(canvas, Font::target_score_num, text, {.x = 84, .y = 29});
    canvas.anchor = 0;
}

// the round, and everyone's score. decomp: pilot_draw_standings
static void draw_standings(Canvas& canvas, const World& world) {
    const Target& target = world.target;
    int count = 0;
    for (const Player& player : world.players) {
        count += plays(player);
    }
    const int lone = lone_flier(world);
    char text[16];
    const float x = 528;
    // game 1 alone: the round's plate a row lower and no rows under it
    const bool alone = count == 1 && target.game == Game::one;
    float y = 350 + 24 * static_cast<float>(4 - count) + (alone ? 24 : 0);
    canvas.anchor = 1;
    draw_bitmap(canvas, target_bitmap(world, bmp_tgt_round_waku), {.x = x, .y = y});
    draw_bitmap(canvas, target_bitmap(world, bmp_tgt_round_moji),
                {.x = x + 11, .y = y + 2, .add = rgb(0x5C, 0x3B, 0x1B, 0)});
    std::snprintf(text, sizeof text, target.game == Game::two ? "%d" : "%2d", target.round);
    draw_text(canvas, Font::target_round_num, text, {.x = x + 65, .y = y + 2});
    for (int i = 0; i < max_players && !alone; ++i) {
        const Flier& flier = target.fliers[i];
        if (!plays(world.players[i])) {
            continue;
        }
        y += 24;
        const Picture rows = find_picture(canvas, target_bitmap(world, bmp_tgt_score_waku));
        const float height = static_cast<float>(rows.height) / 4;
        const int row = target_colour_row(world.players[i].ball_colour);
        draw_bitmap_part(canvas, target_bitmap(world, bmp_tgt_score_waku),
                         {0, height * static_cast<float>(row), static_cast<float>(rows.width),
                          height},
                         {.x = x, .y = y});
        std::snprintf(text, sizeof text, "%d:", i + 1);
        draw_text(canvas, Font::target_table_num, text, {.x = x + 4, .y = y + 4});
        std::snprintf(text, sizeof text, "%5d", static_cast<int>(flier.score));
        draw_text(canvas, Font::target_table_num, text, {.x = x + 32, .y = y + 4});
        // whose turn it is
        if (i == lone && target.phase < TargetPhase::over) {
            draw_bitmap(canvas, monkey_face(world.players[i].monkey, false),
                        {.x = x - 36, .y = y, .scale_x = 0.25f, .scale_y = 0.1625f});
        }
        // what this round brought
        if (target.phase == TargetPhase::over && flier.state == FlierState::landed) {
            std::snprintf(text, sizeof text, "+%d", flier.points * power_times(flier));
            draw_text(canvas, Font::asc_16x16p, text,
                      {.x = x - 6, .y = y + 4, .align = Align::right_top,
                       .colour = rgb(255, 255, 80)});
        }
    }
    canvas.anchor = 0;
}

// decomp: pilot_draw_item_row
static void draw_power(Canvas& canvas, const Flier& flier) {
    static constexpr Bitmap pictures[] = {bmp_tgt_item_question, bmp_tgt_item_wind_e,
                                          bmp_tgt_item_stop,     bmp_tgt_item_double,
                                          bmp_tgt_item_heavy,    bmp_tgt_item_triple};
    canvas.anchor = 1;
    canvas.group_x = 640; // the row grows about its corner as one
    canvas.group_y = 0;
    for (int i = 1; i < 6; ++i) {
        const float x = 388 + 48 * static_cast<float>(i - 1);
        const auto power = static_cast<TargetPower>(i);
        const bool held = flier.held == power || flier.power == power;
        draw_bitmap(canvas, pictures[i],
                    {.x = x, .y = 12, .colour = held ? rgb(255, 255, 255) : rgb(90, 90, 90)});
        if (flier.held == power || (flier.power == power && canvas.tick >> 3 & 1)) {
            draw_bitmap(canvas, bmp_tgt_item_selector, {.x = x, .y = 12});
        }
    }
    canvas.group_x = canvas.group_y = -1;
    canvas.anchor = 0;
}

// decomp: pilot_use_item_prompt
static void draw_question(Canvas& canvas, const Flier& flier) {
    if (!flier.flies || flier.held == TargetPower::none || flier.answer != 0) {
        return;
    }
    const Colour dim = rgb(128, 128, 128), lit = rgb(255, 255, 128);
    draw_bitmap(canvas, bmp_tgt_result_line, {.x = 220, .y = 170, .scale_x = 27, .scale_y = 9.4f});
    draw_target_text(canvas, 320, 180, "USE ITEM?", {}, Align::centre_top);
    draw_target_text(canvas, 258, 210, "YES", flier.wants ? lit : dim, Align::left_top);
    draw_target_text(canvas, 354, 210, "NO", flier.wants ? dim : lit, Align::left_top);
}

// who goes now, in their colors
static void draw_turn(Canvas& canvas, const World& world, float y, float alpha) {
    int count = 0;
    for (const Flier& flier : world.target.fliers) {
        count += flier.flies;
    }
    const float apart = std::min(180.0f, 600 / static_cast<float>(std::max(count, 1)));
    const float size = 0.85f * apart / 180;
    float x = 320 - apart * static_cast<float>(count - 1) / 2;
    for (int i = 0; i < max_players; ++i) {
        if (!world.target.fliers[i].flies) {
            continue;
        }
        // the badge as tall as the font's letters at this size
        const float badge = size * 56 / badge_height(BadgeFamily::big);
        draw_player_badge(canvas, BadgeFamily::big, i, world.players[i].ball_colour,
                          {.x = x, .y = y, .align = Align::centre_top, .scale_x = badge, .scale_y = badge,
                           .colour = {1, 1, 1, alpha}});
        x += apart;
    }
}

// in and out again
static float banner_alpha(float steps, float length) {
    return std::clamp(std::min(steps / 15, (length - steps) / 15), 0.0f, 1.0f);
}

// decomp: pilot_draw_round_banner
static void draw_round_banner(Canvas& canvas, const World& world, float steps) {
    const Target& target = world.target;
    const float alpha = banner_alpha(steps, 120);
    if (lone_flier(world) >= 0) {
        draw_turn(canvas, world, 295, alpha);
    }
    if (target.game == Game::two) {
        draw_round_banner2(canvas, world, alpha);
        return;
    }
    Look look = {.x = 320, .y = 215, .align = Align::centre_top, .scale_x = 0.85f,
                 .scale_y = 0.85f};
    look.colour.a = alpha;
    if (target.round == target.rounds) {
        draw_text(canvas, Font::asc_72x64, "ROUND", look);
        look.y = 155;
        draw_text(canvas, Font::asc_72x64, "FINAL", look);
        return;
    }
    draw_text(canvas, Font::asc_72x64, "ROUND " + std::to_string(target.round), look);
}

// what this player got. decomp: pilot_draw_landing_score, pilot_draw_miss
static void draw_landing(Canvas& canvas, const World& world, const Flier& flier, float steps) {
    if (flier.sunk) {
        const float t = static_cast<float>(flier.sunk_steps) + steps;
        if (t < 180) {
            draw_fall_out_banner(canvas, t, 180);
        }
        return;
    }
    const float t = static_cast<float>(flier.done_steps) + steps;
    if (world.target.game == Game::two) {
        draw_landing2(canvas, flier, t);
        return;
    }
    if (flier.state == FlierState::missed && t > 30) {
        Look look = {.x = 320, .y = 215, .align = Align::centre};
        look.colour = rgb(255, 128, 0, std::min((t - 30) / 15, 1.0f));
        draw_text(canvas, Font::asc_72x64, "MISS", look);
        if (flier.opened) {
            draw_bitmap(canvas, target_bitmap(world, bmp_tgt_result_line),
                        {.x = 320, .y = 392, .align = Align::centre, .scale_x = 51,
                         .scale_y = 5.5f});
            draw_target_text(canvas, 320, 392, "CLOSE BALL AND LAND", {}, Align::centre);
        }
    } else if (flier.state == FlierState::landed) {
        const std::string number = std::to_string(flier.points);
        const float grown = std::min(t / 10, 1.0f);
        const float width = 72 * static_cast<float>(number.size());
        const float x = 320 - (width + 80) / 2;
        draw_text(canvas, Font::asc_72x64, number, {.x = x, .y = 170, .scale_y = grown});
        draw_bitmap(canvas, flier.points > 1 ? target_bitmap(world, bmp_tgt_pts) : target_bitmap(world, bmp_tgt_pt),
                    {.x = x + width + 8, .y = 188, .scale_y = grown});
        if (power_times(flier) > 1) {
            draw_target_text(canvas, 320, 135, power_times(flier) == 3 ? "x 3" : "x 2",
                             rgb(255, 255, 80), Align::centre_top);
        }
    }
}

void draw_target_hud(Canvas& canvas, const World& world, int player, float alpha) {
    const Target& target = world.target;
    const float steps = static_cast<float>(target.steps) + alpha;
    const Flier& own = target.fliers[player];
    const int watched = watched_flier(world, player);
    if (target.phase == TargetPhase::results) {
        draw_target_results(canvas, world, steps);
        return;
    }
    const bool two = target.game == Game::two;
    if (two) {
        draw_target_gauges2(canvas, world, watched, steps);
    } else {
        draw_target_gauges(canvas, world, watched, steps);
        draw_score(canvas, world, watched);
        draw_standings(canvas, world);
    }
    if (target.powers_on) {
        draw_power(canvas, target.fliers[watched]);
    }
    draw_turn_countdown(canvas, world, watched, 61);
    if (watched != player && target.phase < TargetPhase::over) {
        // the badge, then whose turn; or WATCHING, then the badge
        const bool turn = lone_flier(world) >= 0;
        const std::string words = turn ? "'S TURN" : "WATCHING";
        const float badge = 1.5f, gap = turn ? 2.0f : 8.0f;
        const float badge_w = badge_width(BadgeFamily::big) * badge;
        const float words_w = text_width(Font::text, words);
        const float left = 320 - (badge_w + gap + words_w) / 2;
        const float badge_x = turn ? left : left + words_w + gap;
        draw_player_badge(canvas, BadgeFamily::big, watched, world.players[watched].ball_colour,
                          {.x = badge_x, .y = 440, .align = Align::left_centre, .scale_x = badge, .scale_y = badge});
        draw_target_text(canvas, turn ? left + badge_w + gap : left, 440, words, rgb(255, 255, 255),
                         Align::left_centre);
    }
    switch (target.phase) {
    case TargetPhase::start:
        draw_round_banner(canvas, world, steps);
        break;
    case TargetPhase::turn:
        draw_turn(canvas, world, 215, banner_alpha(steps, 110));
        break;
    case TargetPhase::wheel:
        draw_target_wheel(canvas, world, player, steps);
        break;
    case TargetPhase::ask:
        draw_question(canvas, own);
        break;
    case TargetPhase::ready:
        draw_ready_banner(canvas, steps);
        break;
    case TargetPhase::play:
        if (steps < go_banner_steps) {
            draw_go_banner(canvas, steps);
        }
        if (is_down(target.fliers[watched])) {
            draw_landing(canvas, world, target.fliers[watched], alpha);
        }
        break;
    case TargetPhase::over:
        draw_landing(canvas, world, own, alpha);
        break;
    case TargetPhase::prize:
    case TargetPhase::results:
        break;
    }
}
