// Game 2's Monkey Target screen while flying: its own pictures (bmp_tgt.tpl), fonts and places, in
// one view. decomp2: mini_pilot_4.c
#include "math/trig.hpp"
#include "render/sprite_frame.hpp"
#include "screens/banners.hpp"
#include "screens/player_badge.hpp"
#include "screens/target_hud.hpp"
#include "screens/text.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

static constexpr float to_mph2 = 134.21985f; // from a step's way

static std::string printed(const char* format, int a, int b = 0) {
    char text[32];
    std::snprintf(text, sizeof text, format, a, b);
    return text;
}

static Bitmap tgt2(int index) {
    return static_cast<Bitmap>((bank_tgt2 << 8) + index);
}

// decomp2: the pictures of bmp_tgt.tpl
inline constexpr int tgt2_mph = 0x00, tgt2_score = 0x01, tgt2_banana = 0x05, tgt2_bananas = 0x06, tgt2_map = 0x07,
                     tgt2_map_arrow = 0x08, tgt2_map_target = 0x09, tgt2_line = 0x0A, tgt2_round = 0x14,
                     tgt2_round_frame = 0x16, tgt2_glow = 0x1C, tgt2_altimeter = 0x1D, tgt2_altimeter_arrow = 0x1E,
                     tgt2_altimeter_bar = 0x1F, tgt2_wind_mph = 0x2F;

// with a dark shadow 2 pixels down and right. decomp2: pilot2_print_shadowed
static void shadowed(Canvas& canvas, Font font, std::string_view text, Look look) {
    const Colour colour = look.colour;
    look.x += 2;
    look.y += 2;
    look.colour = rgb(0x40, 0x40, 0x40, colour.a);
    draw_text(canvas, font, text, look);
    look.x -= 2;
    look.y -= 2;
    look.colour = colour;
    draw_text(canvas, font, text, look);
}

// a seat's 1P to 4P in its colour, or our badge past four
static void draw_badge2(Canvas& canvas, const World& world, int player, Look look) {
    if (player < 4) {
        const char badge[2] = {static_cast<char>('0' + target_colour_row(world.players[player].ball_colour) * 4 + player), 0};
        draw_text(canvas, Font::target2_player, badge, look);
        return;
    }
    draw_player_badge(canvas, BadgeFamily::big, player, world.players[player].ball_colour, look);
}

// the face, badge, SCORE and the score in the top left; the rest of the party's small boxes down
// the top right (ours: the original has one view each). decomp2: pilot2_draw_score_boxes
// on a wide window game 2 stretches this HUD with the screen, so each group goes where its own x
// does (pivot_anchor): the original sets no pivots for it (decomp2: mini_pilot_4.c)
static void draw_scores2(Canvas& canvas, const World& world, int player) {
    char text[16];
    canvas.anchor = pivot_anchor(24);
    draw_bitmap(canvas, monkey_face(world.players[player].monkey, false),
                {.x = 24, .y = 24, .scale_x = 0.4375f, .scale_y = 0.296875f});
    draw_badge2(canvas, world, player, {.x = 84, .y = 24});
    draw_bitmap(canvas, tgt2(tgt2_score), {.x = 116, .y = 24});
    std::snprintf(text, sizeof text, "%6d", static_cast<int>(world.target.fliers[player].score));
    shadowed(canvas, Font::target2_num_16x20, text, {.x = 84, .y = 42});

    canvas.anchor = pivot_anchor(624);
    const int lone = lone_flier(world);
    float y = 16;
    for (int i = 0; i < max_players; ++i) {
        if (i == player || !plays(world.players[i])) {
            continue;
        }
        std::snprintf(text, sizeof text, "%6d", static_cast<int>(world.target.fliers[i].score));
        const float right = 624, width = text_width(Font::target2_num_12x16, text);
        shadowed(canvas, Font::target2_num_12x16, text, {.x = right - width, .y = y});
        draw_badge2(canvas, world, i, {.x = right - width - 4, .y = y, .align = Align::right_top});
        // whose turn it is
        if (i == lone && world.target.phase < TargetPhase::over) {
            draw_bitmap(canvas, monkey_face(world.players[i].monkey, false),
                        {.x = right - width - 44, .y = y - 2, .align = Align::right_top, .scale_x = 0.25f,
                         .scale_y = 0.1625f});
        }
        y += 22;
    }
    canvas.anchor = 0;
}

// the wind's speed under its arrow. decomp2: pilot2_draw_wind_speed
static void draw_wind2(Canvas& canvas, const World& world) {
    char text[16];
    canvas.anchor = pivot_anchor(30);
    draw_bitmap(canvas, tgt2(tgt2_wind_mph), {.x = 30, .y = 158});
    std::snprintf(text, sizeof text, "%2d", to_int(to_mph2 * 1.5f * length(world.target.wind)));
    draw_text(canvas, Font::target2_wind_num, text, {.x = 42, .y = 213});
    canvas.anchor = 0;
}

// the targets around the camera, turned with it; one past the edge is an arrow on the rim.
// decomp2: pilot2_draw_minimap, pilot2MapTargets
static void draw_map2(Canvas& canvas, const World& world, int player, float steps) {
    struct MapTarget {
        float z, size;
    };
    static constexpr MapTarget targets[target_stages][3] = {
        {{-500, 0.8f}, {-1000, 0.8f}, {-1500, 0.8f}}, {{-500, 0.8f}}, {{-500, 0.8f}}};
    static constexpr int counts[target_stages] = {3, 1, 1};
    constexpr float x = 60, y = 270, radius = 28;
    canvas.anchor = pivot_anchor(x);
    draw_bitmap(canvas, tgt2(tgt2_map), {.x = x, .y = y, .align = Align::centre, .colour = {1, 1, 1, 0.7f}});
    const PlayCamera& camera = world.players[player].camera;
    const float yaw = static_cast<float>(camera.rot.y) * 9.5873799e-5f;
    const int stage = std::clamp<int>(world.target.stage, 0, target_stages - 1);
    const int tick = static_cast<int>(steps) & 0x1F;
    const float blink = 0.5f + 0.5f * (1 - std::fabs(2 * (static_cast<float>(tick) / 31 - 0.5f)));
    for (int i = 0; i < counts[stage]; ++i) {
        // in the camera's turn: x across, z ahead (less is further)
        const float wx = -camera.eye.x, wz = targets[stage][i].z - camera.eye.z;
        float vx = wx * std::cos(yaw) - wz * std::sin(yaw);
        float vz = wx * std::sin(yaw) + wz * std::cos(yaw);
        const float far = std::sqrt(vx * vx + vz * vz);
        Look look = {.align = Align::centre, .colour = {1, 1, 1, blink}};
        Bitmap picture = tgt2(tgt2_map_target);
        float size = targets[stage][i].size;
        if (far >= 900) {
            vx *= 900 / far;
            vz *= 900 / far;
            look.turn = std::atan2(vx, -vz) * 57.29578f;
            picture = tgt2(tgt2_map_arrow);
            size = 1;
        }
        look.x = x + vx * radius / 900;
        look.y = y + vz * radius / 900;
        look.scale_x = look.scale_y = 0.8f * size;
        draw_bitmap(canvas, picture, look);
    }
    canvas.anchor = 0;
}

// the height: the ball on the scale, glowing while it stalls; in a split view smaller, higher and
// without the marks and numbers (the original's 0.8 from 50 down; the numbers are its 8x10 brown font). decomp2: pilot2_draw_altitude
static void draw_altitude2(Canvas& canvas, const World& world, int player, float steps) {
    static constexpr int balls[4] = {0x22, 0x20, 0x23, 0x21};
    const Flier& flier = world.target.fliers[player];
    const float height = world.balls[player].pos.y;
    const bool one_view = canvas.rect[2] > 0.75f && canvas.rect[3] > 0.75f;
    const float scale = one_view ? 1.0f : 0.8f;
    // ours: below the rest of the party's boxes down the top right
    int others = 0;
    for (int i = 0; i < max_players; ++i) {
        others += i != player && plays(world.players[i]);
    }
    const float below_boxes = 16 + 22 * static_cast<float>(others) + (one_view ? 8 : 4);
    const float x = 640 - 38, y = std::max(one_view ? 158.0f : 50.0f, below_boxes);
    canvas.anchor = pivot_anchor(x + 19);
    canvas.group_y = y;
    draw_bitmap(canvas, tgt2(tgt2_altimeter), {.x = x, .y = y, .scale_x = scale, .scale_y = scale});
    const float h = std::clamp(141 - 0.705f * height, -4.0f, 181.0f) * scale;
    const float bx = x - 8 - 48 * scale, by = y - 1 + h;
    const Look sized = {.scale_x = scale, .scale_y = scale};
    Look look = sized;
    look.x = x - 7 * scale;
    look.y = by;
    draw_bitmap(canvas, tgt2(tgt2_altimeter_arrow), look);
    look.x = bx + 9 * scale;
    look.y = by - 19 * scale;
    draw_bitmap(canvas, tgt2(balls[target_colour_row(world.players[player].ball_colour)]), look);
    if (flier.stall) {
        // ours: the original grows it over 20 steps from the stall; we have only whether it stalls
        draw_bitmap(canvas, tgt2(tgt2_glow), {.x = bx + 10, .y = by + 10, .align = Align::centre, .scale_x = scale,
                                              .scale_y = scale * scale, .blend = SpriteBlend::add});
    }
    draw_bitmap(canvas, monkey_face(world.players[player].monkey, false),
                {.x = bx + 15 * scale, .y = by - 9 * scale, .scale_x = 0.25f * scale, .scale_y = 0.1625f * scale});
    if (!one_view) {
        canvas.anchor = 0;
        return;
    }
    for (const float bar : {5.0f, 76.0f, 147.0f}) {
        draw_bitmap(canvas, tgt2(tgt2_altimeter_bar), {.x = x - 24, .y = y + bar, .scale_x = 3, .scale_y = 0.25f});
    }
    if (h > -4) {
        draw_text(canvas, Font::target2_altitude_num, "200", {.x = x - 24, .y = y - 5});
    } else if ((to_int(steps) >> 3) & 1) {
        draw_text(canvas, Font::target2_altitude_num, std::to_string(to_int(height)), {.x = x - 24, .y = y - 5});
    }
    draw_text(canvas, Font::target2_altitude_num, "100", {.x = x - 24, .y = y + 66});
    draw_text(canvas, Font::target2_altitude_num, "0", {.x = x - 8, .y = y + 137});
    canvas.anchor = 0;
}

// the ball's speed in the bottom right. decomp2: pilot2_draw_ball_speed
static void draw_speed2(Canvas& canvas, const World& world, int player) {
    canvas.anchor = pivot_anchor(560);
    char text[16];
    std::snprintf(text, sizeof text, "%3d", to_int(to_mph2 * length(world.balls[player].vel)));
    draw_text(canvas, Font::target2_speed_num, text, {.x = 640 - 102, .y = 450});
    draw_bitmap(canvas, tgt2(tgt2_mph), {.x = 640 - 102 + 45, .y = 450});
    canvas.anchor = 0;
}

// the round in the bottom left. decomp2: pilot2_draw_round
static void draw_round2(Canvas& canvas, const World& world) {
    constexpr float x = 16, y = 443;
    const Colour brown = rgb(0x5C, 0x3B, 0x1B, 0);
    canvas.anchor = pivot_anchor(x);
    draw_bitmap(canvas, tgt2(tgt2_round_frame), {.x = x, .y = y});
    draw_bitmap(canvas, tgt2(tgt2_round), {.x = x + 11, .y = y + 2, .add = brown});
    draw_text(canvas, Font::target2_round_num, printed("%2d", world.target.round),
              {.x = x + 65, .y = y + 2, .colour = rgb(0, 0, 0), .add = brown});
    canvas.anchor = 0;
}

void draw_target_gauges2(Canvas& canvas, const World& world, int player, float steps) {
    // the wind and the map keep together, and the altitude's pieces, when a short view shrinks them
    canvas.group_x = 30;
    canvas.group_y = 158;
    draw_wind2(canvas, world);
    draw_map2(canvas, world, player, steps);
    canvas.group_x = 602;
    draw_altitude2(canvas, world, player, steps);
    canvas.group_x = canvas.group_y = -1;
    draw_speed2(canvas, world, player);
    draw_scores2(canvas, world, player);
    draw_round2(canvas, world);
}

// ROUND n, or FINAL ROUND. decomp2: pilot2_draw_round_banner
void draw_round_banner2(Canvas& canvas, const World& world, float alpha) {
    const Target& target = world.target;
    Look look = {.x = 320, .y = 215, .align = Align::centre_top, .scale_x = 0.85f, .scale_y = 0.85f};
    look.colour.a = alpha;
    if (target.round >= target.rounds) {
        draw_text(canvas, Font::asc2_72x64, "ROUND", look);
        look.y = 155;
        draw_text(canvas, Font::asc2_72x64, "FINAL", look);
        return;
    }
    draw_text(canvas, Font::asc2_72x64, printed("ROUND %d", target.round), look);
}

// MISS and the hint; or the points with the bananas picture, and "points X n" above.
// decomp2: pilot2_show_miss, pilot2_draw_close_hint, pilot2_draw_landing_score
void draw_landing2(Canvas& canvas, const Flier& flier, float t) {
    if (flier.state == FlierState::missed && t > 30) {
        Look look = {.x = 320, .y = 240 - 25 * 0.85f, .align = Align::centre, .scale_x = 0.85f, .scale_y = 0.85f};
        look.colour.a = std::min((t - 30) / 15, 1.0f);
        draw_text(canvas, Font::asc2_72x64, "MISS", look);
        if (flier.opened) {
            const float y = 240 + 180 * 0.85f;
            draw_bitmap(canvas, tgt2(tgt2_line), {.x = 320, .y = y + 14 * 0.85f, .align = Align::centre,
                                                  .scale_x = 51 * 0.85f, .scale_y = 5.5f * 0.85f});
            Look hint = {.x = 322, .y = y + 2, .align = Align::centre_top, .scale_x = 0.85f, .scale_y = 0.85f,
                         .colour = rgb(0, 0, 0)};
            draw_text(canvas, Font::text2, "CLOSE BALL AND LAND", hint);
            hint.x -= 2;
            hint.y -= 2;
            hint.colour = rgb(255, 255, 255);
            draw_text(canvas, Font::text2, "CLOSE BALL AND LAND", hint);
        }
        return;
    }
    if (flier.state != FlierState::landed) {
        return;
    }
    const int times = power_times(flier);
    const int total = flier.points * times;
    const std::string number = std::to_string(total);
    const float width = text_width(Font::asc2_72x64, number);
    const float x = 320 - (width + 8 + 80) / 2, y = 170;
    draw_text(canvas, Font::asc2_72x64, number, {.x = x, .y = y});
    const float picture_x = x + width + 8;
    draw_bitmap(canvas, tgt2(total == 1 ? tgt2_banana : tgt2_bananas), {.x = picture_x, .y = y + 18});
    if (times > 1) {
        const std::string sum = printed("%d X %d", static_cast<int>(flier.points), times);
        draw_text(canvas, Font::asc2_72x64, sum,
                  {.x = picture_x, .y = y - 40, .align = Align::right_top, .scale_x = 0.5f, .scale_y = 0.5f,
                   .colour = rgb(255, 255, 0)});
    }
}
