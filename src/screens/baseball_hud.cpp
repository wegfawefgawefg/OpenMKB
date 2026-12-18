// Monkey Baseball's HUD: which of the original's calls the game makes and when, as its match states do,
// and the sprites drawn (the wheel is the view's: baseball_view.cpp). Ours: what to press, and the turn
// countdown. decomp2: bb_hud.c, bb_game.c (bbMatchStates), bb_intro.c (the title,
// the draw)
#include "screens/baseball_hud.hpp"
#include "screens/baseball_hud_ids.hpp"

#include "render/sprite_frame.hpp"
#include "screens/text.hpp"
#include "screens/turn_countdown.hpp"
#include "screens/ui.hpp"

#include <algorithm>
#include <cmath>
#include <string>

namespace {

constexpr Vec3 bases[4] = {{0, 0, 0}, {9.6f, 0, -10}, {0, 0, -20}, {-9.6f, 0, -10}}; // decomp2: bbBases
// how long a call's own pictures run before the runs come in or the runners go round (bb_sprite.c's times)
constexpr int walk_shown = 216, hit_shown = 176, homerun_shown = 72, homerun_up = 70, homerun_runs = 300;
constexpr int run_steps = 60;   // between runs coming in. decomp2: bb_match_walk_run_main
constexpr int map_zoom = 16;
constexpr float advance_step = 0.015f; // decomp2: bbAdvanceTime

const BaseballSide& side_of(const Baseball& b, int side) {
    return b.sides[static_cast<std::size_t>((b.first ^ side) & 1)];
}

// 0 the computer, else the player's number
int player_of(const BaseballSide& side) {
    return side.count > 0 ? side.members[0] + 1 : 0;
}

int monkey_of(const World& world, int player) {
    return world.players[static_cast<std::size_t>(baseball_seat(world, player))].monkey % 4;
}

// who is on each side, and their monkeys. decomp2: bb_hud_show_title's and the others' order switch
void set_sides(BaseballHud& hud, const World& world) {
    const Baseball& b = world.baseball;
    for (int i = 0; i < 2; ++i) {
        const BaseballSide& side = side_of(b, i);
        hud.player[static_cast<std::size_t>(i)] = player_of(side);
        hud.team[static_cast<std::size_t>(i)] = monkey_of(world, side.count > 0 ? side.members[0] : baseball_computer);
    }
}

// keeps each on the map: no deeper than the fence, which is nearer at the sides. decomp2: bb_hud_update_map
BaseballMapSpot map_spot(Vec3 pos) {
    if (std::abs(pos.x) > 116) {
        pos.x = 116;
    }
    const float x = std::abs(pos.x);
    const float least = -35.0f * (x < 90 ? 1 - x / 90 : 1.0f);
    return {pos.x, std::max(pos.z, least)};
}

void update_map(BaseballHud& hud, const World& world) {
    const Baseball& b = world.baseball;
    hud.ball = map_spot(world.balls[baseball_ball].pos);
    for (int i = 0; i < baseball_fielders; ++i) {
        hud.fielders[static_cast<std::size_t>(i)] = map_spot(world.balls[static_cast<std::size_t>(baseball_first_fielder + i)].pos);
    }
    hud.runner_count = 0;
    for (int base = 1; base <= 3; ++base) {
        if (b.bases >> (base - 1) & 1) {
            hud.runners[static_cast<std::size_t>(hud.runner_count++)] = {bases[base].x, bases[base].z};
        }
    }
}

// the map's runners on their way to the next base: bit 0 the batter, then first to third. decomp2: bb_hud_advance_runners
void advance_runners(BaseballHud& hud, int on, float t) {
    hud.runner_count = 0;
    for (int base = 0; base < 4; ++base) {
        if (on >> base & 1) {
            const Vec3 from = bases[base], to = bases[(base + 1) % 4];
            hud.runners[static_cast<std::size_t>(hud.runner_count++)] = {from.x + (to.x - from.x) * t,
                                                                         from.z + (to.z - from.z) * t};
        }
    }
}

// the count, the score, the batter, the inning and the map as a pitch is readied. decomp2: bb_hud_show_match
void show_match(BaseballHud& hud, const World& world) {
    const Baseball& b = world.baseball;
    hud.count = {b.strikes, b.balls, b.outs};
    show_baseball_hud(hud, 0x1F);
    set_sides(hud, world);
    const BaseballSide& batting = b.sides[static_cast<std::size_t>(baseball_batting(b))];
    hud.batter = batting.batter % 9; // bb_score_batter2: the order's place, 1 to 9
    hud.batter_team = monkey_of(world, b.batter);
    for (int i = 0; i < 2; ++i) {
        hud.runs[0][static_cast<std::size_t>(i)] = side_of(b, i).runs;
    }
    hud.inning = b.inning + 1;
    hud.is_top = b.half == 0;
    show_baseball_hud(hud, 0x29);
    update_map(hud, world);
    show_baseball_hud(hud, 0x33);
}

// the scoreboard at the change: the halves played. decomp2: bb_hud_show_scoreboard
void show_scoreboard(BaseballHud& hud, const World& world) {
    const Baseball& b = world.baseball;
    set_sides(hud, world);
    const int next = b.inning + 1 + (b.half == 1 ? 1 : 0); // the inning after the change, from 1
    hud.inning_count = std::max(baseball_innings(world), next);
    for (int side = 0; side < 2; ++side) {
        const BaseballSide& s = side_of(b, side);
        hud.runs[0][static_cast<std::size_t>(side)] = s.runs;
        for (int i = 1; i <= 12; ++i) {
            hud.runs[static_cast<std::size_t>(i)][static_cast<std::size_t>(side)] = s.inning_runs[static_cast<std::size_t>(i - 1)];
        }
    }
    show_baseball_hud(hud, 0x1D);
}

// the draw's text: who stops it, or what came of it. decomp2: bb_hud_set_lot_player, bb_hud_set_pocket
void set_lot_who(BaseballHud& hud, const Baseball& b) {
    hud.lot_text = b.batter >= max_players ? 2 : b.batter == 1 ? 1 : 0;
    hud.lot_player = b.batter + 1;
}

int lot_result(int draw) {
    static constexpr int texts[baseball_draws] = {3, 6, 5, 9, 7, 8, 4, 10};
    return texts[std::clamp(draw, 0, baseball_draws - 1)];
}

// decomp2: bb_hud_cap_runs
void cap_runs(BaseballHud& hud) {
    int& runs = hud.runs[0][hud.is_top ? 0 : 1];
    runs = std::min(runs, 98);
}

// a run comes in every run_steps from `from`, the big runs shown at `from`. decomp2: bb_match_walk_run_*,
// bb_match_score_init and the runners reaching home (ours has no runners: one a run_steps)
void runs_in(BaseballHud& hud, int steps, int from) {
    if (hud.runs_coming <= 0 || steps < from) {
        return;
    }
    if (steps == from) {
        show_baseball_hud(hud, 1);
        show_baseball_hud(hud, 0x2A);
    }
    const int k = (steps - from) / run_steps;
    if (steps > from && (steps - from) % run_steps == 0 && k <= hud.runs_coming) {
        cap_runs(hud);
        show_baseball_hud(hud, 0x2B);
    }
}

// what follows a call while the world shows it. decomp2: bb_match_*_main
void during_call(BaseballHud& hud, const Baseball& b) {
    const int s = b.steps;
    switch (b.call) {
    case BaseballCall::walk: runs_in(hud, s, walk_shown); break;
    case BaseballCall::home_run:
        if (s == homerun_shown + homerun_up) {
            show_baseball_hud(hud, 0x28);
        }
        runs_in(hud, s, homerun_shown + homerun_runs);
        break;
    case BaseballCall::single:
    case BaseballCall::double_:
    case BaseballCall::triple:
        if (hud.runs_coming > 0) {
            runs_in(hud, s, hit_shown);
            break;
        }
        // the runners go round the map a base at a time. decomp2: bb_match_advance_main
        if (s == hit_shown) {
            show_baseball_hud(hud, 0x36);
        }
        if (s > hit_shown + map_zoom) {
            const int per_base = static_cast<int>(1 / advance_step) + 2;
            const int t = s - hit_shown - map_zoom - 1;
            const int base = t / per_base, part = t % per_base;
            if (base < hud.hit_bases && part < per_base - 1) {
                const int on = (hud.bases_before << 1 | 1) << base & 0xF;
                advance_runners(hud, on, static_cast<float>(part) * advance_step);
                show_baseball_hud(hud, 0x35);
            } else if (base == hud.hit_bases && part == 0) {
                show_baseball_hud(hud, 0x37);
            }
        }
        break;
    default: break;
    }
}

void call_made(BaseballHud& hud, const World& before, const World& world) {
    const Baseball& b = world.baseball;
    hud.game_over = b.winner != 0xFF;
    hud.runs_coming = b.runs_in;
    hud.bases_before = before.baseball.bases;
    hud.hit_timer = 0;
    switch (b.call) {
    case BaseballCall::strike:
    case BaseballCall::strikeout: show_baseball_hud(hud, 0x20); break;
    case BaseballCall::ball:
    case BaseballCall::walk: show_baseball_hud(hud, 0x21); break;
    case BaseballCall::foul: show_baseball_hud(hud, 0x23); break;
    case BaseballCall::out:
    case BaseballCall::caught:
        show_baseball_hud(hud, 1);
        show_baseball_hud(hud, 0x22);
        break;
    case BaseballCall::single:
    case BaseballCall::double_:
    case BaseballCall::triple:
        hud.hit_bases = static_cast<int>(b.call) - static_cast<int>(BaseballCall::single) + 1;
        show_baseball_hud(hud, 0x24 + hud.hit_bases - 1);
        break;
    case BaseballCall::home_run:
        hud.hit_bases = 4;
        show_baseball_hud(hud, 1);
        show_baseball_hud(hud, 0x27);
        break;
    default: break;
    }
}

} // namespace

void step_baseball_hud(BaseballHud& hud, const World& before, const World& world) {
    if (world.screen != Screen::baseball) {
        return;
    }
    const bool fresh = hud.starts != world.starts || before.screen != Screen::baseball;
    if (fresh) {
        hud = {};
        hud.starts = world.starts;
    }
    const Baseball& b = world.baseball;
    const Baseball& p = before.baseball;
    const bool entered = fresh || b.phase != p.phase;
    // the title: in, out on A, then cleared. decomp2: bb_title_*
    if (entered && b.phase == BaseballPhase::title) {
        set_sides(hud, world);
        show_baseball_hud(hud, 0x2D);
    }
    if (b.phase == BaseballPhase::title && b.title_out && !p.title_out) {
        show_baseball_hud(hud, 0x2F);
    }
    if (!fresh && p.phase == BaseballPhase::title && b.phase != BaseballPhase::title) {
        show_baseball_hud(hud, 1);
    }
    // the draw: the scoreboard goes, the text rises, then says what came of it and goes. decomp2: bb_lot_*
    if (!fresh && b.phase == BaseballPhase::wheel && p.phase == BaseballPhase::change) {
        show_baseball_hud(hud, 0x2C);
    }
    // (the panel 45 steps in, as bb_lot_init's timer: decomp2 bb_lot_appear, bb_lot_spin, bb_lot_input_skip)
    const bool drawing = b.phase == BaseballPhase::wheel && p.phase == BaseballPhase::wheel && !fresh;
    if (drawing && b.lot == BaseballLot::appear && b.lot_timer == 0 && p.lot_timer == 1) {
        set_lot_who(hud, b);
        show_baseball_hud(hud, 0x38);
    }
    if (drawing && b.lot == BaseballLot::leave && p.lot == BaseballLot::spin) {
        hud.lot_text = lot_result(b.wheel_draw);
        show_baseball_hud(hud, 0x39);
    }
    if (drawing && b.lot_input == 0 && p.lot_input == 2) {
        show_baseball_hud(hud, 0x3A);
    }
    // ours: the fade back from the draw's flight. decomp2: bb_match_resume_main's bb_fade_in(30)
    hud.fade_in = b.phase == BaseballPhase::ready && p.phase == BaseballPhase::wheel ? 30 : std::max(hud.fade_in - 1, 0);
    // a pitch is readied: PLAY BALL the first time. decomp2: bb_match_init, bb_match_ready_init
    if (entered && b.phase == BaseballPhase::ready) {
        if (p.phase != BaseballPhase::wheel) {
            show_baseball_hud(hud, 1);
        } else if (b.halves == 0) {
            show_baseball_hud(hud, 0x1E);
        }
        show_match(hud, world);
    }
    // the ball is hit: ten steps on only the map stays. decomp2: bb_match_pitch_main
    if (entered && b.phase == BaseballPhase::hit) {
        hud.hit_timer = 10;
    }
    if (hud.hit_timer > 0 && (b.phase == BaseballPhase::hit || b.phase == BaseballPhase::chase) && --hud.hit_timer == 0) {
        show_baseball_hud(hud, 1);
        update_map(hud, world);
        show_baseball_hud(hud, 0x33);
    }
    if (entered && b.phase == BaseballPhase::call) {
        call_made(hud, before, world);
    }
    if (b.phase == BaseballPhase::call) {
        during_call(hud, b);
    }
    // the map follows the ball, the fielders and the runners. decomp2: bb_hud_move_map
    const bool playing = b.phase >= BaseballPhase::ready && b.phase <= BaseballPhase::chase;
    if (playing || (b.phase == BaseballPhase::call && b.call == BaseballCall::foul)) {
        update_map(hud, world);
        show_baseball_hud(hud, 0x35);
    }
    // the change: the scoreboard till A. decomp2: bb_match_change_init
    if (entered && b.phase == BaseballPhase::change) {
        show_baseball_hud(hud, 1);
        show_scoreboard(hud, world);
    }
    // GAME SET, then the result. decomp2: bb_match_game_set_init, bb_match_ending_init (bb_hud_show_final)
    if (entered && b.phase == BaseballPhase::game_set) {
        show_baseball_hud(hud, 1);
        show_baseball_hud(hud, b.mercy ? 0x31 : 0x30);
    }
    if (entered && b.phase == BaseballPhase::results) {
        set_sides(hud, world);
        for (int i = 0; i < 2; ++i) {
            hud.runs[0][static_cast<std::size_t>(i)] = side_of(b, i).runs;
        }
        show_baseball_hud(hud, 0x32);
    }
    move_baseball_hud(hud);
}

// a line of the draw's text: font 3, squeezed to 432 across. decomp2: bb_lot_text_draw
static void draw_lot_line(Canvas& canvas, const BaseballHud& hud, const BaseballSprite& s) {
    std::string text = baseball_lot_line(s.line);
    if (s.line == 0 && hud.lot_player > 2) {
        text[0] = static_cast<char>('0' + hud.lot_player);
    }
    float sx = s.scale_x;
    const float width = text_width(Font::text2, text) * sx;
    if (width > 432) {
        sx *= 432 / width;
    }
    canvas.anchor = 0;
    draw_text(canvas, Font::text2, text,
              {.x = s.x, .y = s.y - 12 * s.scale_y, .align = s.line < 12 ? Align::centre_top : Align::left_top,
               .scale_x = sx, .scale_y = s.scale_y, .colour = {1, 1, 1, s.opacity}});
}

// what to press (ours)
static void draw_help(Canvas& canvas, const World& world, int player) {
    const Baseball& b = world.baseball;
    const char* help = nullptr;
    if (player == b.pitcher && b.phase == BaseballPhase::ready) {
        help = "{move} Aim  {accept} Throw  {spin_left}{spin_right} Fielders";
    } else if (player == b.pitcher && (b.phase == BaseballPhase::wind_up || b.phase == BaseballPhase::pitch)) {
        help = "{move} Speed and curve";
    } else if (player == b.batter && b.phase <= BaseballPhase::pitch && b.phase >= BaseballPhase::ready) {
        help = "{move} Step  {accept} Swing";
    } else if (b.phase == BaseballPhase::hit && std::find(b.fielder_by.begin(), b.fielder_by.end(), player) != b.fielder_by.end()) {
        help = "{move} Fielders";
    }
    if (help) {
        draw_words(canvas, help, 16, 24, Align::left_centre, rgb(255, 255, 255), 0.5f);
    }
}

void draw_baseball_hud(Canvas& canvas, const BaseballHud& hud, const World& world, int player) {
    const Baseball& b = world.baseball;
    // the draw's fade out and the match's fade in. decomp2: bb_fade_out(30), bb_fade_in(30)
    float dark = b.phase == BaseballPhase::wheel && b.lot == BaseballLot::fade ? 1 - (b.lot_timer - canvas.part) / 30 : 0;
    if (hud.fade_in > 0) {
        dark = (static_cast<float>(hud.fade_in) - canvas.part) / 30;
    }
    if (dark > 0) {
        canvas.anchor = 0;
        draw_fill(canvas, -1000, -1000, 3000, 3000, {0, 0, 0, std::min(dark, 1.0f)});
    }
    // the sprites, the furthest back first
    std::array<int, baseball_hud_sprites> order{};
    int count = 0;
    for (int i = 0; i < baseball_hud_sprites; ++i) {
        if (hud.sprites[static_cast<std::size_t>(i)].bitmap) {
            order[static_cast<std::size_t>(count++)] = i;
        }
    }
    std::stable_sort(order.begin(), order.begin() + count, [&](int x, int y) {
        return hud.sprites[static_cast<std::size_t>(x)].depth > hud.sprites[static_cast<std::size_t>(y)].depth;
    });
    // bitmap group 15's sprites are all a little cyan (bb_sprite.c sprites_new's 0xE5, 0xF2, 0xF2)
    const Colour tint = rgb(0xE5, 0xF2, 0xF2);
    for (int n = 0; n < count; ++n) {
        const BaseballSprite& s = hud.sprites[static_cast<std::size_t>(order[static_cast<std::size_t>(n)])];
        if (s.opacity <= 0 || s.scale_x == 0 || s.scale_y == 0) {
            continue;
        }
        if (s.line >= 0) {
            draw_lot_line(canvas, hud, s);
            continue;
        }
        canvas.anchor = pivot_anchor(s.wide_x);
        if (s.player) {
            draw_words(canvas, std::to_string(s.player) + "P", s.x, s.y, static_cast<Align>(s.align),
                       rgb(255, 255, 255, s.opacity), 0.7f * s.scale_y);
            continue;
        }
        const int bank = (s.bitmap >> 8) == 0x16 ? bank_bbl : bank_com2;
        draw_bitmap(canvas, static_cast<Bitmap>((bank << 8) + (s.bitmap & 0xFF)),
                    {.x = s.x, .y = s.y, .align = static_cast<Align>(s.align), .scale_x = s.scale_x,
                     .scale_y = s.scale_y, .colour = {tint.r, tint.g, tint.b, s.opacity},
                     .add = {s.add, s.add, s.add, 0}});
    }
    canvas.anchor = 0;
    if (b.phase >= BaseballPhase::change) {
        return;
    }
    draw_help(canvas, world, player);
    if (player < max_players) {
        draw_turn_countdown(canvas, world, player, 300);
    }
}
