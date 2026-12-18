// Monkey Tennis's HUD: which of the original's messages the match calls for and when, as its sequence
// does, and the sprites drawn. What to press is ours. decomp2: tn_seq.c, tn_match.c (tn_point_call,
// tn_hud_set_players, tn_hud_show_points), tn_act.c (the toss sends the points away)
#include "screens/tennis_hud.hpp"

#include "render/sprite_frame.hpp"
#include "screens/text.hpp"
#include "screens/turn_countdown.hpp"
#include "screens/ui.hpp"

#include <algorithm>
#include <cstdlib>

// bmp_tennis.tpl's pictures, by the names' order (decomp2: sun_flare.c tennisTextureNames)
static Bitmap tns(int index) {
    return static_cast<Bitmap>((bank_tennis << 8) + index);
}

static bool is_game_call(TennisCall call) {
    return call == TennisCall::game || call == TennisCall::set || call == TennisCall::match;
}

// the word a point's end shows first: out 5, net 6, fault 7, double fault 8, service ace 10, return ace 11
static int word_kind(TennisCall call) {
    switch (call) {
    case TennisCall::out: return 5;
    case TennisCall::net: return 6;
    case TennisCall::fault: return 7;
    case TennisCall::double_fault: return 8;
    case TennisCall::service_ace: return 10;
    case TennisCall::return_ace: return 11;
    default: return 0;
    }
}

// as called: 0, 15, 30, 40, 41 for advantage; a tie-break's counted. decomp2: show_points
static int called(int points, bool tie_break) {
    static constexpr int calls[5] = {0, 15, 30, 40, 41};
    if (tie_break) {
        return points == 7 ? 41 : points;
    }
    return calls[points % 5];
}

// who is in each of the four places, and their monkeys. decomp2: tn_hud_set_players, tn_hud_set_names
static void set_players(TennisHud& hud, const World& world) {
    const Tennis& t = world.tennis;
    hud.player_count = t.count > 2 ? 4 : 2;
    for (int slot = 0; slot < 4; ++slot) {
        const int team = slot / 2;
        int nth = hud.player_count == 2 ? 0 : slot % 2;
        if (nth >= t.team_count[team]) {
            nth = 0;
        }
        const int i = team * tennis_side_most + nth;
        const int player = t.players[static_cast<std::size_t>(i)].player;
        hud.names[static_cast<std::size_t>(slot)] = player < 4 ? player + 1 : 0;
        const Ball& ball = world.balls[static_cast<std::size_t>(i)];
        hud.characters[static_cast<std::size_t>(slot)] = world.players[ball.player % max_players].monkey % 4;
    }
    hud.doubles_7 = hud.player_count == 4 && hud.names == std::array<int, 4>{1, 0, 2, 3};
}

// what the next point can decide: 0 nothing, 19 game point for the server, 22 break point, 20 set point,
// 21 match point. decomp2: tn_point_call
static int point_call(const World& world) {
    const Tennis& t = world.tennis;
    int team = -1;
    if (t.tie_breaking) {
        for (int i = 0; i < 2; ++i) {
            if (t.points[i] == 7 || (t.points[i] == 6 && t.points[i ^ 1] <= 5)) {
                team = i;
            }
        }
        if (team < 0) {
            return 0;
        }
        return t.sets[team] + 1 >= tennis_sets_to_win(world) ? 21 : 20;
    }
    for (int i = 0; i < 2; ++i) {
        if (t.points[i] == 4 || (t.points[i] == 3 && t.points[i ^ 1] <= 2)) {
            team = i;
        }
    }
    if (team < 0) {
        return 0;
    }
    const int games = t.games[team] + 1, other = t.games[team ^ 1];
    if (games >= 50 || (std::abs(games - other) >= 2 && games >= tennis_games_a_set(world))) {
        return t.sets[team] + 1 >= tennis_sets_to_win(world) ? 21 : 20;
    }
    return t.serving_team == team ? 19 : 22;
}

static void later(TennisHud& hud, int steps, int kind) {
    if (hud.later_count < static_cast<int>(hud.later.size())) {
        hud.later[static_cast<std::size_t>(hud.later_count++)] = {steps, kind};
    }
}

// kinds above 100: clear first
static void show(TennisHud& hud, int kind) {
    if (kind > 100) {
        show_tennis_hud(hud, 1);
        kind -= 100;
    }
    if (show_tennis_hud(hud, kind) && kind == 2) {
        hud.points_up = true;
    }
}

static void keep_score(TennisHud& hud, const World& world) {
    const Tennis& t = world.tennis;
    for (int team = 0; team < 2; ++team) {
        hud.games[static_cast<std::size_t>(team)] = t.games[team];
        hud.sets[static_cast<std::size_t>(team)] = t.sets[team];
        for (int i = 0; i < 4; ++i) {
            hud.stats[static_cast<std::size_t>(i)][static_cast<std::size_t>(team)] = t.stats[team][static_cast<std::size_t>(i)];
        }
    }
}

// a point is over. decomp2: tn_seq_point_end, tn_seq_fault, tn_seq_game_won
static void point_over(TennisHud& hud, const World& before, const World& world) {
    const Tennis& t = world.tennis;
    TennisCall word = TennisCall::none, game = TennisCall::none;
    for (int i = 0; i < world.cue_count; ++i) {
        const Cue& cue = world.cues[static_cast<std::size_t>(i)];
        if (cue.kind != CueKind::tennis || static_cast<TennisCue>(cue.value & 0xFF) != TennisCue::call) {
            continue;
        }
        const auto call = static_cast<TennisCall>(cue.value >> 8);
        (is_game_call(call) ? game : word) = call;
    }
    if (word == TennisCall::none && game == TennisCall::none) {
        (is_game_call(t.call) ? game : word) = t.call;
    }
    const int first = word_kind(word);
    if (game != TennisCall::none) {
        // the word over 78, then GAME, SET or MATCH with the winners
        hud.side = t.winner == 0 ? 1 : 0;
        const int win = 16 + static_cast<int>(game) - static_cast<int>(TennisCall::game);
        if (first != 0 && first != 7) {
            show(hud, 101);
            show(hud, first);
            later(hud, 79, 100 + win);
        } else {
            later(hud, 1, 100 + win);
        }
        return;
    }
    if (word == TennisCall::fault) {
        show(hud, 101);
        later(hud, 1, 7);
        return;
    }
    // the points come after the word, or at once
    const bool tie = before.tennis.tie_breaking != 0;
    for (int team = 0; team < 2; ++team) {
        hud.prev_points[static_cast<std::size_t>(team)] = called(before.tennis.points[team], tie);
        hud.points[static_cast<std::size_t>(team)] = called(t.points[team], tie);
    }
    hud.serving_team = before.tennis.serving_team;
    hud.side = before.tennis.serve_side & 1;
    if (first == 10 || first == 11) {
        later(hud, 3, first);
        later(hud, 94, 2);
    } else if (first != 0) {
        show(hud, first);
        later(hud, 94, 2);
    } else {
        later(hud, 4, 2);
    }
}

void step_tennis_hud(TennisHud& hud, const World& before, const World& world) {
    if (world.screen != Screen::tennis) {
        return;
    }
    if (hud.starts != world.starts || before.screen != Screen::tennis) {
        hud = {};
        hud.starts = world.starts;
    }
    const Tennis& t = world.tennis;
    const Tennis& b = before.tennis;
    set_players(hud, world);
    move_tennis_hud(hud);
    // what was asked for some steps ago
    for (int i = 0; i < hud.later_count;) {
        TennisHud::Later& one = hud.later[static_cast<std::size_t>(i)];
        if (--one.steps > 0) {
            ++i;
            continue;
        }
        const int kind = one.kind;
        hud.later[static_cast<std::size_t>(i)] = hud.later[static_cast<std::size_t>(--hud.later_count)];
        show(hud, kind);
    }
    const bool entered = t.phase != b.phase;
    // the players' plates over the court from above, then PLAY. decomp2: tn_seq_intro, tn_seq_match_start
    if (entered && t.phase == TennisPhase::intro) {
        show(hud, 12);
    }
    if (t.phase == TennisPhase::intro && t.seq_step == 3 && b.seq_step == 2) {
        show(hud, 4);
    }
    if (entered && t.phase == TennisPhase::point_over) {
        point_over(hud, before, world);
    }
    // between games: the games and sets, or tie break; change court with them. decomp2: tn_seq_score,
    // tn_seq_tie_break, tn_seq_change_ends
    // (ours has the GAME call's time and this phase before changing ends: GAME stays up through it)
    if (entered && t.phase == TennisPhase::game_over) {
        keep_score(hud, world);
        if (t.tie_breaking && !b.tie_breaking) {
            show(hud, 126);
        } else if (t.games_played % 2 == 0) {
            show(hud, 113);
        }
    }
    if (entered && t.phase == TennisPhase::change_ends) {
        keep_score(hud, world);
        hud.side = 1;
        show(hud, 124);
    }
    // a point starts: the last board goes, and what the point can decide. decomp2: tn_seq_play
    if (entered && t.phase == TennisPhase::serve) {
        // A cut the point's end short (ours): what it had still to show comes now, and its word goes
        for (int i = 0; i < hud.later_count; ++i) {
            show(hud, hud.later[static_cast<std::size_t>(i)].kind);
        }
        hud.later_count = 0;
        for (int kind = 5; kind <= 11; ++kind) {
            if (hud.timers[static_cast<std::size_t>(kind)] != 0) {
                hud.timers[static_cast<std::size_t>(kind)] = 0;
                for (int i = 0; i < 4; ++i) {
                    hud.sprites[static_cast<std::size_t>(i)].bitmap = 0;
                }
            }
        }
        if (b.phase == TennisPhase::game_over) {
            show(hud, 14);
        } else if (b.phase == TennisPhase::change_ends) {
            show(hud, 25);
        }
        if (const int call = point_call(world)) {
            hud.side = t.serve_side ? 0 : 1;
            show(hud, call);
        }
    }
    if (t.phase == TennisPhase::serve && t.toss != 0 && b.toss == 0 && hud.points_up && show_tennis_hud(hud, 3)) {
        hud.points_up = false;
    }
    // the match's statistics. decomp2: tn_seq_result
    if (entered && t.phase == TennisPhase::results) {
        keep_score(hud, world);
        show(hud, 101);
        later(hud, 3, 15);
    }
}

void draw_tennis_hud(Canvas& canvas, const TennisHud& hud, const World& world, int player) {
    const Tennis& t = world.tennis;
    // the sprites, the furthest back first
    std::array<int, tennis_hud_sprites> order{};
    int count = 0;
    for (int i = 0; i < tennis_hud_sprites; ++i) {
        if (hud.sprites[static_cast<std::size_t>(i)].bitmap) {
            order[static_cast<std::size_t>(count++)] = i;
        }
    }
    std::stable_sort(order.begin(), order.begin() + count, [&](int a, int b) {
        return hud.sprites[static_cast<std::size_t>(a)].depth > hud.sprites[static_cast<std::size_t>(b)].depth;
    });
    for (int n = 0; n < count; ++n) {
        const TennisSprite& s = hud.sprites[static_cast<std::size_t>(order[static_cast<std::size_t>(n)])];
        if (s.opacity <= 0 || s.scale_x == 0 || s.scale_y == 0) {
            continue;
        }
        canvas.anchor = pivot_anchor(s.wide_x);
        draw_bitmap(canvas, tns(s.bitmap & 0xFF),
                    {.x = s.x, .y = s.y, .align = static_cast<Align>(s.align), .scale_x = s.scale_x,
                     .scale_y = s.scale_y, .colour = {1, 1, 1, s.opacity}, .add = {s.add, s.add, s.add, 0},
                     .flip_x = s.flip_x});
    }
    canvas.anchor = 0;
    if (t.phase >= TennisPhase::results) {
        return;
    }
    // what to press: the server's, then everyone's (ours)
    const Colour white = rgb(255, 255, 255);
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
