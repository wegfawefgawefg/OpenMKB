// Monkey Baseball's HUD: the line score, the count, whose turn, the field map with this half's
// pockets, the wheel, the calls and the results. decomp2: bb_hud.c, bb_sprite.c (bmp_bbl)
#include "screens/baseball_hud.hpp"

#include "render/sprite_frame.hpp"
#include "screens/player_badge.hpp"
#include "screens/prompts.hpp"
#include "screens/text.hpp"
#include "screens/turn_countdown.hpp"
#include "screens/ui.hpp"

#include <algorithm>
#include <string>

// bmp_bbl.tpl's pictures, by the names' order (decomp2: sun_flare.c baseballTextureNames)
static Bitmap bbl(int index) {
    return static_cast<Bitmap>((bank_bbl << 8) + index);
}
enum : int {
    bbl_single = 0x1, bbl_double = 0x2, bbl_triple = 0x3, bbl_called_game = 0x6, bbl_draw = 0x8, bbl_game_set = 0x9,
    bbl_light_green = 0x37, bbl_light_red = 0x38, bbl_light_yellow = 0x39, bbl_play_ball = 0x4f, bbl_ball = 0x76,
    bbl_change = 0x79, bbl_foul = 0x7a, bbl_four_ball = 0x7b, bbl_home_run = 0x7c, bbl_out = 0x7e,
    bbl_wheel_blank = 0x7f, bbl_wheel_1 = 0x80, bbl_wheel_7, bbl_wheel_c, bbl_wheel_h, bbl_wheel_l, bbl_wheel_out,
    bbl_wheel_r, bbl_strike = 0x88,
};

static const Colour white = rgb(255, 255, 255);
static const Colour gold = rgb(255, 220, 90);
static const Colour dim = rgb(255, 255, 255, 0.45f);

static const char* const draw_names[baseball_draws] = {"Normal",      "Left Shift",    "Right Shift",
                                                        "Half Out",    "Hit Shift",     "Center Shift",
                                                        "Homerun Shift", "Lucky Seven"};
// the wheel's fields and their icons (baseball.cpp's wheel_draws)
static constexpr int field_icons[10] = {bbl_wheel_1, bbl_wheel_c, bbl_wheel_h, bbl_wheel_out, bbl_wheel_l,
                                        bbl_wheel_r, bbl_wheel_blank, bbl_wheel_blank, bbl_wheel_blank, bbl_wheel_blank};

// a picture drawn `width` wide, whatever its size
static void draw_sized(Canvas& canvas, Bitmap bitmap, float x, float y, float width, Align align, float alpha = 1) {
    const Picture picture = find_picture(canvas, bitmap);
    if (picture.width == 0) {
        return;
    }
    const float k = width / static_cast<float>(picture.width);
    draw_bitmap(canvas, bitmap, {.x = x, .y = y, .align = align, .scale_x = k, .scale_y = k, .colour = {1, 1, 1, alpha}});
}

static std::string who(int player) {
    return player < max_players ? std::to_string(player + 1) + "P" : "COM";
}

static std::string side_words(const BaseballSide& side) {
    if (side.count == 0) {
        return "COM";
    }
    std::string words;
    for (int i = 0; i < side.count; ++i) {
        words += (i ? " " : "") + who(side.members[static_cast<std::size_t>(i)]);
    }
    return words;
}

// the line score: each side's runs by inning and in all. decomp2: bb_hud call 0x1D
static void draw_line_score(Canvas& canvas, const World& world, float x, float y, float cell) {
    const Baseball& b = world.baseball;
    const int innings = std::max<int>(baseball_innings(world), b.inning + 1);
    const float name_w = 4 * cell, total_x = x + name_w + static_cast<float>(innings) * cell;
    canvas.group_x = x; // the board grows about its corner as one
    canvas.group_y = y;
    draw_wood(canvas, x - 8, y - 6, name_w + static_cast<float>(innings + 1) * cell + 18, cell * 3 + 10, 0.9f);
    const float k = cell / 26;
    for (int i = 0; i < innings; ++i) {
        draw_words(canvas, std::to_string(i + 1), x + name_w + (static_cast<float>(i) + 0.5f) * cell, y + cell * 0.5f,
                   Align::centre, gold, 0.5f * k);
    }
    draw_words(canvas, "R", total_x + cell * 0.5f, y + cell * 0.5f, Align::centre, gold, 0.5f * k);
    for (int row = 0; row < 2; ++row) {
        const int s = row == 0 ? b.first : b.first ^ 1; // the top half's side first
        const BaseballSide& side = b.sides[static_cast<std::size_t>(s)];
        const float ry = y + cell * (static_cast<float>(row) + 1.5f);
        const bool batting = baseball_batting(b) == s && b.phase <= BaseballPhase::call;
        draw_words_fit(canvas, side_words(side), x, ry, Align::left_centre, batting ? gold : white, 0.5f * k, name_w - 6);
        for (int i = 0; i < innings && i < baseball_most_innings; ++i) {
            const int runs = side.inning_runs[static_cast<std::size_t>(i)];
            draw_words(canvas, runs < 0 ? "-" : std::to_string(runs), x + name_w + (static_cast<float>(i) + 0.5f) * cell,
                       ry, Align::centre, runs < 0 ? dim : white, 0.55f * k);
        }
        draw_words(canvas, std::to_string(side.runs), total_x + cell * 0.5f, ry, Align::centre, gold, 0.6f * k);
    }
    canvas.group_x = canvas.group_y = -1;
}

// balls, strikes, outs as the original's lights. decomp2: bb_hud call 0x1F
static void draw_count(Canvas& canvas, const Baseball& b) {
    const float x = 520, y = 16;
    draw_wood(canvas, x - 8, y - 6, 116, 96, 0.9f);
    const struct { const char* label; int on, most, light; } rows[3] = {
        {"B", b.balls, 3, bbl_light_green}, {"S", b.strikes, 2, bbl_light_yellow}, {"O", b.outs, 2, bbl_light_red}};
    for (int r = 0; r < 3; ++r) {
        const float ry = y + 10 + 22 * static_cast<float>(r);
        draw_words(canvas, rows[r].label, x + 6, ry, Align::centre, gold, 0.55f);
        for (int i = 0; i < rows[r].most; ++i) {
            draw_sized(canvas, bbl(rows[r].light), x + 30 + 24 * static_cast<float>(i), ry, 18, Align::centre,
                       i < rows[r].on ? 1.0f : 0.2f);
        }
    }
    const std::string half = std::string(b.half == 0 ? "Top " : "Bot ") + std::to_string(b.inning + 1);
    draw_words(canvas, half, x + 50, y + 76, Align::centre, white, 0.5f);
}

// the field from above: the bases, the runners, the fielders, the ball and this half's pockets. decomp2: the map, call 0x33
// a ball's place between steps
static Vec3 drawn_pos(const Canvas& canvas, const World& last, const World& world, int ball) {
    const Vec3 to = world.balls[static_cast<std::size_t>(ball)].pos;
    if (last.starts != world.starts || last.screen != world.screen) {
        return to;
    }
    const Vec3 from = last.balls[static_cast<std::size_t>(ball)].pos;
    return from + (to - from) * canvas.part;
}

static void draw_map(Canvas& canvas, const World& last, const World& world) {
    const Baseball& b = world.baseball;
    const float cx = 560, cy = 458, k = 1.9f; // home, and screen units a world unit
    draw_wood(canvas, cx - 66, cy - 104, 132, 116, 0.85f);
    const auto at = [&](Vec3 p) { return std::pair<float, float>{cx + p.x * k, cy + p.z * k * 0.98f * 1.0f + 0}; };
    static constexpr Vec3 bases[3] = {{9.6f, 0, -10}, {0, 0, -20}, {-9.6f, 0, -10}};
    for (int i = 0; i < 3; ++i) {
        const auto [x, y] = at(bases[i]);
        const bool on = b.bases >> i & 1;
        draw_fill(canvas, x - 4, y - 4, 8, 8, on ? gold : rgb(255, 255, 255, 0.5f));
    }
    const auto [hx, hy] = at({0, 0, 0});
    draw_fill(canvas, hx - 3, hy - 3, 6, 6, white);
    static constexpr const char* kinds[4] = {"X", "1", "2", "3"};
    for (int i = 0; i < baseball_pockets; ++i) {
        const auto [x, y] = at(baseball_pocket_place(i));
        const int kind = baseball_pocket_kind(b.draw, i);
        draw_words(canvas, kinds[kind], x, y, Align::centre, kind == 0 ? rgb(255, 110, 110) : gold, 0.42f);
    }
    for (int i = 0; i < baseball_fielders; ++i) {
        const auto [x, y] = at(drawn_pos(canvas, last, world, baseball_first_fielder + i));
        draw_fill(canvas, x - 2.5f, y - 2.5f, 5, 5, rgb(120, 170, 255));
    }
    const auto [bx, by] = at(drawn_pos(canvas, last, world, baseball_ball));
    draw_fill(canvas, bx - 2, by - 2, 4, 4, white);
}

// at bat and on the mound, with their badges and what to press
static void draw_turns(Canvas& canvas, const World& world, int player) {
    const Baseball& b = world.baseball;
    float y = 400;
    const struct { const char* words; int who; } rows[2] = {{"At bat", b.batter}, {"Pitching", b.pitcher}};
    for (const auto& row : rows) {
        const int seat = baseball_seat(world, row.who);
        draw_player_badge(canvas, BadgeFamily::big, row.who < max_players ? row.who : badge_computer,
                          world.players[seat].ball_colour, {.x = 16, .y = y});
        draw_words(canvas, row.words, 52, y + 8, Align::left_centre, white, 0.5f);
        y += 22;
    }
    std::string help;
    if (player == b.pitcher && b.phase == BaseballPhase::ready) {
        help = "{move} Aim  {accept} Throw  {spin_left}{spin_right} Fielders";
    } else if (player == b.pitcher && (b.phase == BaseballPhase::wind_up || b.phase == BaseballPhase::pitch)) {
        help = "{move} Speed and curve";
    } else if (player == b.batter && b.phase <= BaseballPhase::pitch && b.phase >= BaseballPhase::ready) {
        help = "{move} Step  {accept} Swing";
    } else if (b.phase == BaseballPhase::hit && std::find(b.fielder_by.begin(), b.fielder_by.end(), player) != b.fielder_by.end()) {
        help = "{move} Fielders";
    } else if (b.phase == BaseballPhase::wheel && player == b.batter && !b.swung) {
        help = "{accept} Stop";
    }
    if (!help.empty()) {
        draw_words(canvas, help, 16, 380, Align::left_centre, white, 0.5f);
    }
    if (player < max_players) {
        draw_turn_countdown(canvas, world, player, 300);
    }
}

// the wheel: ten fields round, the arrow at the top. decomp2: bb_lot_*, call 0x38
static void draw_wheel(Canvas& canvas, const Baseball& b) {
    const float cx = 320, cy = 210, r = 92;
    // it turns between steps until it's stopped
    const float spun = static_cast<float>(b.wheel_angle) + (b.swung ? 0 : baseball_wheel_turn * canvas.part);
    canvas.group_x = cx; // the wheel grows about its middle as one
    canvas.group_y = cy;
    for (int f = 0; f < 10; ++f) {
        const float turn = (static_cast<float>(f) * 36 - spun * 360 / 65536 - 90) * 0.0174533f;
        const float x = cx + r * std::cos(turn), y = cy + r * std::sin(turn);
        if (field_icons[f] == bbl_wheel_blank) {
            draw_words(canvas, "Normal", x, y, Align::centre, gold, 0.4f);
        } else {
            draw_sized(canvas, bbl(field_icons[f]), x, y, 46, Align::centre);
        }
    }
    draw_words(canvas, "V", cx, cy - r - 36, Align::centre, gold, 0.9f);
    if (b.swung) {
        draw_words(canvas, draw_names[b.draw], cx, cy + r + 44, Align::centre, gold, 0.9f);
    }
    canvas.group_x = canvas.group_y = -1;
}

static int call_picture(BaseballCall call) {
    switch (call) {
    case BaseballCall::strike:
    case BaseballCall::strikeout:
        return bbl_strike;
    case BaseballCall::ball:
        return bbl_ball;
    case BaseballCall::foul:
        return bbl_foul;
    case BaseballCall::out:
    case BaseballCall::caught:
        return bbl_out;
    case BaseballCall::single:
        return bbl_single;
    case BaseballCall::double_:
        return bbl_double;
    case BaseballCall::triple:
        return bbl_triple;
    case BaseballCall::home_run:
        return bbl_home_run;
    case BaseballCall::walk:
        return bbl_four_ball;
    case BaseballCall::play_ball:
        return bbl_play_ball;
    case BaseballCall::none:
        break;
    }
    return -1;
}

static void draw_results(Canvas& canvas, const World& world, const Baseball& b) {
    draw_line_score(canvas, world, 150, 190, 30);
    const int picture = b.phase == BaseballPhase::change ? bbl_change
                        : b.winner == 2                    ? bbl_draw
                        : b.mercy                          ? bbl_called_game
                                                           : bbl_game_set;
    draw_sized(canvas, bbl(picture), 320, 120, 300, Align::centre);
    if (b.phase == BaseballPhase::results && b.winner < 2) {
        draw_words_fit(canvas, side_words(b.sides[b.winner]) + " win", 320, 330, Align::centre, gold, 1.0f, 560);
    }
    if (b.phase == BaseballPhase::results && b.steps > 90) {
        draw_words(canvas, "{accept} Menu", 320, 390, Align::centre, white, 0.6f);
    }
}

// the title: the stadium's name drops in, VS grows, each side's board slides in from its edge; out the same way.
// decomp2: bb_sprite.c title_show, title_move, title_draw, title_hide_draw
static void draw_title(Canvas& canvas, const World& world, const Baseball& b) {
    enum : int { title_1p = 0x45, title_2p, title_aiai, title_baby, title_com, title_gongon, title_meemee = 0x4d,
                 name_board, title_vs = 0x50, banana_stadium = 0x77 };
    static constexpr int teams[4] = {title_aiai, title_meemee, title_baby, title_gongon};
    const float in = static_cast<float>(baseball_title_in);
    const float step = std::min(static_cast<float>(b.steps) + canvas.part, in);
    const float t = b.title_out ? step * step / (in * in) : (in - step) * (in - step) / (in * in);
    const auto at = [&](int picture, float x, float y, float k = 1) {
        draw_bitmap(canvas, bbl(picture), {.x = x, .y = y, .align = Align::centre, .scale_x = k, .scale_y = k});
    };
    at(banana_stadium, 320, 96 - 224 * t);
    if (t < 1) {
        at(title_vs, 320, 284, 1 - t);
    }
    for (int i = 0; i < 2; ++i) {
        const BaseballSide& side = b.sides[static_cast<std::size_t>(i)];
        const float x = i == 0 ? 144 - 304 * t : 496 + 304 * t, out = i == 0 ? -1.0f : 1.0f;
        at(name_board, x, 424);
        const int seat = world.balls[static_cast<std::size_t>(i)].player % max_players;
        at(teams[world.players[static_cast<std::size_t>(seat)].monkey & 3], x - 28 * out, 424);
        const int first = side.count > 0 ? side.members[0] : max_players;
        if (first >= 2 && first < max_players) { // the discs have 1P and 2P only
            draw_words(canvas, who(first), x + 80 * out, 424, Align::centre, white, 0.7f);
        } else {
            at(first == 0 ? title_1p : first == 1 ? title_2p : title_com, x + 80 * out, 424);
        }
    }
}

void draw_baseball_hud(Canvas& canvas, const World& last, const World& world, int player) {
    const Baseball& b = world.baseball;
    if (b.phase == BaseballPhase::title) {
        draw_title(canvas, world, b);
        return;
    }
    if (b.phase >= BaseballPhase::change) {
        draw_results(canvas, world, b);
        return;
    }
    // on a wide window the left groups pivot at 96 and the right at 544, as the original's 16:9 mode
    // has its scoreboard and count (decomp2: bb_sprite.c)
    canvas.anchor = pivot_anchor(96);
    draw_line_score(canvas, world, 20, 16, 20);
    draw_turns(canvas, world, player);
    canvas.anchor = pivot_anchor(544);
    draw_count(canvas, b);
    draw_map(canvas, last, world);
    canvas.anchor = 0;
    if (b.phase == BaseballPhase::wheel) {
        draw_wheel(canvas, b);
    }
    const bool first_pitch = b.call == BaseballCall::play_ball && b.phase == BaseballPhase::wheel && b.halves == 0;
    if ((b.phase == BaseballPhase::call && b.steps < 110) || (first_pitch && b.steps < 60)) {
        const int picture = call_picture(b.call);
        if (picture >= 0) {
            const float grow = std::min(1.0f, (static_cast<float>(b.steps) + canvas.part) / 8);
            draw_sized(canvas, bbl(picture), 320, first_pitch ? 120 : 200, 320 * grow, Align::centre);
        }
        if (b.runs_in > 0 && b.phase == BaseballPhase::call) {
            draw_words(canvas, "+" + std::to_string(b.runs_in) + (b.runs_in == 1 ? " run" : " runs"), 320, 270,
                       Align::centre, gold, 0.9f);
        }
    }
}
