// decomp: mini_pilot_4.c
#include "math/trig.hpp"
#include "screens/target_hud.hpp"
#include "screens/text.hpp"
#include "view/ball.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

static constexpr float to_mph = 134.2198f; // from a step's way

// the pictures only have four colours; these ten are the balls'
Colour target_ball_colour(int index) {
    static constexpr Colour colours[ball_colours] = {
        {1, 0.2f, 0.2f, 1}, {0.3f, 0.4f, 1, 1}, {1, 1, 0.2f, 1},    {0.2f, 0.9f, 0.3f, 1},
        {0.7f, 0.3f, 1, 1}, {0.4f, 0.9f, 1, 1}, {1, 0.6f, 0.1f, 1}, {0.4f, 0.3f, 1, 1},
        {0.9f, 0.2f, 0.6f, 1}, {0.7f, 1, 0.3f, 1}};
    return colours[index % ball_colours];
}

// decomp: pilot_draw_altimeter
static void draw_altimeter(Canvas& canvas, const World& world, int player, float steps) {
    const Flier& flier = world.target.fliers[player];
    const int colour = world.players[player].ball_colour;
    const float height = world.balls[player].pos.y;
    draw_bitmap(canvas, target_bitmap(world, bmp_tgt_altimeter), {.x = 40, .y = 292});
    for (const float y : {297.0f, 368.0f, 439.0f}) {
        draw_bitmap(canvas, target_bitmap(world, bmp_tgt_altimeter_bar),
                    {.x = 16, .y = y, .scale_x = 3, .scale_y = 0.25f,
                     .add = {1, 1, 1, 0}});
    }
    const float marker = std::max(-4.0f, 141 - 0.705f * height);
    char text[16] = "200";
    Look top = {.x = 16, .y = 287, .add = {1, 1, 1, 0}};
    if (marker <= -4) {
        std::snprintf(text, sizeof text, "%3d", to_int(height));
        top.add = to_int(steps) / 8 % 2 ? rgb(255, 160, 80, 0) : rgb(255, 255, 255, 0);
    }
    draw_text(canvas, Font::target_altitude_num, text, top);
    draw_text(canvas, Font::target_altitude_num, "100", {.x = 16, .y = 358, .add = {1, 1, 1, 0}});
    draw_text(canvas, Font::target_altitude_num, "0", {.x = 32, .y = 429, .add = {1, 1, 1, 0}});

    const Bitmap capsules[] = {target_bitmap(world, bmp_tgt_altimeter_capsule_r), target_bitmap(world, bmp_tgt_altimeter_capsule_b),
                                          target_bitmap(world, bmp_tgt_altimeter_capsule_y), target_bitmap(world, bmp_tgt_altimeter_capsule_g)};
    const float x = 48, y = 291 + std::min(marker, 160.0f);
    draw_bitmap(canvas, target_bitmap(world, bmp_tgt_altimeter_arrow), {.x = x, .y = y});
    draw_bitmap(canvas, capsules[colour & 3], {.x = x + 9, .y = y - 19});
    if (flier.stall) {
        const float size = 0.8f + 0.2f * std::sin(steps * 0.31f);
        draw_bitmap(canvas, target_bitmap(world, bmp_tgt_fukidashi_e),
                    {.x = x + 50, .y = y + 3, .align = Align::left_centre, .scale_x = size,
                     .scale_y = size});
    }
    draw_bitmap(canvas, monkey_face(world.players[player].monkey, false),
                {.x = x + 15, .y = y - 9, .scale_x = 0.25f, .scale_y = 0.1625f});
}

struct RadarTarget {
    float x, z, size;
};

// up is the way the camera looks. decomp: pilot_draw_radar
static void draw_radar(Canvas& canvas, const World& world, int player) {
    static constexpr RadarTarget targets[target_stages][5] = {
        {{0, -200, 0.8f}, {0, -450, 0.8f}, {0, -650, 0.8f}, {200, -450, 0.6f}, {-200, -450, 0.6f}},
        {{-350, -400, 0.8f}, {0, -400, 0.8f}, {350, -398, 0.8f}, {0, -650, 0.6f}},
        {{480, -315, 0.8f}, {-480, -315, 0.8f}, {0, -300, 0.6f}, {0, -600, 0.8f}},
    };
    constexpr float centre_x = 48, centre_y = 246;
    const Vec3 from = world.balls[player].pos;
    const float yaw = static_cast<float>(world.players[player].camera.rot.y) * 9.5873799e-5f;
    const float across_x = std::cos(yaw), across_z = -std::sin(yaw);
    draw_bitmap(canvas, target_bitmap(world, bmp_tgt_radar), {.x = centre_x, .y = centre_y, .align = Align::centre});
    for (const RadarTarget& target : targets[world.target.stage]) {
        if (target.size == 0) {
            continue;
        }
        const float x = target.x - from.x, z = target.z - from.z;
        float right = x * across_x + z * across_z;
        float down = -x * across_z + z * across_x;
        const float far = std::sqrt(right * right + down * down);
        Look look = {.align = Align::centre, .colour = rgb(255, 32, 32)};
        if (far <= 1000) {
            look.x = centre_x + right * 0.03f;
            look.y = centre_y + down * 0.03f;
            look.scale_x = look.scale_y = target.size;
            draw_bitmap(canvas, target_bitmap(world, bmp_tgt_radar_target), look);
        } else {
            look.x = centre_x + right / far * 30;
            look.y = centre_y + down / far * 30;
            look.turn = std::atan2(right, -down) * 57.29578f;
            draw_bitmap(canvas, target_bitmap(world, bmp_tgt_radar_arrow), look);
        }
    }
    // the others
    for (int i = 0; i < max_players; ++i) {
        const Flier& flier = world.target.fliers[i];
        if (i == player || !flier.in || flier.sunk) {
            continue;
        }
        const float x = world.balls[i].pos.x - from.x, z = world.balls[i].pos.z - from.z;
        const float right = x * across_x + z * across_z;
        const float down = -x * across_z + z * across_x;
        if (right * right + down * down < 1000 * 1000) {
            draw_bitmap(canvas, target_bitmap(world, bmp_tgt_radar_target),
                        {.x = centre_x + right * 0.03f, .y = centre_y + down * 0.03f,
                         .align = Align::centre, .scale_x = 0.3f, .scale_y = 0.3f,
                         .colour = target_ball_colour(world.players[i].ball_colour)});
        }
    }
}

void draw_target_gauges(Canvas& canvas, const World& world, int player, float steps) {
    char text[16];
    canvas.anchor = -1;
    // one column down the left: it grows about the left edge's middle, so its pieces keep together
    canvas.group_x = 40;
    canvas.group_y = 240;
    draw_bitmap(canvas, target_bitmap(world, bmp_tgt_wind_waku_e), {.x = 18, .y = 132});
    std::snprintf(text, sizeof text, "%2d",
                  to_int(to_mph * length(world.target.wind)));
    draw_text(canvas, Font::target_wind_num, text, {.x = 30, .y = 187});
    draw_radar(canvas, world, player);
    draw_altimeter(canvas, world, player, steps);
    std::snprintf(text, sizeof text, "%3d",
                  to_int(to_mph * length(world.balls[player].vel)));
    draw_text(canvas, Font::target_speed_num, text, {.x = 12, .y = 452});
    draw_bitmap(canvas, bmp_com_game_icon_mph, {.x = 70, .y = 449});
    canvas.group_x = canvas.group_y = -1;
    canvas.anchor = 0;
}
