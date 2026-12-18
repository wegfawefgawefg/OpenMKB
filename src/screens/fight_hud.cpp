// decomp: mini_fight_11.c
#include "screens/fight_hud.hpp"

#include "math/trig.hpp"

#include "render/renderer.hpp"
#include "render/sprite_frame.hpp"
#include "screens/player_badge.hpp"
#include "screens/target_hud.hpp"
#include "screens/text.hpp"
#include "view/commend_view.hpp"
#include "world/commend.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

static constexpr float panel_gap = 146;

// game 1's picture, or the same one in game 2's bmp_fgt2.tpl, which has them in another order
static Bitmap fgt(const World& world, Bitmap one) {
    static constexpr int order2[11] = {4, 0, 1, 5, 6, 7, 8, 9, 10, 12, 11};
    const int index = (static_cast<int>(one) & 0xFF) % 11;
    return world.fight.game == Game::two ? static_cast<Bitmap>(bank_fgt2 << 8 | order2[index]) : one;
}

// the score springs to `target`, bouncing back off it. decomp: fight_hud_result_score_main
static void spring_score(FightHudPanel& panel, float target) {
    panel.score_vel -= panel.score_vel / 64;
    const float pull = panel.score > target ? -0.0167f : 0.0167f;
    panel.score_vel += pull;
    panel.score += panel.score_vel;
    if ((pull < 0) == (panel.score < target)) {
        panel.score = target;
        if ((pull < 0) == (panel.score_vel < 0)) {
            panel.score_vel *= -0.375f;
        }
    }
}

// a round won pops in big, with a spin; then every star eases
static void step_stars(FightHudPanel& panel, int count) {
    if (panel.stars != count) {
        panel.stars = count;
        for (int k = 0; k < count; ++k) {
            FightHudStar& star = panel.star[static_cast<std::size_t>(k)];
            if (star.target == 0) {
                star.target = 1.5f;
                star.turn_vel += (k % 2 ? 1 : -1) * 3000.0f;
                star.target_alpha = 1;
            }
        }
    }
    for (FightHudStar& star : panel.star) {
        star.turn_vel = star.turn_vel * 0.98f - 0.025f * star.turn;
        star.turn += star.turn_vel;
        star.scale_vel = star.scale_vel * 0.9f + 0.1f * (star.target - star.scale);
        star.scale += star.scale_vel;
        star.alpha += 0.05f * (star.target_alpha - star.alpha);
    }
}

// game 1's prize-giving: the counters count up once their podium is seen.
// decomp: fight_hud_show_results, fight_hud_result_score_main, fight_hud_result_win_bar_main
static void step_fight_podiums(FightHud& hud, const World& world) {
    const bool shown = commend_shown(world) && world.fight.game == Game::one;
    for (int i = 0; i < max_players; ++i) {
        FightPodiumPanel& podium = hud.podiums[static_cast<std::size_t>(i)];
        const Fighter& fighter = world.fight.fighters[i];
        if (!shown || !fighter.in) {
            podium = {};
            continue;
        }
        podium.total = std::min(fighter.total + std::max(fighter.score, 0), 9999);
        spring_score(podium.panel, podium.seen ? static_cast<float>(podium.total) : 0.0f);
        int count = 0;
        if (podium.seen) {
            count = fighter.wins;
            if (podium.panel.stars < fighter.wins) {
                podium.timer += 1;
                count = std::min<int>(fighter.wins, podium.timer >> 4);
            }
        }
        step_stars(podium.panel, std::min(count, 5));
    }
}

static Colour player_colour(const World& world, int player);
static void step_win_cards(FightHud& hud, const World& world);

// decomp: fight_hud_panel_init, fight_hud_score_main, fight_hud_win_bar_main
void step_fight_hud(FightHud& hud, const World& world) {
    step_fight_podiums(hud, world);
    step_win_cards(hud, world);
    const Fight& fight = world.fight;
    const bool fresh = hud.round != fight.round;
    hud.round = fight.round;
    ++hud.ticks;
    // decomp: fight_hud_init and fight_hud_start_count_down's reset_bomb_spark
    if (fresh || fight.phase == FightPhase::countdown) {
        const std::uint32_t seed = hud.spark.seed;
        hud.spark = {};
        hud.spark.seed = seed;
    }
    if (fight.game == Game::one) {
        const bool running = fight.phase == FightPhase::play && fight.clock < hud.last_clock;
        step_bomb_spark(hud.spark, fuse_left(static_cast<float>(fight.clock), static_cast<float>(fight.clock_start)),
                        running);
    }
    hud.last_clock = fight.clock;
    for (int i = 0; i < max_players; ++i) {
        FightHudPanel& panel = hud.panels[static_cast<std::size_t>(i)];
        const Fighter& fighter = fight.fighters[i];
        const int wins = std::min<int>(fighter.wins, 5);
        if (fight.game == Game::two && fighter.in) {
            step_fight_panel2(panel, world, i, player_colour(world, i), hud.ticks);
        }
        if (fresh || !fighter.in) {
            const auto lamps = panel.lamps;
            panel = {};
            panel.lamps = lamps;
            panel.score = static_cast<float>(fighter.score);
            panel.stars = wins;
            for (int k = 0; k < wins; ++k) {
                panel.star[static_cast<std::size_t>(k)].scale = panel.star[static_cast<std::size_t>(k)].target = 1;
            }
            continue;
        }
        // the score springs to the real one, bouncing back off it
        const float target = static_cast<float>(fighter.score);
        // a new round starts from nothing
        const bool starting = fight.phase == FightPhase::intro || fight.phase == FightPhase::countdown;
        if (starting || (std::fabs(panel.score - target) < 0.01f && std::fabs(panel.score_vel) < 0.05f)) {
            panel.score = target;
            panel.score_vel = 0;
        }
        panel.score_vel -= panel.score_vel / 64;
        const float pull = panel.score > target ? -0.0167f : 0.0167f;
        panel.score_vel += panel.score == target ? 0 : pull;
        panel.score += panel.score_vel;
        if ((pull < 0) == (panel.score < target)) {
            panel.score = target;
            if ((pull < 0) == (panel.score_vel < 0)) {
                panel.score_vel *= -0.375f;
            }
        }
        // a round won pops in big, with a spin
        if (panel.stars != wins) {
            panel.stars = wins;
            for (int k = 0; k < wins; ++k) {
                FightHudStar& star = panel.star[static_cast<std::size_t>(k)];
                if (star.target == 0) {
                    star.target = 1.5f;
                    star.turn_vel += (k % 2 ? 1 : -1) * 3000.0f;
                    star.target_alpha = 1;
                }
            }
        }
        for (FightHudStar& star : panel.star) {
            star.turn_vel = star.turn_vel * 0.98f - 0.025f * star.turn;
            star.turn += star.turn_vel;
            star.scale_vel = star.scale_vel * 0.9f + 0.1f * (star.target - star.scale);
            star.scale += star.scale_vel;
            star.alpha += 0.05f * (star.target_alpha - star.alpha);
        }
    }
}

static Colour player_colour(const World& world, int player) {
    static constexpr int colours[10][3] = {{255, 0, 0},   {0, 0, 255},   {255, 255, 0}, {0, 255, 0},   {255, 0, 255},
                                           {0, 255, 255}, {255, 128, 0}, {128, 0, 255}, {255, 0, 128}, {128, 255, 0}};
    const int* c = colours[world.players[player].ball_colour % 10];
    return rgb(c[0], c[1], c[2]);
}

static Colour lighter(Colour colour) {
    return {0.5f + 0.5f * colour.r, 0.5f + 0.5f * colour.g, 0.5f + 0.5f * colour.b, colour.a};
}

// 1P to 8P in the ball's colour, or COM
static void draw_who(Canvas& canvas, const World& world, int player, const Look& look) {
    const int badge = world.fight.fighters[player].computer ? badge_computer : player;
    draw_player_badge(canvas, BadgeFamily::big, badge, world.players[player].ball_colour, look);
}

// game 2's: frame, a turning ball that pulses red in the last ten seconds, the time, the top.
// decomp2: fight_hud_timer_init, fight_hud_timer_ball_main, fight_hud_timer_text_draw
static void draw_clock2(Canvas& canvas, const Fight& fight, float since, bool shown) {
    const float y = shown ? std::min(4.0f, -124 + 8.5333338f * since) : std::max(-124.0f, 4 - 4.2666669f * since);
    if (y <= -124) {
        return;
    }
    const int clock = fight.phase == FightPhase::countdown ? fight.clock_start : fight.clock;
    const int gone = fight.clock_start - clock;
    const int late = std::max(0, 600 - clock); // steps under ten seconds
    const float turned = -64.0f * static_cast<float>(gone) - 2.0f * static_cast<float>(late) * static_cast<float>(late + 1);
    Colour tint = {1, 1, 1, 1};
    if (clock == 0) {
        tint = {64.0f / 255, 0, 0, 1};
    } else if (late > 0) {
        const float pulse = 1.0f - std::sin(static_cast<float>(late) * static_cast<float>(late) * 0.0004f + late * 0.013f);
        tint.g = tint.b = (255.0f - 192.0f * std::clamp(pulse, 0.0f, 1.0f)) / 255.0f;
    }
    // pivoted at 96 in the original's 16:9 mode (decomp2: fight_hud_timer_text_draw)
    canvas.anchor = pivot_anchor(96);
    draw_bitmap(canvas, bmp2_nml_clock, {.x = 64, .y = y, .align = Align::centre_top});
    draw_bitmap(canvas, bmp2_nml_ball, {.x = 71, .y = y + 7 + 47, .align = Align::centre,
                                        .turn = turned * (360.0f / 65536.0f), .colour = tint});
    char text[16];
    std::snprintf(text, sizeof text, "%03d", clock / 60);
    draw_text(canvas, Font::num2_28x40, text, {.x = 64, .y = y + 27, .align = Align::centre_top});
    std::snprintf(text, sizeof text, ":%02d", static_cast<int>(100.0f * (static_cast<float>(clock % 60) / 60.0f)));
    draw_text(canvas, Font::num2_16x24, text, {.x = 59, .y = y + 67, .align = Align::centre_top});
    draw_bitmap(canvas, bmp2_nml_time, {.x = 64, .y = y, .align = Align::centre_top});
    canvas.anchor = 0;
}

// decomp: fight_hud_timer_frame_main, fight_hud_timer_main, draw_timer_bomb_fuse
static void draw_clock(Canvas& canvas, const FightHud& hud, const World& world, float steps) {
    const Fight& fight = world.fight;
    if (fight.game == Game::two) {
        const bool on = fight.phase == FightPhase::countdown || fight.phase == FightPhase::play;
        if (fight.phase != FightPhase::results && fight.phase != FightPhase::intro) {
            draw_clock2(canvas, fight, steps, on);
        }
        return;
    }
    const bool shown = fight.phase == FightPhase::countdown || fight.phase == FightPhase::play;
    const float since = steps;
    const float y = shown ? std::min(56.0f, -72 + 8.5333338f * since) : std::max(-72.0f, 56 - 4.2666669f * since);
    if (y <= -70 || fight.phase == FightPhase::results || fight.phase == FightPhase::intro) {
        return;
    }
    const int clock = fight.phase == FightPhase::countdown ? fight.clock_start : fight.clock;
    canvas.anchor = -1;
    draw_bomb_fuse(canvas, hud.spark, fuse_left(static_cast<float>(clock), static_cast<float>(fight.clock_start)), 96, y);
    draw_bitmap(canvas, bmp_nml_icon_bombtimer, {.x = 96, .y = y, .align = Align::centre});
    char text[16];
    std::snprintf(text, sizeof text, "%03d", clock / 60);
    Look time = {.x = 96, .y = y + 17, .align = Align::centre_bottom};
    draw_text(canvas, Font::num_26x38, text, time);
    time.x += text_width(Font::num_26x38, text) / 2 - 4;
    time.align = Align::left_bottom;
    std::snprintf(text, sizeof text, ":%02d", clock % 60 * 100 / 60);
    draw_text(canvas, Font::num_16x22, text, time);
    canvas.anchor = 0;
}

// the score, a digit at a time from the right (its left edge at x), rolling over like a meter.
// decomp: fight_hud_score_draw, fight_hud_result_score_draw
static void draw_digits(Canvas& canvas, const World& world, float value, float x, float y, float size) {
    const Picture digits = find_picture(canvas, fgt(world, bmp_fgt_score_num));
    const float w = static_cast<float>(digits.width) * 0.2f, h = static_cast<float>(digits.height) * 0.5f;
    const float shown = std::max(0.0f, value);
    int score = static_cast<int>(shown);
    const float part = shown - static_cast<float>(score);
    const auto put = [&](int digit, float right, float dy, float tall) {
        if (tall <= 0.01f) {
            return;
        }
        const Look look = {.x = x + right * size, .y = y + dy * size, .scale_x = size, .scale_y = size * tall};
        draw_bitmap_part(canvas, fgt(world, bmp_fgt_score_num),
                         {static_cast<float>(digit % 5) * w, static_cast<float>(digit / 5) * h, w, h}, look);
    };
    float right = 0;
    bool rolling = true; // this digit turns over with the one to its right
    do {
        const int digit = score % 10;
        score /= 10;
        if (rolling && part > 0) {
            put(digit, right, 0, 1 - part);
            put((digit + 1) % 10, right, h * (1 - part), part);
            rolling = digit == 9;
        } else {
            put(digit, right, 0, 1);
            rolling = false;
        }
        right -= 20;
    } while (score > 0 || (rolling && part > 0));
}

// the face, who it is, the score and the rounds won, `size` times the original's.
// decomp: fight_hud_add_panel
static void draw_panel(Canvas& canvas, const FightHudPanel& panel, const World& world, int player, float x, float y,
                       float size) {
    static constexpr Bitmap faces[4] = {bmp_fgt_face_a, bmp_fgt_face_m, bmp_fgt_face_b, bmp_fgt_face_g};
    const Fighter& fighter = world.fight.fighters[player];
    // lifted away while out of the sudden death
    if (fighter.state == FighterState::out && world.fight.phase == FightPhase::sudden) {
        y += 128;
    }
    const auto at = [&](float dx, float dy, float scale = 1) {
        return Look{.x = x + dx * size, .y = y + dy * size, .scale_x = scale * size, .scale_y = scale * size};
    };
    draw_bitmap(canvas, fgt(world, faces[world.players[player].monkey & 3]), at(0, 0));
    draw_who(canvas, world, player, at(10, -15));
    draw_digits(canvas, world, panel.score, x + 90 * size, y + 4 * size, size);
    draw_bitmap(canvas, fgt(world, bmp_fgt_ko), at(106, 15));
    // rounds won, out of those needed. decomp: fight_hud_win_bar_draw
    const int need = world.fight_rules.wins;
    if (world.fight.game == Game::two) {
        draw_fight_panel2(canvas, panel, need, player, x, y, size);
        return;
    }
    for (int i = 0; i < need; ++i) {
        const float sx = 56 + static_cast<float>(i) * 16;
        draw_bitmap(canvas, fgt(world, bmp_fgt_banana_point), at(sx, 36));
        const FightHudStar& star = panel.star[static_cast<std::size_t>(std::min(i, 4))];
        if (i < 5 && star.scale > 0.05f) {
            Look banana = at(sx + 5, 41, 0.75f * star.scale);
            banana.align = Align::centre;
            banana.turn = star.turn * 360 / 65536;
            draw_bitmap(canvas, fgt(world, bmp_fgt_banana), banana);
        } else if (i >= 5 && i < fighter.wins) {
            draw_bitmap(canvas, fgt(world, bmp_fgt_banana), at(sx - 3, 32, 0.75f));
        }
        // it shines while big
        if (i < 5 && star.scale > 1) {
            for (int j = 0; j < 9; ++j) {
                const float turn = canvas_steps(canvas) * 0.1f + static_cast<float>(j) * 0.698f;
                Look shine = at(sx + 5 + 16 * star.alpha * std::cos(turn), 41 + 16 * star.alpha * std::sin(turn), 0.5f);
                shine.align = Align::centre;
                shine.blend = SpriteBlend::add;
                draw_bitmap(canvas, fgt(world, bmp_fgt_shine), shine);
            }
        }
    }
}

// in a row along the bottom, smaller with more than four
static void draw_panels(Canvas& canvas, const FightHud& hud, const World& world) {
    std::array<int, max_players> order{};
    int count = 0;
    for (int i = 0; i < max_players; ++i) {
        if (world.fight.fighters[i].in) {
            order[static_cast<std::size_t>(count++)] = i;
        }
    }
    // the UI scale is taken in here, as big as the row still fits across
    const float zoom = canvas.zoom;
    const float size = std::min(zoom, 632 / (panel_gap * static_cast<float>(count)));
    const float gap = panel_gap * size;
    canvas.anchor = 0;
    canvas.zoom = 1;
    for (int k = 0; k < count; ++k) {
        const float x = 320 - gap * static_cast<float>(count) / 2 + 8 * size + gap * static_cast<float>(k);
        const float y = 480 - 60 * size;
        const int i = order[static_cast<std::size_t>(k)];
        // game 2 sets no pivot for them: its wide screen stretches the row, each panel where its middle goes
        canvas.anchor = world.fight.game == Game::two ? pivot_anchor(x - 8 * size + gap / 2) : 0;
        draw_panel(canvas, hud.panels[static_cast<std::size_t>(i)], world, i, x, y, size);
    }
    canvas.anchor = 0;
    canvas.zoom = zoom;
}

// the big shiny letters, each game's own (game 2's font 9)
static Font big_font(const World& world) {
    return world.fight.game == Game::two ? Font::asc2_72x64 : Font::asc_72x64;
}

static void draw_big(Canvas& canvas, Font font, std::string_view text, float x, float y, float sx, float sy,
                     Colour colour) {
    Look look = {.x = x, .y = y, .align = Align::centre, .scale_x = sx, .scale_y = sy, .colour = colour};
    draw_text(canvas, font, text, look);
}

// ROUND n or FINAL ROUND, a letter at a time. decomp: fight_hud_show_round_title
static void draw_round_title(Canvas& canvas, const World& world, float steps) {
    const Fight& fight = world.fight;
    const std::string title = is_final_round(world) ? "FINAL ROUND" : "ROUND " + std::to_string(fight.round);
    const float leaving = std::max(0.0f, steps - 560) / 20;
    float x = 320 - 18 * static_cast<float>(title.size() - 1);
    // the letters grow together about the middle, not each about its own third; game 2's stand on 256
    // (textAlign 5)
    canvas.group_x = 320;
    canvas.group_y = 256;
    for (std::size_t i = 0; i < title.size(); ++i, x += 36) {
        const float t = steps - static_cast<float>(i) * 6;
        if (title[i] == ' ' || t <= 0) {
            continue;
        }
        const float grown = 0.5f * (1 - std::pow(0.8f, t));
        const float flash = std::pow(0.9f, t);
        Look look = {.x = x, .y = 256, .align = world.fight.game == Game::two ? Align::centre_bottom : Align::centre, .scale_x = grown, .scale_y = grown * std::max(0.0f, 1 - leaving)};
        look.add = {flash, flash, flash, 0};
        draw_text(canvas, big_font(world), std::string_view(&title[i], 1), look);
    }
    canvas.group_x = canvas.group_y = -1;
}

// 3, 2, 1, squashing as they spring in, then FIGHT. decomp: fight_hud_count_down_main
static void draw_count_down(Canvas& canvas, Font font, float steps, int length) {
    const float left = static_cast<float>(length) - steps;
    if (left > 0) {
        const int digit = static_cast<int>((left + 59) / 60);
        const float t = std::fmod(static_cast<float>(length) - left, 60.0f);
        const float spring = 1 - std::exp(-t * 0.25f) * std::cos(t * 0.45f);
        const float wobble = std::exp(-t * 0.2f) * std::sin(t * 0.45f) * 0.3f;
        draw_big(canvas, font, std::to_string(digit), 320, 240, 2 * (spring + wobble), 2 * (spring - wobble), {1, 1, 1, 1});
        return;
    }
    const float t = -left;
    if (t > 90) {
        return;
    }
    float sx = 1 - std::exp(-t * 0.3f) * std::cos(t * 0.4f), sy = sx;
    if (t > 60) {
        sx += (t - 60) * 0.07f;
        sy *= std::max(0.0f, 1 - (t - 60) / 25);
    }
    draw_big(canvas, font, "FIGHT", 320, 240, sx, sy, {1, 1, 1, 1});
}

// the round's winners, in seat order
static int round_winners(const World& world, std::array<int, max_players>& winners) {
    int count = 0;
    for (int i = 0; i < max_players; ++i) {
        if (world.fight.fighters[i].in && world.fight.fighters[i].rank == 0) {
            winners[static_cast<std::size_t>(count++)] = i;
        }
    }
    return count;
}

// where the winners' words fly in from and settle, by number of winners; five to eight (ours) in two columns
// of four rows. decomp: winCardLayouts; decomp2: winCardLayouts (bigger for two to four)
static FightWinCard win_card(const World& world, int count, int k) {
    struct Layout {
        float x, y, to_x, to_y, scale, to_scale;
    };
    static constexpr Layout one[1] = {{320, 240, 320, 120, 0, 1}};
    static constexpr Layout two[2] = {{-160, 240, 160, 240, 0.6f, 0.6f}, {800, 240, 480, 240, 0.6f, 0.6f}};
    static constexpr Layout three[3] = {
        {320, 180, 320, 140, 0, 0.6f}, {-160, 300, 160, 300, 0.6f, 0.6f}, {800, 300, 480, 300, 0.6f, 0.6f}};
    static constexpr Layout four[4] = {{-160, 180, 160, 140, 0.55f, 0.55f}, {800, 180, 480, 140, 0.55f, 0.55f},
                                       {-160, 300, 160, 300, 0.55f, 0.55f}, {800, 300, 480, 300, 0.55f, 0.55f}};
    Layout at;
    if (count <= 4) {
        static constexpr const Layout* layouts[4] = {one, two, three, four};
        at = layouts[count - 1][k];
        if (world.fight.game == Game::two && count > 1) {
            at.scale = at.scale == 0 ? 0 : (count == 4 ? 0.6f : 0.75f);
            at.to_scale = count == 4 ? 0.6f : 0.75f;
        }
    } else {
        const float row = static_cast<float>(k / 2);
        at = {k % 2 ? 800.0f : -160.0f, 120 + 80 * row, k % 2 ? 480.0f : 160.0f, 110 + 80 * row, 0.45f, 0.45f};
    }
    FightWinCard card;
    card.x = card.face_x = at.x;
    card.y = card.face_y = at.y;
    card.to_x = at.to_x;
    card.to_y = at.to_y;
    card.scale = at.scale;
    card.to_scale = at.to_scale;
    return card;
}

static float toward(float from, float to, float step) {
    return from < to ? std::min(to, from + step) : std::max(to, from - step);
}

// game 1's face starts through its smiles this long into the round's end, where Dolphin's did (333 to 394)
// (the original waits for the monkey's cheer, ball flag 0x200)
static constexpr int smile_step = 360;

// decomp: fight_hud_show_winners, fight_hud_win_card_main, fight_hud_kachi_zaru_main;
// decomp2: fight_hud_show_winners, fight_hud_win_card_main
static void step_win_cards(FightHud& hud, const World& world) {
    const Fight& fight = world.fight;
    if (fight.phase != FightPhase::round_end) {
        hud.cards_out = false;
        return;
    }
    std::array<int, max_players> winners{};
    const int count = round_winners(world, winners);
    if (!hud.cards_out) {
        hud.cards_out = true;
        for (int k = 0; k < count; ++k) {
            hud.cards[static_cast<std::size_t>(winners[static_cast<std::size_t>(k)])] = win_card(world, count, k);
        }
    }
    for (int k = 0; k < count; ++k) {
        const int i = winners[static_cast<std::size_t>(k)];
        FightWinCard& card = hud.cards[static_cast<std::size_t>(i)];
        card.x = toward(card.x, card.to_x, 10.666667f);
        card.y = toward(card.y, card.to_y, 10.666667f);
        card.scale += 0.15f * (card.to_scale - card.scale);
        if (fight.steps >= smile_step) {
            card.smile = std::min(1.0f, card.smile + 0.06666667f);
        }
        // the face swings about the words' place, more once it smiles
        const int t = static_cast<int>(hud.ticks << 10) + (i << 15);
        const float bounce = 0.5f + 0.5f * card.smile;
        const float x = card.x + 64 * bounce * sine(t + 0x4000);
        const float y = card.y - 64 * bounce * (std::fabs(sine(t)) - 0.5f);
        const float turn = -4096 * bounce * sine(t + 0x4000);
        card.face_x += 0.1f * (x - card.face_x);
        card.face_y += 0.1f * (y - card.face_y);
        card.face_turn += 0.1f * (turn - card.face_turn);
    }
}

// the monkey's "kachi zaru" faces, plain to its broadest grin. decomp: kachiAnims
static Bitmap winner_face(int monkey, float smile) {
    static constexpr Bitmap aiai[] = {bmp_com_icon_ape_00, bmp_com_icon_smile01, bmp_com_icon_smile02,
                                      bmp_com_icon_smile03, bmp_com_icon_smile04};
    static constexpr Bitmap meemee[] = {bmp_com_icon_gal_00, bmp_com_icon_gal_smile01, bmp_com_icon_gal_smile02,
                                        bmp_com_icon_gal_smile03, bmp_com_icon_gal_smile04};
    static constexpr Bitmap baby[] = {bmp_com_icon_kid_00, bmp_com_icon_kid_smile01, bmp_com_icon_kid_smile02};
    static constexpr Bitmap gongon[] = {bmp_com_icon_gol_00, bmp_com_icon_gol_smile01, bmp_com_icon_gol_smile02,
                                        bmp_com_icon_gol_smile03, bmp_com_icon_gol_smile04};
    static constexpr const Bitmap* frames[4] = {aiai, meemee, baby, gongon};
    static constexpr int counts[4] = {5, 5, 3, 5};
    const int m = monkey & 3;
    return frames[m][static_cast<int>(static_cast<float>(counts[m] - 1) * smile)];
}

// COM WINS or nP WINS (game 2: WIN) in the big font, in the winner's colour lightened, standing on the card's
// place; game 1's face hangs under it. decomp: fight_hud_show_winners
static void draw_winners(Canvas& canvas, const FightHud& hud, const World& world) {
    std::array<int, max_players> winners{};
    const int count = round_winners(world, winners);
    const bool two = world.fight.game == Game::two;
    for (int k = 0; k < count; ++k) {
        const int i = winners[static_cast<std::size_t>(k)];
        const FightWinCard& card = hud.cards[static_cast<std::size_t>(i)];
        const std::string who = world.fight.fighters[i].computer ? "COM" : std::to_string(i + 1) + "P";
        draw_text(canvas, big_font(world), who + (two ? " WIN" : " WINS"),
                  {.x = card.x, .y = card.y, .align = Align::centre_bottom, .scale_x = card.to_scale,
                   .scale_y = card.scale, .colour = lighter(player_colour(world, i))});
        if (!two) {
            draw_bitmap(canvas, winner_face(world.players[i].monkey, card.smile),
                        {.x = card.face_x, .y = card.face_y, .align = Align::centre_top, .scale_x = card.scale,
                         .scale_y = 0.65f * card.scale, .turn = card.face_turn * 360 / 65536});
        }
    }
}

// everyone, by rounds won
static void draw_results(Canvas& canvas, const World& world, float steps) {
    std::array<int, max_players> order{};
    const int count = fight_standings(world, order);
    const float shown = std::min(1.0f, steps / 30);
    // the table grows about the middle as one: its rows and columns keep together
    canvas.group_x = 320;
    canvas.group_y = 240;
    draw_bitmap(canvas, bmp_com_white_mask8x8, {.x = 320, .y = 240, .align = Align::centre, .scale_x = 60,
                                               .scale_y = 52, .colour = {0, 0, 0, 0.45f * shown}});
    draw_big(canvas, big_font(world), "RESULT", 320, 70, 0.8f, 0.8f * shown, {1, 1, 1, 1});
    const float gap = count > 5 ? 38 : 48;
    const float top = std::max(126.0f, 250 - gap / 2 * static_cast<float>(count));
    int place = 0;
    for (int k = 0; k < count; ++k) {
        const int i = order[static_cast<std::size_t>(k)];
        const Fighter& fighter = world.fight.fighters[i];
        if (k == 0 || fighter.wins != world.fight.fighters[order[static_cast<std::size_t>(k - 1)]].wins) {
            place = k;
        }
        const float y = top + gap * static_cast<float>(k);
        const float slide = std::max(0.0f, 1 - (steps - 10 * static_cast<float>(k)) / 20) * 640;
        const Colour colour = lighter(player_colour(world, i));
        draw_text(canvas, Font::asc_32x32, std::to_string(place + 1), {.x = 150 + slide, .y = y, .colour = colour});
        draw_bitmap(canvas, monkey_face(world.players[i].monkey, place == 0),
                    {.x = 200 + slide, .y = y - 6, .scale_x = 0.5f, .scale_y = 0.325f});
        draw_who(canvas, world, i, {.x = 270 + slide, .y = y + 16, .align = Align::left_centre, .scale_x = 1.8f,
                                    .scale_y = 1.8f});
        for (int w = 0; w < fighter.wins; ++w) {
            draw_bitmap(canvas, fgt(world, bmp_fgt_banana), {.x = 380 + slide + 26 * static_cast<float>(w), .y = y});
        }
    }
    canvas.group_x = canvas.group_y = -1;
}

// game 1's prize-giving: each fighter's KO points over their podium, and their rounds won beside.
// decomp: fight_hud_result_score_draw, fight_hud_result_win_bar_draw
void draw_fight_podiums(Canvas& canvas, const Scene& scene, FightHud& hud, const World& world) {
    static constexpr float bar_x[5] = {86, 74, 62, 56, 50};
    static constexpr float gaps[5] = {0, 16, 16, 12, 10};
    const Commend& commend = world.commend;
    if (!commend_shown(world) || world.fight.game != Game::one) {
        return;
    }
    const float width = scene.rect[2] * static_cast<float>(canvas.renderer.width);
    const float height = scene.rect[3] * static_cast<float>(canvas.renderer.height);
    const SpriteFrame frame = sprite_frame(static_cast<int>(width), static_cast<int>(height));
    const float half_up = std::tan(scene.fov_y * 3.14159265f / 360);
    const float half_across = half_up * width / height;
    const float right = 320 + width / frame.scale / 2, bottom = 240 + height / frame.scale / 2;
    const Mtx base = commend_podiums(commend);
    const float size = canvas.zoom;
    const float zoom = canvas.zoom;
    canvas.zoom = 1;
    canvas.anchor = 0;
    const int need = std::clamp<int>(world.fight_rules.wins, 1, 5);
    const float gap = gaps[need - 1];
    for (int slot = 0; slot < commend.count && slot < commend_slots; ++slot) {
        const int i = commend.player[slot];
        if (i < 0 || i >= max_players || !world.fight.fighters[i].in) {
            continue;
        }
        FightPodiumPanel& podium = hud.podiums[static_cast<std::size_t>(i)];
        const Vec3 at = transform_point(scene.camera, transform_point(base, commend_spot(commend, slot) + Vec3{0, 0, -0.25f}));
        if (-at.z < 0.2f) {
            continue;
        }
        const float px = 320 + at.x / (-at.z * half_across) * (right - 320);
        const float py = 240 - at.y / (-at.z * half_up) * (bottom - 240);
        if (std::abs(px - 320) <= 288 && std::abs(py - 240) <= 208) {
            podium.seen = true;
        }
        const float x0 = std::floor(px), y0 = std::floor(py - 4 * size);
        draw_digits(canvas, world, podium.panel.score, x0 + 40 * size, y0, size);
        draw_bitmap(canvas, fgt(world, bmp_fgt_ko), {.x = x0 + 56 * size, .y = y0 + 11 * size, .scale_x = size, .scale_y = size});
        // the rounds needed as slots on a bar, a banana in each won
        const float bx = std::floor(px + (bar_x[need - 1] - 50) * size), by = std::floor(py + (-12 - 8) * size);
        if (need > 1) {
            const float w = gap * static_cast<float>(need - 1) + (need > 2 ? 8.0f * static_cast<float>(need - 2) : 0.0f);
            draw_bitmap(canvas, fgt(world, bmp_fgt_banana_bar),
                        {.x = bx + 8 * size, .y = by, .scale_x = 0.125f * w * size, .scale_y = size});
        }
        for (int k = 0; k < need; ++k) {
            const float sx = bx + (gap + 8) * static_cast<float>(k) * size;
            draw_bitmap(canvas, fgt(world, bmp_fgt_banana_point), {.x = sx, .y = by, .scale_x = size, .scale_y = size});
            const FightHudStar& star = podium.panel.star[static_cast<std::size_t>(k)];
            if (star.scale > 0.01f) {
                Look banana = {.x = sx + 5 * size, .y = by + 5 * size, .align = Align::centre,
                               .scale_x = 0.75f * star.scale * size, .scale_y = 0.75f * star.scale * size};
                banana.turn = star.turn * 360 / 65536;
                draw_bitmap(canvas, fgt(world, bmp_fgt_banana), banana);
            }
        }
    }
    canvas.zoom = zoom;
}

void draw_fight_hud(Canvas& canvas, const FightHud& hud, const World& world, float alpha) {
    const Fight& fight = world.fight;
    const float steps = static_cast<float>(fight.steps) + alpha;
    if (fight.phase == FightPhase::results) {
        draw_results(canvas, world, steps);
        return;
    }
    draw_clock(canvas, hud, world, steps);
    draw_panels(canvas, hud, world);
    switch (fight.phase) {
    case FightPhase::intro:
        draw_round_title(canvas, world, steps);
        break;
    case FightPhase::countdown:
        draw_count_down(canvas, big_font(world), steps, fight_countdown_steps);
        break;
    case FightPhase::play:
    case FightPhase::sudden:
        draw_count_down(canvas, big_font(world), steps + static_cast<float>(fight_countdown_steps), fight_countdown_steps);
        break;
    case FightPhase::sudden_countdown:
        if (steps < 120) {
            draw_big(canvas, big_font(world), "SUDDEN", 320, 200, 0.6f, 0.6f * std::min(1.0f, steps / 15), {1, 0.5f, 0.2f, 1});
            draw_big(canvas, big_font(world), "DEATH", 320, 270, 0.6f, 0.6f * std::min(1.0f, steps / 15), {1, 0.5f, 0.2f, 1});
        } else {
            draw_count_down(canvas, big_font(world), steps - 120, 60);
        }
        break;
    case FightPhase::round_end:
        draw_winners(canvas, hud, world);
        break;
    case FightPhase::results:
        break;
    }
}
