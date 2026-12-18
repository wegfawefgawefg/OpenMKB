// decomp2: mini_fight_11.c, game 2's parts of a fighter's panel: the win bar above the score and the
// handicap gauge under the face
#include "screens/fight_hud.hpp"

#include "screens/bitmaps.hpp"

#include <algorithm>
#include <cmath>

// the line, the knobs, the bananas, the handicap's lamps and its HND. label, the shine in bmp_fgt2.tpl
static constexpr int bar_line = 0x00, bar_knob = 0x01, lamp = 0x02, handicap_label = 0x03, bar_banana = 0x04,
                     bar_shine = 0x0B;
// by the KO points needed to win: the bar's place over the panel and the gap between its knobs
static constexpr float bar_x[5] = {86, 74, 62, 56, 50};
static constexpr float bar_y = -12;
static constexpr int bar_gaps[5] = {0, 16, 16, 12, 10};
static constexpr float lamp_lit[3] = {255, 255, 255};
static constexpr float lamp_dim[3] = {136, 128, 128};

static Bitmap fgt2(int index) {
    return static_cast<Bitmap>(bank_fgt2 << 8 | index);
}

// in a sudden death the bar drops and bounces; out of it, it rises back.
// decomp2: fight_hud_win_bar_main, fight_hud_handicap_main
void step_fight_panel2(FightHudPanel& panel, const World& world, int player, Colour colour, std::uint32_t ticks) {
    const Fight& fight = world.fight;
    const Fighter& fighter = fight.fighters[player];
    const bool sudden = fight.phase == FightPhase::sudden_countdown || fight.phase == FightPhase::sudden;
    if (!sudden) {
        const float old = panel.bar_drop;
        panel.bar_drop += 0.1f * -panel.bar_drop;
        panel.bar_vel = panel.bar_drop - old;
    } else {
        panel.bar_vel = (panel.bar_vel + 0.32f) * 0.99f;
        panel.bar_drop += panel.bar_vel;
        if (panel.bar_drop > 28) {
            panel.bar_drop = 28;
            if (panel.bar_vel > 0) {
                // the original takes -0.9 to -0.7 by rand()
                panel.bar_vel *= -0.9f + 0.2f * static_cast<float>((ticks * 37 + static_cast<std::uint32_t>(player) * 11) % 100) / 100;
            }
        }
    }

    // our fighters have no handicap: the middle lamp is theirs. A round's winner flashes the others in
    // their colour, in one of two patterns by the round
    const int handicap = 0;
    const bool winner = fight.phase == FightPhase::round_end && fighter.rank == 0;
    const int pattern = (fight.round + 1) % 2; // ours counts rounds from 1
    int runner = static_cast<int>((ticks >> 4) & 7);
    if (runner >= 5) {
        runner = 5 - (runner - 3);
    }
    runner -= 2;
    const float flash[3] = {0.5f * (256 + colour.r * 255), 0.5f * (256 + colour.g * 255), 0.5f * (256 + colour.b * 255)};
    for (int i = -2; i <= 2; ++i) {
        FightHudLamp& it = panel.lamps[static_cast<std::size_t>(i + 2)];
        const float* to = handicap == i ? lamp_lit : lamp_dim;
        for (int c = 0; c < 3; ++c) {
            it.base[c] += 0.1f * (to[c] - it.base[c]);
        }
        if (!winner) {
            for (float& c : it.add) {
                c *= 0.9f;
            }
            continue;
        }
        float on = 1;
        if (i != handicap) {
            on = pattern == 0 ? static_cast<float>((((ticks >> 5) + static_cast<std::uint32_t>(i)) & 1) == 0)
                              : static_cast<float>(i == runner);
        }
        for (int c = 0; c < 3; ++c) {
            const float target = i == handicap ? 255 : flash[c] * on;
            it.add[c] += 0.1f * (target - it.add[c]);
        }
    }
}

// decomp2: fight_hud_win_bar_draw, fight_hud_handicap_draw
void draw_fight_panel2(Canvas& canvas, const FightHudPanel& panel, int need, int player, float x, float y, float size) {
    need = std::clamp(need, 1, 5);
    const auto at = [&](float dx, float dy, float sx, float sy, Align align = Align::left_top) {
        return Look{.x = x + dx * size, .y = y + dy * size, .align = align, .scale_x = sx * size, .scale_y = sy * size};
    };
    const float bx = bar_x[need - 1];
    const float by = bar_y + panel.bar_drop;
    const int gap = bar_gaps[need - 1];
    const float step = static_cast<float>(gap + 8);
    // the line between the first knob and the last, its picture 8 wide
    float width = static_cast<float>(gap * (need - 1));
    if (need > 2) {
        width += 8.0f * static_cast<float>(need - 2);
    }
    if (width > 0) {
        draw_bitmap(canvas, fgt2(bar_line), at(bx + 8, by, width / 8, 1));
    }
    for (int i = 0; i < need; ++i) {
        draw_bitmap(canvas, fgt2(bar_knob), at(bx - 2 + step * static_cast<float>(i), by - 2, 1, 1));
    }
    // a banana on each knob won, popping in big
    for (int i = 0; i < need; ++i) {
        const FightHudStar& star = panel.star[static_cast<std::size_t>(i)];
        if (star.scale > 0) {
            Look banana = at(bx + step * static_cast<float>(i), by + 1, star.scale, star.scale, Align::centre);
            banana.turn = star.turn * 360 / 65536;
            draw_bitmap(canvas, fgt2(bar_banana), banana);
        }
    }
    // while one is big, nine shines go round it on a tilted ring
    const int time = static_cast<int>(canvas_steps(canvas)) + (player << 11);
    static constexpr float turn = 6.2831853f / 65536;
    for (int i = 0; i < need; ++i) {
        const FightHudStar& star = panel.star[static_cast<std::size_t>(i)];
        if (star.scale <= 1) {
            continue;
        }
        const float r = 32 * star.alpha;
        for (int j = 9; j > 0; --j) {
            const float z_turn = static_cast<float>((time << 9) + (10 - j) * 0x1C71) * turn;
            const float px = -r * std::sin(z_turn);
            const float py0 = r * std::cos(z_turn);
            const float py = py0 * 0.70710678f;
            const float pz = py0 * 0.70710678f;
            const float y_turn = static_cast<float>(time << 6) * turn;
            const float sx = px * std::cos(y_turn) + pz * std::sin(y_turn);
            Look shine = at(bx + step * static_cast<float>(i) + sx, by + 1 + py, 1, 1, Align::centre);
            shine.turn = static_cast<float>(((time << 5) + (j << 9)) & 0xFFFF) * 360 / 65536;
            draw_bitmap(canvas, fgt2(bar_shine), shine);
        }
    }

    // HND. and five lamps for -2 to 2
    draw_bitmap(canvas, fgt2(handicap_label), at(10, 34, 1, 1));
    for (int k = 0; k < 5; ++k) {
        const FightHudLamp& it = panel.lamps[static_cast<std::size_t>(k)];
        Look look = at(50 + 17 * static_cast<float>(k), 36, 1, 1);
        look.colour = rgb(static_cast<int>(it.base[0]), static_cast<int>(it.base[1]), static_cast<int>(it.base[2]));
        look.add = rgb(static_cast<int>(it.add[0]), static_cast<int>(it.add[1]), static_cast<int>(it.add[2]), 0);
        draw_bitmap(canvas, fgt2(lamp), look);
    }
}
