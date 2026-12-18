// decomp: mini_golf_5.c
#include "screens/golf_hud.hpp"
#include "view/golf_view.hpp"
#include "screens/prompts.hpp"

#include "render/sprite_frame.hpp"
#include "screens/player_badge.hpp"
#include "screens/target_hud.hpp"
#include "screens/text.hpp"
#include "screens/turn_countdown.hpp"
#include "screens/ui.hpp"
#include "world/world.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <string>

static const Colour white = {1, 1, 1, 1};
static const Colour black = {0, 0, 0, 1};
static const Colour shot_yellow = rgb(0xFB, 0xE1, 0x02);
static const Colour par_orange = rgb(0xFB, 0x53, 0x02);
static const Colour plate_blue = rgb(0x22, 0x38, 0xA7);
static const Colour cup_yellow = rgb(0xFF, 0xE3, 0x00);
static const Colour above_blue = rgb(0x1F, 0x9C, 0xFF);
static const Colour below_red = rgb(0xFF, 0x09, 0x00);

// the stroke digit's colour, yellow-green to red. decomp: strokeColors
static Colour stroke_colour(int stroke) {
    static const int colours[most_strokes] = {0xCDFA00, 0xE5F200, 0xFBE102, 0xF6C307, 0xF1A70C,
                                              0xEF8D10, 0xEB7114, 0xE95E16, 0xE74B1A};
    const int c = colours[std::clamp(stroke, 1, most_strokes) - 1];
    return rgb(c >> 16, (c >> 8) & 0xFF, c & 0xFF);
}

void draw_cell(Canvas& canvas, Bitmap bitmap, int columns, int rows, int index, const Look& look) {
    const Picture picture = find_picture(canvas, bitmap);
    const float w = static_cast<float>(picture.width) / static_cast<float>(columns);
    const float h = static_cast<float>(picture.height) / static_cast<float>(rows);
    const Part part = {w * static_cast<float>(index % columns), h * static_cast<float>(index / columns), w, h};
    draw_bitmap_part(canvas, bitmap, part, look);
}

float draw_digits(Canvas& canvas, Bitmap bitmap, int rows, int number, float x, float y, float step,
                  Colour colour, bool shadow) {
    const std::string text = std::to_string(std::max(number, 0));
    for (const char c : text) {
        if (shadow) {
            draw_cell(canvas, bitmap, 5, rows, c - '0', {.x = x + 2, .y = y + 2, .colour = black});
        }
        draw_cell(canvas, bitmap, 5, rows, c - '0', {.x = x, .y = y, .colour = colour});
        x += step;
    }
    return x;
}

// decomp: spr_0190, a row per colour and a column per number; 5P to 8P and colours past four built alike
void draw_golf_tag(Canvas& canvas, const World& world, int player, float x, float y, float scale,
                   float alpha) {
    draw_player_badge(canvas, BadgeFamily::big, player, world.players[player].ball_colour,
                      {.x = x, .y = y, .scale_x = scale, .scale_y = scale, .colour = {1, 1, 1, alpha}});
}

// decomp: golf_get_stroke_grade
int golf_grade(const World& world, int player) {
    const int took = world.golf.golfers[player].strokes[world.golf.hole];
    return took < 2 ? 0 : took < 4 ? 1 : 2;
}

// decomp: golf_draw_face_good, golf_draw_face_even, golf_draw_face_bad
void draw_golf_face(Canvas& canvas, int monkey, int grade, float x, float y, float scale_x,
                    float scale_y, float alpha) {
    struct Frames {
        const std::uint16_t* frames;
        int count;
    };
    static const std::uint16_t good_aiai[] = {15, 72, 72, 72};
    static const std::uint16_t good_meemee[] = {32, 32, 49, 49, 49, 49, 49, 49, 49};
    static const std::uint16_t good_baby[] = {51, 51, 65, 65, 65, 65, 65, 65};
    static const std::uint16_t good_gongon[] = {3, 93, 93, 93, 93};
    static const std::uint16_t bad_aiai[] = {15, 18, 18, 18};
    static const std::uint16_t bad_meemee[] = {32, 32, 35, 35, 35, 35, 35, 35, 35};
    static const std::uint16_t bad_baby[] = {51, 51, 54, 54, 54, 54, 54, 54};
    static const std::uint16_t bad_gongon[] = {3, 8, 8, 8, 8};
    static const std::uint16_t even_aiai[] = {15, 15, 15, 15, 15, 15, 15, 15, 25, 25, 15, 15, 25, 15, 15};
    static const std::uint16_t even_meemee[] = {32, 32, 32, 32, 32, 32, 32, 32, 41, 41, 32};
    static const std::uint16_t even_baby[] = {51, 51, 51, 51, 59, 59, 51, 51, 51};
    static const std::uint16_t even_gongon[] = {3, 3, 3, 3, 3, 3, 3, 79, 79};
    static const Frames faces[3][4] = {
        {{good_aiai, 4}, {good_meemee, 9}, {good_baby, 8}, {good_gongon, 5}},
        {{even_aiai, 15}, {even_meemee, 11}, {even_baby, 9}, {even_gongon, 9}},
        {{bad_aiai, 4}, {bad_meemee, 9}, {bad_baby, 8}, {bad_gongon, 5}},
    };
    const Frames& anim = faces[std::clamp(grade, 0, 2)][monkey & 3];
    // back and forth through the frames, each fading into the next
    const int loop = anim.count * 2 - 2;
    const auto frame_at = [&](int n) {
        const int f = ((n % loop) + loop) % loop;
        return f >= anim.count ? loop - f : f;
    };
    const int n = static_cast<int>(canvas.tick >> 3);
    Look look = {.x = x, .y = y, .align = Align::centre, .scale_x = scale_x, .scale_y = scale_y,
                 .colour = {1, 1, 1, alpha}};
    draw_bitmap(canvas, static_cast<Bitmap>(anim.frames[frame_at(n - 1)]), look);
    look.colour.a = alpha * (1 - static_cast<float>(canvas.tick & 7) / 8);
    draw_bitmap(canvas, static_cast<Bitmap>(anim.frames[frame_at(n)]), look);
}

void draw_banner_text(Canvas& canvas, std::string_view text, float x, float y, float scale_x,
                      float scale_y, Colour colour) {
    draw_text(canvas, Font::asc_72x64, text,
              {.x = x, .y = y, .scale_x = scale_x, .scale_y = scale_y, .colour = colour});
}

// a word in the banner letters centred on x
static void banner_centred(Canvas& canvas, std::string_view text, float x, float y, float scale,
                           Colour colour) {
    const float width = text_width(Font::asc_72x64, text) * scale;
    draw_banner_text(canvas, text, x - width / 2, y, scale, scale, colour);
}

// shot and par, top left. decomp: golf_draw_stroke_number
static void draw_stroke_panel(Canvas& canvas, int stroke, int hole_par_now) {
    draw_bitmap(canvas, bmp_glf_score_waku, {.x = 24, .y = 12, .colour = white});
    draw_bitmap(canvas, bmp_glf_score_shot, {.x = 27, .y = 70, .colour = shot_yellow});
    draw_bitmap(canvas, bmp_glf_score_par, {.x = 83, .y = 70, .colour = par_orange});
    const int shown = std::clamp(stroke, 1, most_strokes);
    draw_cell(canvas, bmp_glf_score_num, 5, 2, shown, {.x = 36, .y = 17, .colour = black});
    draw_cell(canvas, bmp_glf_score_num, 5, 2, shown, {.x = 34, .y = 15, .colour = stroke_colour(shown)});
    const Look par = {.x = 93, .y = 27, .scale_x = 0.75f, .scale_y = 0.75f, .colour = par_orange};
    Look shadow = par;
    shadow.x += 2;
    shadow.y += 2;
    shadow.colour = black;
    draw_cell(canvas, bmp_glf_score_num, 5, 2, hole_par_now, shadow);
    draw_cell(canvas, bmp_glf_score_num, 5, 2, hole_par_now, par);
}

// one line of the cup panel: digits ending in a fixed place, then yd(S)
static void draw_cup_line(Canvas& canvas, float value, char sign, float y, Colour colour) {
    const float z = canvas.zoom; // grown about the top left as one

    const auto glyph = [&](int index, float x) {
        draw_cell(canvas, bmp_glf_icon_num, 5, 3, index, {.x = (x + 2) * z, .y = (y + 2) * z, .colour = black});
        draw_cell(canvas, bmp_glf_icon_num, 5, 3, index, {.x = x * z, .y = y * z, .colour = colour});
    };
    const int hundredths = static_cast<int>(value * 100);
    const int whole = std::min(hundredths / 100, 999);
    const std::string digits = std::to_string(whole);
    const int slots = static_cast<int>(digits.size()) + (sign != 0 ? 1 : 0);
    float x = 52 + (slots >= 3 ? -44.0f : slots == 2 ? -25.0f : -6.0f);
    if (sign != 0) {
        glyph(sign == '+' ? 10 : 11, x);
        x += 19;
    }
    for (const char c : digits) {
        glyph(c - '0', x);
        x += 19;
    }
    glyph(13, x); // the point
    x += 8;
    glyph(hundredths / 10 % 10, x);
    glyph(hundredths % 10, x + 19);
    x += 40;
    draw_bitmap(canvas, bmp_glf_icon_yd, {.x = x * z, .y = y * z, .colour = colour});
    // "(S)" from the letters of SHOT
    x += 19;
    const float letters_y = y + 4;
    draw_bitmap_part(canvas, bmp_glf_score_shot, {24, 0, 5.28f, 16},
                     {.x = (x + 4) * z, .y = letters_y * z, .scale_x = 1, .scale_y = 1.1f, .colour = colour});
    draw_bitmap_part(canvas, bmp_glf_score_shot, {0, 0, 12, 16},
                     {.x = (x + 10) * z, .y = letters_y * z, .scale_x = 0.8f, .scale_y = 1.1f, .colour = colour});
    draw_bitmap_part(canvas, bmp_glf_score_shot, {30, 0, 5.28f, 16},
                     {.x = (x + 21) * z, .y = letters_y * z, .scale_x = 1, .scale_y = 1.1f, .colour = colour});
}

// how far to the cup and how much higher. decomp: golf_draw_cup_info
static void draw_cup_info(Canvas& canvas, const World& world, int player) {
    const float z = canvas.zoom;
    canvas.zoom_about = Zoom::own;
    draw_bitmap(canvas, bmp_glf_icon_kyori, {.x = 24 * z, .y = 100 * z, .colour = white});
    draw_bitmap(canvas, bmp_glf_icon_updown, {.x = 24 * z, .y = 152 * z, .colour = white});
    draw_cup_line(canvas, cup_distance(world, player), 0, 122, cup_yellow);
    float height = std::floor(cup_height(world, player) * 100) / 100;
    if (std::fabs(height) < 0.01f) {
        draw_cup_line(canvas, 0, 0, 176, white);
        canvas.zoom_about = Zoom::corners;
        return;
    }
    const bool above = height > 0;
    height = std::fabs(height);
    draw_cup_line(canvas, height, height >= 100 ? 0 : above ? '+' : '-', 176,
                  above ? above_blue : below_red);
    canvas.zoom_about = Zoom::corners;
}

// where a point of the hole is on the map, top right
static void map_point(const World& world, Vec3 at, float& x, float& y) {
    Vec3 middle;
    float half = 0;
    golf_map_area(world, middle, half);
    const float scale = golf_map_half_height / half;
    x = (640 + golf_map_left) / 2 + (at.x - middle.x) * scale;
    y = golf_map_half_height + (at.z - middle.z) * scale;
}

// the map's frame and plate with the hole's number, and everyone on it.
// decomp: golf_draw_hole_number, golf_draw_map_marker, golf_draw_map_cup
static void draw_map(Canvas& canvas, const World& world, int player) {
    const Golf& golf = world.golf;
    canvas.anchor = 1;
    draw_bitmap(canvas, bmp_glf_radar_waku_a, {.x = 496, .y = 0, .colour = white});
    draw_bitmap(canvas, bmp_glf_radar_waku_a,
                {.x = 572, .y = 142, .align = Align::centre, .turn = -90, .colour = white});
    draw_bitmap(canvas, bmp_glf_radar_waku_b, {.x = 504, .y = 138, .colour = white});
    const int hole = golf.hole + 1;
    if (golf.game == Game::two) { // the number, then HOLE. decomp2: golf_draw_hole_number
        draw_digits(canvas, bmp_glf_radar_num, 2, hole, hole < 10 ? 512 : 509, 142, 9, plate_blue, false);
        draw_bitmap(canvas, bmp_glf_radar_hole, {.x = hole < 10 ? 530.0f : 533.0f, .y = 142, .colour = plate_blue});
    } else {
        draw_bitmap(canvas, bmp_glf_radar_hole, {.x = hole < 10 ? 512.0f : 510.0f, .y = 142, .colour = plate_blue});
        draw_digits(canvas, bmp_glf_radar_num, 2, hole, hole < 10 ? 564 : 558, 142, 9, plate_blue, false);
    }
    // the cup, then everyone still playing, this player's on top
    float x = 0, y = 0;
    map_point(world, golf.cup, x, y);
    draw_bitmap(canvas, bmp_glf_miniflag,
                {.x = std::clamp(x, 508.0f, 624.0f), .y = std::clamp(y, 16.0f, 136.0f), .align = Align::centre_bottom,
                 .colour = white});
    std::array<std::array<float, 4>, max_players> rects{};
    int placed = 0;
    for (int n = -1; n < max_players; ++n) {
        const int i = n < 0 ? player : n;
        const Golfer& golfer = golf.golfers[i];
        if ((n >= 0 && i == player) || !world.players[i].here || !golfer.in ||
            golfer.state == GolferState::done || golfer.state == GolferState::out) {
            continue;
        }
        map_point(world, world.balls[i].pos, x, y);
        const float scale = i == player ? 1.0f : 0.8f;
        x = std::clamp(x - 14 * scale, 502.0f, 640 - 28 * scale);
        y = std::clamp(y - 16 * scale, 0.0f, 120.0f);
        // never over another: the next free place below, or to the side
        for (int tries = 0; tries < max_players * 2; ++tries) {
            bool clear = true;
            for (int k = 0; k < placed; ++k) {
                const float* r = rects[static_cast<std::size_t>(k)].data();
                clear = clear && (x + 28 * scale <= r[0] || x >= r[2] || y + 16 * scale <= r[1] || y >= r[3]);
            }
            if (clear) {
                break;
            }
            y += 16 * scale;
            if (y > 122) {
                y = std::clamp(y - 16 * scale * 5, 0.0f, 120.0f);
                x = x + 28 * scale > 610 ? x - 30 : x + 30;
            }
        }
        rects[static_cast<std::size_t>(placed++)] = {x, y, x + 28 * scale, y + 16 * scale};
        draw_golf_tag(canvas, world, i, x, y, scale);
    }
    canvas.anchor = 0;
}

// decomp: golf_draw_start_banner
static void draw_start(Canvas& canvas, const World& world, int watched, float t) {
    float sx = 1, sy = 1;
    if (t < 150) {
        const float n = t;
        sy = 1 + std::sin(6.2831853f * (n / 36) - 3.14159265f) / (1 + n * n / 25);
        sx = sy;
    } else {
        const float n = static_cast<float>(golf_ready_steps) - t;
        sy = 1 / (1 + (30 - n) * (30 - n) / 30);
    }
    const float scale = 0.9f;
    const float h = 64 * scale;
    draw_banner_text(canvas, "START", 320 - text_width(Font::asc_72x64, "START") * scale * sx / 2,
                     240 - h * sy / 2, scale * sx, scale * sy, white);
    int players = 0;
    for (const Player& p : world.players) {
        players += p.here;
    }
    if (players > 1) {
        // the badge as tall as the letters' 0.7
        const float badge = 0.7f * h / badge_height(BadgeFamily::big);
        draw_player_badge(canvas, BadgeFamily::big, watched, world.players[watched].ball_colour,
                          {.x = 320, .y = 240 - h * sy / 2 - h * 0.8f + 0.35f * h * sy, .align = Align::centre,
                           .scale_x = badge * sx, .scale_y = badge * sy});
    }
}

// decomp: golf_draw_result_banner
// game 1's holed words: font 9 at its own size, top left where the decomp puts them; BIRDIE and HOLE IN
// ONE stand still, PAR comes in from the left, BOGEY and CUP IN n bounce down. decomp: golf_draw_result_banner
static void draw_result1(Canvas& canvas, int took, float bounce, float drop) {
    switch (took) {
    case 1:
        draw_banner_text(canvas, "HOLE", 104, 48, 1, 1, white);
        draw_banner_text(canvas, "IN", 428, 48, 1, 1, white);
        draw_banner_text(canvas, "ONE", 212, 112, 1, 1, white);
        break;
    case 2:
        draw_banner_text(canvas, "BIRDIE", 155, 80, 1, 1, white);
        break;
    case 3: {
        const float slide = 212 + 320 * bounce;
        draw_banner_text(canvas, "PAR", std::min(slide, 424 - slide), 80, 1, 1, white);
        break;
    }
    case 4:
        draw_banner_text(canvas, "BOGEY", 140, drop, 1, 1, white);
        break;
    default:
        draw_banner_text(canvas, "CUP IN ", 104, drop, 1, 1, white);
        draw_banner_text(canvas, std::to_string(took), 464, drop, 1, 1, white);
        break;
    }
}

static void draw_result(Canvas& canvas, const World& world, const Golfer& golfer, float t) {
    const int took = golfer.strokes[world.golf.hole];
    // it drops in and bounces to rest
    const float n = std::min(t, 120.0f);
    const float bounce = std::sin(6.2831853f * (n / 36) - 3.14159265f) / (1 + n * n / 10);
    const float drop = std::min(80 - 200 * bounce, 160 + 200 * bounce);
    const float scale = 0.9f;
    if (golfer.state == GolferState::out) {
        banner_centred(canvas, "OB", 320, 180 + drop - 80, scale, white);
        return;
    }
    if (golfer.state == GolferState::gave_up) {
        banner_centred(canvas, "GIVE UP", 320, drop, scale, white);
        return;
    }
    if (world.golf.game == Game::two && took != 1) {
        const std::string call = golf_call2(world, golfer);
        const float fit = std::min(scale, 600 / std::max(1.0f, text_width(Font::asc_72x64, call)));
        banner_centred(canvas, call, 320, drop, fit, white);
        return;
    }
    if (world.golf.game != Game::two) {
        draw_result1(canvas, took, bounce, drop);
        return;
    }
    switch (took) {
    case 1:
        banner_centred(canvas, "HOLE IN", 320, drop - 32, scale, white);
        banner_centred(canvas, "ONE", 320, drop + 32, scale, white);
        break;
    case 2:
        banner_centred(canvas, "BIRDIE", 320, drop, scale, white);
        break;
    case 3: {
        const float slide = 320 * bounce;
        banner_centred(canvas, "PAR", 320 - std::fabs(slide), 80, scale, white);
        break;
    }
    case 4:
        banner_centred(canvas, "BOGEY", 320, drop, scale, white);
        break;
    default:
        banner_centred(canvas, "CUP IN " + std::to_string(took), 320, drop, scale, white);
        break;
    }
}

// HOLE 1 PAR3 springs up, then shrinks to the top left. decomp: golf_draw (fly-over)
static void draw_fly_over(Canvas& canvas, const World& world, float alpha) {
    const float t = static_cast<float>(world.golf.steps) + alpha;
    const std::string hole = std::to_string(world.golf.hole + 1);
    const Colour yellow = {1, 1, 0, 1};
    float scale = 0.5f;
    canvas.zoom_about = Zoom::centre;
    if (t < 180) {
        const float n = t;
        scale = 1 + std::sin(6.2831853f * (n / 36) - 3.14159265f) / (1 + n * n / 25);
        draw_banner_text(canvas, "HOLE", 320 - 3 * 72 * scale, 240 - 96 * scale, scale, scale, white);
        draw_banner_text(canvas, hole, 320 + (hole.size() > 1 ? 1 : 2) * 72 * scale, 240 - 96 * scale, scale,
                         scale, yellow);
        draw_banner_text(canvas, "PAR" + std::to_string(hole_par(world.golf, world.golf.hole)), 320 - 2 * 72 * scale, 240 + 32 * scale, scale, scale, white);
        canvas.zoom_about = Zoom::corners;
        return;
    }
    if (t < 300) {
        scale = 1 / (1 + (t - 180) / 120);
    }
    // grown about the top left as one
    const float z = canvas.zoom;
    const float scale2 = scale * scale;
    canvas.anchor = -1;
    canvas.zoom_about = Zoom::own;
    draw_banner_text(canvas, "HOLE", 104 * scale * z, 144 * scale2 * z, scale, scale, white);
    draw_banner_text(canvas, hole, (hole.size() > 1 ? 392 : 464) * scale * z, 144 * scale2 * z, scale, scale, yellow);
    draw_banner_text(canvas, "PAR" + std::to_string(hole_par(world.golf, world.golf.hole)), 176 * scale * z, 272 * scale2 * z, scale, scale, white);
    canvas.anchor = 0;
    canvas.zoom_about = Zoom::corners;
}

static void draw_hud(Canvas& canvas, const World& world, int player, float alpha);

void draw_golf_hud(Canvas& canvas, const World& world, int player, float alpha) {
    canvas.golf2 = world.golf.game == Game::two;
    draw_hud(canvas, world, player, alpha);
    canvas.golf2 = false;
}

static void draw_hud(Canvas& canvas, const World& world, int player, float alpha) {
    const Golf& golf = world.golf;
    switch (golf.phase) {
    case GolfPhase::fly_over:
        draw_fly_over(canvas, world, alpha);
        return;
    case GolfPhase::card:
        draw_golf_card(canvas, world, false);
        return;
    case GolfPhase::results:
        draw_golf_card(canvas, world, true);
        return;
    case GolfPhase::under_par:
    case GolfPhase::leaving:
        if (golf.scene) {
            draw_golf_round_end(canvas, world, player);
        } else if (golf.game != Game::two) {
            draw_golf_card(canvas, world, true);
        }
        // game 2 alone over par goes white with the card gone: golf state 0x2000 frees its sprites
        // (golf_load_results_stage) and draws no HUD
        return;
    case GolfPhase::play:
        break;
    }
    const int watched = watched_golfer(world, player);
    // the hole-in-one replay: only REPLAY, blinking, and not over the second pass's holed pose.
    // decomp: golf_draw's replay branch (font 9 at 0.4, mul colour 0xFFFF, globalAnimTimer % 60 > 30)
    if (golf.replay != 0 && watched == golf.replayer) {
        const bool holed = golf.replay == 2 && golf.golfers[watched].state == GolferState::holed;
        if (!holed && world.tick % 60 > 30) {
            draw_text(canvas, Font::asc_72x64, "REPLAY",
                      {.x = 440, .y = 430, .scale_x = 0.4f, .scale_y = 0.4f, .colour = rgb(0x00, 0xFF, 0xFF)});
        }
        return;
    }
    const Golfer& golfer = golf.golfers[watched];
    // game 1 holed or given up: the result banner over the cup and nothing else. decomp: golf_draw_hud
    // (golf_draw_hole_number and golf_draw_stroke_number not while GOLF_STATE_HOLED or _GIVE_UP)
    const bool result_only = golf.game != Game::two &&
                             (golfer.state == GolferState::holed || golfer.state == GolferState::gave_up);
    const bool playing = golfer.in && golfer.state != GolferState::done && !result_only;
    // the corners; game 2 sets no pivots for its golf HUD, so its wide screen stretches it and the
    // left column goes where its own x does
    canvas.anchor = golf.game == Game::two ? pivot_anchor(24) : -1;
    if (!result_only) {
        draw_stroke_panel(canvas, golfer.strokes[golf.hole] + (golfer.state <= GolferState::swing ? 1 : 0),
                          hole_par(golf, golf.hole));
    }
    if (playing && golfer.state < GolferState::out) {
        if (golf.game == Game::two) {
            draw_cup_info2(canvas, world, watched);
            draw_wind2(canvas, world, watched);
        } else {
            draw_cup_info(canvas, world, watched);
        }
    }
    canvas.anchor = 0;
    if (playing) {
        draw_map(canvas, world, watched);
    }
    // whose view it is
    if (watched != player) {
        draw_golf_tag(canvas, world, watched, 278, 14);
        draw_target_text(canvas, 312, 12, "WATCHING", white, Align::left_top);
    } else if (golf.golfers[player].state == GolferState::done) {
        draw_target_text(canvas, 320, 12, "IN THE CUP", shot_yellow, Align::centre_top);
    }
    draw_shot_panel(canvas, world, watched);
    draw_turn_countdown(canvas, world, watched, 61);
    if (golfer.state == GolferState::look) {
        draw_prompt_words(canvas, canvas.seat, "{accept} or {back} back", 320, 440, Align::centre, white, 1);
    }
    // the banners, grown about the middle
    canvas.zoom_about = Zoom::centre;
    const float t = static_cast<float>(golfer.state_steps) + alpha;
    switch (golfer.state) {
    case GolferState::ready:
        if (t < golf_ready_steps) {
            draw_start(canvas, world, watched, t);
        }
        break;
    case GolferState::out:
    case GolferState::holed:
    case GolferState::gave_up:
        if (t > 10 && t < 240) {
            draw_result(canvas, world, golfer, t - 10);
        }
        break;
    case GolferState::roll:
        // decomp2: golf_camera_func 4, the nice-shot banner at 0.7 s
        if (golfer.nice && t > 42 && t < 162) {
            const float grow = std::min(1.0f, (t - 42) / 10);
            banner_centred(canvas, "NICE SHOT", 320, 120, 0.8f * grow, rgb(0xFF, 0xE3, 0x00));
        }
        break;
    default:
        break;
    }
    canvas.zoom_about = Zoom::corners;
}
