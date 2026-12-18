// decomp: mini_pilot_4.c
#include "screens/target_hud.hpp"
#include "screens/prompts.hpp"
#include "screens/player_badge.hpp"
#include "screens/text.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

// slides in from the right, and out again. decomp: pilot_draw_roulette
void draw_target_wheel(Canvas& canvas, const World& world, int player, float steps) {
    const Bitmap pictures[] = {target_bitmap(world, bmp_tgt_item_jama_kumo), target_bitmap(world, bmp_tgt_item_jama_kumo),
                                          target_bitmap(world, bmp_tgt_item_jama_toge), target_bitmap(world, bmp_tgt_item_jama_bomb)};
    const Target& target = world.target;
    const float in = target.wheel == WheelState::leave
                         ? 180 - static_cast<float>(target.wheel_steps)
                         : steps;
    // in from past the window's right edge to the middle over 20 steps
    const float x = 320 + (480 + screen_spread(canvas)) * (1 - std::clamp(in, 0.0f, 20.0f) / 20), y = 240;
    constexpr float slot_turn = -360.0f / wheel_slots; // the other way round
    Look centre = {.x = x, .y = y, .align = Align::centre};
    Look spoke = {.x = x, .y = y, .align = Align::centre_bottom};
    canvas.group_x = 320; // it slides in to the middle and grows about it as one
    canvas.group_y = 240;

    draw_bitmap(canvas, target_bitmap(world, bmp_tgt_roulette_waku), centre);
    // the slots with something in them
    for (int i = 0; i < wheel_slots; ++i) {
        if (target.wheel_prizes[i] != TargetPrize::nothing) {
            Look slot = spoke;
            slot.turn = slot_turn * static_cast<float>(i);
            slot.colour = {0, 0, 0, 0.7f};
            slot.add = rgb(255, 146, 48, 0);
            draw_bitmap(canvas, target_bitmap(world, bmp_tgt_roulette_frame36), slot);
        }
    }
    // the one it is on
    if (target.wheel <= WheelState::stopped || canvas.tick >> 2 & 1) {
        Look slot = spoke;
        slot.turn = slot_turn * static_cast<float>(target.wheel_pick);
        slot.colour = rgb(255, 230, 230, 0.82f);
        draw_bitmap(canvas, target_bitmap(world, bmp_tgt_roulette_frame36), slot);
    }
    for (int i = 0; i < wheel_slots; ++i) {
        spoke.turn = slot_turn * (static_cast<float>(i) + 0.5f);
        draw_bitmap(canvas, target_bitmap(world, bmp_tgt_roulette_bar), spoke);
    }
    draw_bitmap(canvas, target_bitmap(world, bmp_tgt_roulette_ball), centre);
    for (int i = 0; i < wheel_slots; ++i) {
        if (target.wheel_prizes[i] != TargetPrize::nothing) {
            const float angle = static_cast<float>(i) * 6.2831853f / wheel_slots;
            draw_bitmap(canvas, pictures[static_cast<int>(target.wheel_prizes[i])],
                        {.x = x - 73 * std::sin(angle), .y = y - 73 * std::cos(angle),
                         .align = Align::centre, .scale_x = 1.125f, .scale_y = 1.125f});
        }
    }
    centre.scale_x = 0.5f;
    centre.scale_y = 0.325f;
    draw_bitmap(canvas, monkey_face(world.players[player].monkey, false), centre);
    canvas.group_x = canvas.group_y = -1;

    if (target.wheel == WheelState::spin && steps > 15) {
        // the strip and its words grow together about the middle
        canvas.group_x = 320;
        canvas.group_y = 390;
        draw_bitmap(canvas, target_bitmap(world, bmp_tgt_result_line),
                    {.x = 162, .y = 382, .scale_x = 39, .scale_y = 5});
        draw_prompt_words(canvas, canvas.seat, "PRESS {accept}", 320, 390, Align::centre_top, {1, 1, 1, 1}, 1);
        canvas.group_x = canvas.group_y = -1;
    }
}

// the disc's own four glyphs: 0, 1, 5 and a dash, as '0' to '3'. decomp: pilot_draw_results
static void draw_round_count(Canvas& canvas, const World& world) {
    const Bitmap glyphs = target_bitmap(world, bmp_tgt_result_num);
    const Picture picture = find_picture(canvas, glyphs);
    const float cell_x = static_cast<float>(picture.width) / 2, cell_y = static_cast<float>(picture.height) / 2;
    const int rounds = world.target.rounds;
    const char* count = rounds == 15 ? "12" : rounds == 10 ? "10" : "2";
    const float at = rounds >= 10 ? 424 : 436;
    const auto glyph = [&](char c, float x) {
        const int i = c - '0';
        draw_bitmap_part(canvas, glyphs, {cell_x * static_cast<float>(i % 2), cell_y * static_cast<float>(i / 2), cell_x, cell_y},
                         {.x = x, .y = 47, .scale_x = 12 / cell_x, .scale_y = 14 / cell_y});
    };
    glyph('3', rounds >= 10 ? 415 : 422);
    for (int i = 0; count[i] != 0; ++i) {
        glyph(count[i], at + 12 * static_cast<float>(i));
    }
}

// decomp: pilot_draw_results
void draw_target_results(Canvas& canvas, const World& world, float steps) {
    const Bitmap labels[] = {target_bitmap(world, bmp_tgt_result_waku_g), target_bitmap(world, bmp_tgt_result_waku_b),
                                        target_bitmap(world, bmp_tgt_result_waku_r), target_bitmap(world, bmp_tgt_result_waku_y)};
    std::array<int, max_players> order;
    const int count = target_standings(world, order);
    // the sheet covers the window: no bigger than at 100%, as the window's own 2D
    const float zoom = canvas.zoom;
    canvas.zoom = std::min(zoom, 1.0f);
    draw_bitmap(canvas, target_bitmap(world, bmp_tgt_result_line),
                {.x = 320, .y = 24, .align = Align::centre_top, .scale_x = 200, .scale_y = 6});
    draw_bitmap(canvas, target_bitmap(world, bmp_tgt_result_mt), {.x = 46, .y = 37});
    // "- 5 ROUND FLIGHT -" grows about its corner as one
    canvas.group_x = 640;
    canvas.group_y = 0;
    draw_bitmap(canvas, target_bitmap(world, bmp_tgt_result_round), {.x = 453, .y = 47});
    draw_round_count(canvas, world);
    canvas.group_x = canvas.group_y = -1;
    char text[16];

    const int rows = count > 1 ? (count + 1) / 2 : 1;
    const float size = rows > 3 ? 0.82f : 1;
    const float left = count > 1 ? 320 - 240 * size : 200;
    // the original's 190 for one or two, 160 for three or four; more (ours) centre their rows the same way
    const float top = count <= 2 ? 190 : count <= 4 ? 160 : 278 - 52 * size * static_cast<float>(rows);
    canvas.group_x = 320; // the cards grow about the middle as one
    canvas.group_y = 240;
    for (int i = 0; i < count; ++i) {
        const int player = order[i];
        const int score = world.target.fliers[player].score;
        const int monkey = world.players[player].monkey;
        const float x = left + (i % 2 ? 240 * size : 0);
        const float y = top + 104 * size * static_cast<float>(i / 2);
        const float counting = 2 * std::sqrt(static_cast<float>(score)) + 90;
        const float part = std::clamp((steps - 30) / counting, 0.0f, 1.0f);
        const auto at = [&](float right, float down) {
            return Look{.x = x + right * size, .y = y + down * size, .scale_x = size,
                        .scale_y = size};
        };
        draw_bitmap(canvas, labels[target_colour_row(world.players[player].ball_colour)], at(0, 0));
        draw_bitmap(canvas, target_bitmap(world, bmp_tgt_result_waku), at(104, 0));
        Look face = at(58, 46);
        face.align = Align::centre;
        face.scale_x *= 0.5f;
        face.scale_y *= 0.325f;
        draw_bitmap(canvas, monkey_face(monkey, i == 0 && part >= 1), face);
        draw_bitmap(canvas, target_bitmap(world, bmp_tgt_mainscore_moji), at(103, 25));
        draw_player_badge(canvas, BadgeFamily::big, player, world.players[player].ball_colour, at(44, 66));
        std::snprintf(text, sizeof text, "%5d",
                      static_cast<int>(static_cast<float>(score) * part));
        draw_text(canvas, Font::target_score_num, text, at(130, 47));
    }
    canvas.group_x = canvas.group_y = -1;
    canvas.zoom = zoom;
}
