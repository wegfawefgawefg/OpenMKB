// Monkey Tennis's HUD: the score board (sets, games, points), the calls, what to press, the results.
// decomp2: tn_sprite.c (bmp_tennis), tn_match.c show_points
#include "screens/tennis_hud.hpp"

#include "render/sprite_frame.hpp"
#include "screens/player_badge.hpp"
#include "screens/text.hpp"
#include "screens/turn_countdown.hpp"
#include "screens/ui.hpp"

#include <algorithm>
#include <string>

// bmp_tennis.tpl's pictures, by the names' order (decomp2: sun_flare.c tennisTextureNames)
static Bitmap tns(int index) {
    return static_cast<Bitmap>((bank_tennis << 8) + index);
}
enum : int {
    tns_end_lose = 0x1a, tns_end_win = 0x1c, tns_change_court = 0x1f, tns_double_fault = 0x20, tns_fault = 0x21,
    tns_game = 0x22, tns_match = 0x34, tns_net = 0x35, tns_out = 0x36, tns_play = 0x37, tns_return_ace = 0x40,
    tns_service_ace = 0x4d, tns_set = 0x4e, tns_tie_break = 0x50, tns_deuce = 0x5e,
};

static const Colour white = rgb(255, 255, 255);
static const Colour gold = rgb(255, 220, 90);

static void draw_sized(Canvas& canvas, Bitmap bitmap, float x, float y, float width, Align align) {
    const Picture picture = find_picture(canvas, bitmap);
    if (picture.width == 0) {
        return;
    }
    const float k = width / static_cast<float>(picture.width);
    draw_bitmap(canvas, bitmap, {.x = x, .y = y, .align = align, .scale_x = k, .scale_y = k});
}

static std::string side_words(const Tennis& tennis, int team) {
    std::string words;
    for (int i = team * tennis_side_most; i < team * tennis_side_most + tennis.team_count[team]; ++i) {
        const int player = tennis.players[static_cast<std::size_t>(i)].player;
        words += (words.empty() ? "" : " ") + (player < max_players ? std::to_string(player + 1) + "P" : std::string("COM"));
    }
    return words;
}

// 0, 15, 30, 40, Ad; a tie-break's are counted
static std::string point_words(const Tennis& tennis, int team) {
    const int mine = tennis.points[team], theirs = tennis.points[team ^ 1];
    if (tennis.tie_breaking) {
        return std::to_string(mine);
    }
    if (mine >= 3 && theirs >= 3) {
        return mine > theirs ? "Ad" : "40";
    }
    static constexpr const char* calls[4] = {"0", "15", "30", "40"};
    return calls[std::min(mine, 3)];
}

// top left: each side, its sets, games and points; the server marked. decomp2: HUD kinds 2 and 13
static void draw_board(Canvas& canvas, const World& world) {
    const Tennis& t = world.tennis;
    const float x = 16, y = 14, name_w = 150;
    canvas.group_x = x; // the board grows about its corner as one
    canvas.group_y = y;
    draw_wood(canvas, x - 6, y - 6, name_w + 150, 64, 0.9f);
    draw_words(canvas, "Sets", x + name_w + 22, y + 2, Align::centre, gold, 0.4f);
    draw_words(canvas, "Games", x + name_w + 68, y + 2, Align::centre, gold, 0.4f);
    for (int team = 0; team < 2; ++team) {
        const float ry = y + 22 + 20 * static_cast<float>(team);
        const bool serving = t.serving_team == team;
        draw_words_fit(canvas, (serving ? "* " : "") + side_words(t, team), x, ry, Align::left_centre,
                       serving ? gold : white, 0.5f, name_w - 4);
        draw_words(canvas, std::to_string(t.sets[team]), x + name_w + 22, ry, Align::centre, white, 0.55f);
        draw_words(canvas, std::to_string(t.games[team]), x + name_w + 68, ry, Align::centre, white, 0.55f);
        draw_words(canvas, point_words(t, team), x + name_w + 118, ry, Align::centre, gold, 0.6f);
    }
    canvas.group_x = canvas.group_y = -1;
    const bool deuce = !t.tie_breaking && t.points[0] >= 3 && t.points[0] == t.points[1];
    if (deuce && t.phase == TennisPhase::serve) {
        draw_sized(canvas, tns(tns_deuce), 320, 70, 160, Align::centre);
    }
}

static int call_picture(TennisCall call) {
    switch (call) {
    case TennisCall::play: return tns_play;
    case TennisCall::fault: return tns_fault;
    case TennisCall::double_fault: return tns_double_fault;
    case TennisCall::out: return tns_out;
    case TennisCall::net: return tns_net;
    case TennisCall::service_ace: return tns_service_ace;
    case TennisCall::return_ace: return tns_return_ace;
    case TennisCall::game: return tns_game;
    case TennisCall::set: return tns_set;
    case TennisCall::match: return tns_match;
    case TennisCall::change_ends: return tns_change_court;
    case TennisCall::tie_break: return tns_tie_break;
    default: return -1;
    }
}

static void draw_results(Canvas& canvas, const World& world) {
    const Tennis& t = world.tennis;
    draw_wood(canvas, 100, 140, 440, 220, 0.92f);
    const int winner = t.winner <= 1 ? t.winner : 0;
    draw_sized(canvas, tns(tns_end_win), 320, 110, 180, Align::centre);
    draw_words_fit(canvas, side_words(t, winner), 320, 165, Align::centre, gold, 0.8f, 400);
    static constexpr const char* rows[4] = {"Return aces", "Service aces", "Smashes", "Double faults"};
    draw_words_fit(canvas, side_words(t, 0), 380, 205, Align::centre, white, 0.45f, 100);
    draw_words_fit(canvas, side_words(t, 1), 480, 205, Align::centre, white, 0.45f, 100);
    std::string sets;
    for (int s = 0; s < t.sets_played; ++s) {
        sets += (s ? "  " : "") + std::to_string(t.set_games[static_cast<std::size_t>(s)][0]) + "-" +
                std::to_string(t.set_games[static_cast<std::size_t>(s)][1]);
    }
    draw_words(canvas, sets, 320, 335, Align::centre, gold, 0.55f);
    for (int r = 0; r < 4; ++r) {
        const float ry = 232 + 22 * static_cast<float>(r);
        draw_words(canvas, rows[r], 130, ry, Align::left_centre, white, 0.5f);
        draw_words(canvas, std::to_string(t.stats[0][static_cast<std::size_t>(r)]), 380, ry, Align::centre, white, 0.55f);
        draw_words(canvas, std::to_string(t.stats[1][static_cast<std::size_t>(r)]), 480, ry, Align::centre, white, 0.55f);
    }
    if (t.steps > 120) {
        draw_words(canvas, "{accept} Menu", 320, 390, Align::centre, white, 0.6f);
    }
}

void draw_tennis_hud(Canvas& canvas, const World& world, int player) {
    const Tennis& t = world.tennis;
    if (t.phase == TennisPhase::results) {
        draw_results(canvas, world);
        return;
    }
    // the board pivots at its own corner on a wide window, as the original's (decomp2: tn_sprite.c)
    canvas.anchor = pivot_anchor(16);
    draw_board(canvas, world);
    canvas.anchor = 0;
    const bool calling = t.phase == TennisPhase::intro || t.phase == TennisPhase::point_over ||
                         t.phase == TennisPhase::game_over || t.phase == TennisPhase::change_ends;
    if (calling && t.steps < 140) {
        const int picture = call_picture(t.call);
        if (picture >= 0) {
            const float grow = std::min(1.0f, (static_cast<float>(t.steps) + canvas.part) / 8);
            draw_sized(canvas, tns(picture), 320, 200, 300 * grow, Align::centre);
        }
    }
    // what to press: the server's, then everyone's
    const TennisPlayer& server = t.players[t.server];
    if (t.phase == TennisPhase::serve && server.player == player && t.toss == 0) {
        draw_words(canvas, "{move} Walk  {accept} Fast serve  {back} Slow serve", 320, 440, Align::centre, white, 0.5f);
    } else if (t.phase == TennisPhase::serve && server.player == player) {
        draw_words(canvas, "{move} Aim  {accept} Hit", 320, 440, Align::centre, white, 0.5f);
    } else if ((t.phase == TennisPhase::serve || t.phase == TennisPhase::rally) && t.games_played == 0 &&
               t.points_played < 2) {
        draw_words(canvas, "{move} Run, aim  {accept} Drive  {back} Slice", 320, 440, Align::centre, white, 0.5f);
    }
    if (player < max_players) {
        draw_turn_countdown(canvas, world, player, 300);
    }
}
