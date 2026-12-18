// Monkey Golf 2's own pieces of the HUD, from its bmp_glf2.tpl: the shot panel with the lie, the club,
// its carry, the accuracy window and the two gauge marks; the cup's distance in yards (feet on the
// green), the wind, the calls by the score against par, and a short round's end at or under par.
// decomp2: mini_golf_5.c
#include "screens/golf_hud.hpp"

#include "screens/target_hud.hpp"
#include "screens/text.hpp"
#include "world/world.hpp"

#include <algorithm>
#include <cmath>
#include <string>

static Bitmap glf2(int index) {
    return static_cast<Bitmap>((bank_glf2 << 8) + index);
}

static const Colour blue = rgb(0x22, 0x38, 0xA7);
static const Colour wind_brown = rgb(0x5A, 0x40, 0x1B);

// decomp2: golf_draw_club_distance: 250 yards down to 70, the putters in feet
static int carry(int club) {
    static constexpr int yards[golf_clubs2] = {250, 225, 210, 195, 180, 165, 155, 145, 135, 120, 105, 70, 150, 90, 30};
    return yards[std::clamp(club, 0, golf_clubs2 - 1)];
}

// decomp2: golf_draw_shot_panel
void draw_shot_panel2(Canvas& canvas, const World& world, int player, float dy, float alpha) {
    const Golfer& golfer = world.golf.golfers[player];
    const int club = std::clamp<int>(golfer.club, 0, golf_clubs2 - 1);
    const Colour white = {1, 1, 1, alpha};
    const float z = canvas.zoom;
    const auto px = [&](float x) { return x * z; };
    const auto py = [&](float y) { return 480 - (480 - y - dy) * z; };
    draw_bitmap(canvas, glf2(0x1C), {.x = px(148), .y = py(427), .colour = white});
    draw_bitmap(canvas, glf2(0x02), {.x = px(82), .y = py(382), .colour = white});
    static constexpr int lies[4] = {0x04, 0x06, 0x03, 0x05}; // fairway, rough, bunker, green
    draw_bitmap(canvas, glf2(lies[golfer.lie & 3]), {.x = px(82), .y = py(382), .colour = white});
    draw_golf_tag(canvas, world, player, px(109), py(388), 1, alpha);
    draw_golf_face(canvas, world.players[player].monkey, golf_grade(world, player), px(122), py(418), 0.421875f,
                   0.28125f, alpha);
    // the club's name: a 2 x 7 sheet
    const int column = club % 2 == 0 || club > 12 ? 0 : 1;
    const int row = std::min(club / 2, 6);
    draw_bitmap_part(canvas, glf2(0x00), {40.0f * column, 20.0f * row, 40, 20},
                     {.x = px(103), .y = py(441), .colour = white});
    // the bar's colours by the club's kind
    const int kind = club < 3 ? 0x16 : club < 6 ? 0x17 : club < 9 ? 0x18 : 0x19;
    draw_bitmap(canvas, glf2(kind), {.x = px(242), .y = py(433), .colour = white});
    // the window a second press goes straight in
    const float window = accuracy2(club, golfer.lie);
    if (window > 0 && golfer.state == GolferState::power) {
        const Picture grey = find_picture(canvas, glf2(0x2A));
        if (grey.width > 0) {
            draw_bitmap(canvas, glf2(0x2A),
                        {.x = px(306 - 252 * window / 2), .y = py(433), .scale_x = 252 * window / 8,
                         .scale_y = 1.75f, .colour = {1, 1, 0, 0.8f * alpha}});
        }
    }
    // the gauge's marks: where it is, and where the first press stopped it
    if (golfer.state == GolferState::power) {
        const float at = 306 + 314 * (golfer.power - 0.2f);
        draw_bitmap(canvas, glf2(0x10), {.x = px(at - 12), .y = py(396), .colour = white});
        if (golfer.set_power != 0) {
            const float first = 306 + 314 * 0.8f * std::fabs(golfer.set_power);
            draw_bitmap(canvas, glf2(0x0F), {.x = px(first - 12), .y = py(396), .colour = white});
        }
    }
    // the carry: blue digits, then yd or ft
    const std::string digits = std::to_string(carry(club));
    float x = 171 + 14 * static_cast<float>(3 - digits.size());
    const Colour carry_colour = {blue.r, blue.g, blue.b, alpha};
    for (const char c : digits) {
        draw_cell(canvas, glf2(0x09), 5, 3, c - '0',
                  {.x = px(x), .y = py(431), .scale_x = 0.7f, .scale_y = 0.8f, .colour = carry_colour});
        x += 14;
    }
    if (putter2(club)) {
        draw_cell(canvas, glf2(0x09), 5, 3, 12,
                  {.x = px(213), .y = py(431), .scale_x = 0.7f, .scale_y = 0.8f, .colour = carry_colour});
    } else {
        draw_bitmap(canvas, glf2(0x0B),
                    {.x = px(213), .y = py(431), .scale_x = 0.7f, .scale_y = 0.8f, .colour = carry_colour});
    }
}

// one line of the cup panel: a decimal ending in a fixed place, then yd or ft. decomp2: golf_draw_cup_info
static void cup_line2(Canvas& canvas, float value, bool sign, bool feet, float y, Colour colour) {
    const float z = canvas.zoom;
    const auto glyph = [&](int index, float x) {
        draw_cell(canvas, glf2(0x09), 5, 3, index, {.x = (x + 2) * z, .y = (y + 2) * z, .colour = {0, 0, 0, 1}});
        draw_cell(canvas, glf2(0x09), 5, 3, index, {.x = x * z, .y = y * z, .colour = colour});
    };
    value = std::clamp(value, -999.9f, 999.9f);
    const bool minus = value < 0;
    const int tenths = static_cast<int>(std::fabs(value) * 10);
    const std::string digits = std::to_string(tenths / 10);
    const int slots = static_cast<int>(digits.size()) + (sign ? 1 : 0);
    float x = 52 + (slots >= 3 ? -44.0f : slots == 2 ? -25.0f : -6.0f);
    if (sign) {
        glyph(minus ? 11 : 10, x);
        x += 19;
    }
    for (const char c : digits) {
        glyph(c - '0', x);
        x += 19;
    }
    glyph(13, x);
    glyph(tenths % 10, x + 8);
    x += 30;
    if (feet) {
        glyph(12, x);
    } else {
        draw_bitmap(canvas, glf2(0x0B), {.x = x * z, .y = y * z, .colour = colour});
    }
}

void draw_cup_info2(Canvas& canvas, const World& world, int player) {
    const float z = canvas.zoom;
    canvas.zoom_about = Zoom::own;
    draw_bitmap(canvas, glf2(0x08), {.x = 24 * z, .y = 100 * z, .colour = {1, 1, 1, 1}});
    draw_bitmap(canvas, glf2(0x0A), {.x = 24 * z, .y = 152 * z, .colour = {1, 1, 1, 1}});
    bool feet = false;
    cup_line2(canvas, hud_distance2(world, player, feet), false, feet, 122, rgb(0xFF, 0xE3, 0x00));
    const float height = std::floor(hud_height2(world, player, feet) * 100) / 100;
    if (std::fabs(height) < 0.01f) {
        cup_line2(canvas, 0, false, feet, 176, {1, 1, 1, 1});
    } else {
        cup_line2(canvas, height, true, feet, 176, height > 0 ? rgb(0x1F, 0x9C, 0xFF) : rgb(0xFF, 0x09, 0x00));
    }
    canvas.zoom_about = Zoom::corners;
}

// decomp2: g_smth_with_golf_wind_velocity, golf_draw_wind: the speed in miles an hour under WIND, an
// arrow turned to where it blows as this view looks
void draw_wind2(Canvas& canvas, const World& world, int) {
    const Golf& golf = world.golf;
    const float z = canvas.zoom;
    canvas.zoom_about = Zoom::own;
    draw_bitmap(canvas, glf2(0x3A), {.x = 25 * z, .y = 210 * z, .colour = {1, 1, 1, 1}});
    float mph = 3600.0f * (golf.wind_speed / 1609.0f);
    const int tens = static_cast<int>(mph / 10);
    mph -= static_cast<float>(tens * 10);
    const int ones = static_cast<int>(mph);
    const int tenth = static_cast<int>((mph - static_cast<float>(ones)) * 10);
    const auto digit = [&](int n, float x) {
        draw_cell(canvas, glf2(0x3B), 5, 2, std::clamp(n, 0, 9), {.x = x * z, .y = 276 * z, .colour = wind_brown});
    };
    if (tens != 0) {
        digit(tens, 36);
    }
    digit(ones, 45);
    digit(tenth, 58);
    // the arrow is 3D: view/golf_view.cpp draw_golf_wind2
    canvas.zoom_about = Zoom::corners;
}

// the result's call by strokes against par. decomp2: golf_draw_result_banner
std::string golf_call2(const World& world, const Golfer& golfer) {
    const int took = golfer.strokes[world.golf.hole];
    if (took == 1) {
        return "HOLE IN ONE";
    }
    switch (took - hole_par(world.golf, world.golf.hole)) {
    case -3:
        return "ALBATROSS";
    case -2:
        return "EAGLE";
    case -1:
        return "BIRDIE";
    case 0:
        return "PAR";
    case 1:
        return "BOGEY";
    case 2:
        return "DOUBLE BOGEY";
    default:
        return "CUP IN " + std::to_string(took);
    }
}

// the score against par over the round's holes
static int round_score(const World& world, int player) {
    const Golf& golf = world.golf;
    int score = 0;
    for (int hole = golf.first_hole; hole <= golf.last_hole; ++hole) {
        score += golf.golfers[static_cast<std::size_t>(player % max_players)].strokes[static_cast<std::size_t>(hole)] -
                 hole_par(golf, hole);
    }
    return score;
}

// decomp: golf_draw_nine_slice; decomp2: the same: common's menu_kiwaku (0x44, game 2's its own), its
// 6-texel corners and edges kept, the middle stretched, w x h centred on x, y
static void draw_box(Canvas& canvas, Bitmap box, float x, float y, float width, float height) {
    static constexpr float edge = 6;
    const Picture picture = find_picture(canvas, box);
    const auto w = static_cast<float>(picture.width), h = static_cast<float>(picture.height);
    if (w <= 2 * edge || h <= 2 * edge) {
        return;
    }
    const float from_x[4] = {0, edge, w - edge, w}, from_y[4] = {0, edge, h - edge, h};
    const float to_x[4] = {0, edge, width - edge, width}, to_y[4] = {0, edge, height - edge, height};
    Look look;
    look.x = x - width / 2;
    look.y = y - height / 2;
    for (int row = 0; row < 3; ++row) {
        for (int column = 0; column < 3; ++column) {
            draw_quad(canvas, box,
                      {from_x[column], from_y[row], from_x[column + 1] - from_x[column], from_y[row + 1] - from_y[row]},
                      to_x[column], to_y[row], to_x[column + 1] - to_x[column], to_y[row + 1] - to_y[row], look);
        }
    }
}

// decomp: golf_draw_name_plate at 120 (still); decomp2: the same: the plate across the bottom (game 1's
// golf bitmap 0xA12, game 2's 0x2D), the character's face, name and score against par in font 0xB1
// (game 2's 3)
static void draw_name_plate(Canvas& canvas, const World& world, int player) {
    static constexpr const char* names[4] = {"AIAI", "MEEMEE", "BABY", "GONGON"};
    const bool two = world.golf.game == Game::two;
    const Font font = two ? Font::text2 : Font::text;
    const int monkey = world.players[static_cast<std::size_t>(player % max_players)].monkey;
    const float spread = screen_spread(canvas);
    canvas.group_x = 320;
    canvas.group_y = 480;
    // out to a wide window's edges whatever the UI scale
    const float across = (640 + 2 * spread) / canvas.zoom;
    draw_bitmap(canvas, two ? glf2(0x2D) : bmp_glf_sheet_line,
                {.x = 320 - across / 2, .y = 400, .scale_x = 80 * across / 640, .scale_y = 6});
    // game 1's face: charaFaces[chara][0], common's smiling icons 72, 49, 65, 93
    static constexpr Bitmap smiles[4] = {bmp_com_icon_smile04, bmp_com_icon_gal_smile04, bmp_com_icon_kid_smile02,
                                         bmp_com_icon_gol_smile04};
    draw_bitmap(canvas, two ? monkey_face(monkey, false) : smiles[monkey & 3],
                {.x = 130, .y = 403, .scale_x = 0.46875f, .scale_y = 0.3125f});
    const Look name = {.x = 200, .y = 413};
    draw_text(canvas, font, names[std::clamp(monkey, 0, 3)], name);
    const int score = round_score(world, player);
    draw_text(canvas, font, (score > 0 ? "Score +" : "Score ") + std::to_string(score), {.x = 400, .y = 413});
}

// decomp: golf_draw_round_end under set_text_font(0xB1) (mini_golf.c resultTimer 61 on): the box, three
// yellow lines from x 83 (90 under par) in font 0xB3 at 0.8 x 1, set out by their leading spaces, then EVEN
// PAR or UNDER PAR in font 9 (asc_72x64); under it the name plate
static void draw_round_end1(Canvas& canvas, const World& world, int player) {
    const int score = round_score(world, player);
    draw_box(canvas, bmp_com_menu_kiwaku, 320, 155, 416 * 1.3f, 128 * 0.9f);
    static constexpr const char* even[3] = {"           You're pretty good.", "   If you play all 18 holes, you can try",
                                            "    to get your name in the Rankings."};
    static constexpr const char* under[3] = {"Congratulations! That's a great score!",
                                             "       Now try playing all 18 holes",
                                             "    to get your name in the Rankings!"};
    for (int i = 0; i < 3; ++i) {
        draw_text(canvas, Font::text, score == 0 ? even[i] : under[i],
                  {.x = score == 0 ? 83.0f : 90.0f, .y = 115 + 29.0f * static_cast<float>(i), .scale_x = 0.8f,
                   .colour = rgb(0xFF, 0xFF, 0x00)});
    }
    draw_text(canvas, Font::asc_72x64, score == 0 ? "EVEN   PAR" : "UNDER  PAR",
              {.x = score == 0 ? 104.0f : 93.2f, .y = 40, .scale_x = 0.75f, .scale_y = 0.75f,
               .colour = score == 0 ? rgb(0xFF, 0xA0, 0x00) : rgb(0xFF, 0x46, 0x00)});
}

// decomp2: golf_draw_round_end (game 1s: draw_round_end1): the box, three yellow lines in font 3 squeezed, then EVEN PAR or
// UNDER PAR; under it the name plate
void draw_golf_round_end(Canvas& canvas, const World& world, int player) {
    const int score = round_score(world, player);
    const Zoom zoom_about = canvas.zoom_about;
    canvas.zoom_about = Zoom::own;
    canvas.group_x = 320;
    canvas.group_y = 0;
    if (world.golf.game != Game::two) {
        draw_round_end1(canvas, world, player);
        draw_name_plate(canvas, world, player);
        canvas.group_x = canvas.group_y = -1;
        canvas.zoom_about = zoom_about;
        return;
    }
    draw_box(canvas, static_cast<Bitmap>((bank_com2 << 8) + 0x44), 320, 155, 416 * 1.3f, 128 * 0.9f);
    static constexpr const char* even[3] = {"You're pretty good.", "If you play all 18 holes, you can try",
                                            "to get your name in the Rankings."};
    static constexpr const char* under[3] = {"Congratulations! That's a great score!", "Now try playing all 18 holes",
                                             "to get your name in the Rankings!"};
    for (int i = 0; i < 3; ++i) {
        draw_text(canvas, Font::text2, score == 0 ? even[i] : under[i],
                  {.x = 320, .y = 115 + 29.0f * static_cast<float>(i), .align = Align::centre_top,
                   .scale_x = score == 0 ? 0.85f : 0.77f, .colour = rgb(0xFF, 0xFF, 0x00)});
    }
    draw_text(canvas, Font::asc2_72x64, score == 0 ? "EVEN   PAR" : "UNDER  PAR",
              {.x = score == 0 ? 104.0f : 93.2f, .y = 40, .scale_x = 0.75f, .scale_y = 0.75f,
               .colour = score == 0 ? rgb(0xFF, 0xA0, 0x00) : rgb(0xFF, 0x46, 0x00)});
    draw_name_plate(canvas, world, player);
    canvas.group_x = canvas.group_y = -1;
    canvas.zoom_about = zoom_about;
}
