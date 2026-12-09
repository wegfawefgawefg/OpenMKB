#include "screens/shot_hud.hpp"

#include "render/sprite_frame.hpp"
#include "screens/player_badge.hpp"
#include "screens/text.hpp"
#include "math/trig.hpp"
#include "screens/ui.hpp"
#include "world/world.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

static std::string print(const char* format, int a, int b = 0) {
    char text[32];
    std::snprintf(text, sizeof text, format, a, b);
    return text;
}

// decomp2: the players' colours (red, blue, yellow, green), then ours for 5P to 8P
static Colour player_colour(int player) {
    static const Colour colours[max_players] = {rgb(0xFF, 0, 0),    rgb(0x2C, 0x65, 0xFF), rgb(0xFB, 0xFF, 0x2C),
                                                rgb(0x2C, 0xFF, 0x57), rgb(0xFF, 0x8C, 0x1A), rgb(0xB0, 0x50, 0xFF),
                                                rgb(0x30, 0xE0, 0xE0), rgb(0xFF, 0x70, 0xC0)};
    return colours[player % max_players];
}

// a picture of bmp_gun2.tpl (bitmap group 20)
static Bitmap gun2(int index) {
    return static_cast<Bitmap>((bank_gun2 << 8) + index);
}

// decomp2: playerSprites: 0x1402's quarter of each of the first four players' sights, as u0 v0 u1 v1
static constexpr float sight_parts[4][4] = {{0, 0.5f, 0.25f, 0.75f}, {0.25f, 0.25f, 0.5f, 0.5f},
                                            {0.5f, 0.75f, 0.75f, 1}, {0.75f, 0, 1, 0.25f}};

// decomp2: sh_hud_sight_put_lt: the player's sight by its top left, `size` times the whole picture's
// size (a quarter of it shows)
static void put_sight_lt(Canvas& canvas, int player, float x, float y, float size) {
    const Picture picture = find_picture(canvas, gun2(2));
    const float* uv = sight_parts[player & 3];
    const float w = static_cast<float>(picture.width), h = static_cast<float>(picture.height);
    Look look;
    look.x = x;
    look.y = y;
    look.scale_x = size / (uv[2] - uv[0]);
    look.scale_y = size / (uv[3] - uv[1]);
    draw_bitmap_part(canvas, gun2(2), {uv[0] * w, uv[1] * h, (uv[2] - uv[0]) * w, (uv[3] - uv[1]) * h}, look);
}

// decomp2: sh_rainbow: once round in a second, red to magenta, blue, cyan, green, yellow
static Colour rainbow(float time) {
    const float t = std::fmod(time, 60.0f);
    const float in = std::fmod(t, 10.0f) / 10;
    switch (static_cast<int>(t / 10)) {
    case 0: return {1, 1 - in, 0, 1};
    case 1: return {1, 0, in, 1};
    case 2: return {1 - in, 0, 1, 1};
    case 3: return {0, in, 1, 1};
    case 4: return {0, 1, 1 - in, 1};
    default: return {in, 1, 0, 1};
    }
}

static constexpr float panel_width = 150, panel_height = 46;

// decomp2: sh_hud_score's corners: 1P top left, 2P top right, 3P and 4P under them; ours, 5P to 8P
// between them
static void panel_place(int slot, float& x, float& y) {
    static constexpr float xs[4] = {6, 484, 164, 326};
    x = xs[slot < 4 ? slot % 2 : 2 + slot % 2];
    y = slot % 4 < 2 ? 12 : 480 - 12 - panel_height;
}

static void draw_panel(Canvas& canvas, const World& world, int player, int slot, int shown) {
    const Gunner& s = world.shot.gunners[static_cast<std::size_t>(player)];
    float x, y;
    panel_place(slot, x, y);
    // game 2 sets no pivots here: its wide screen stretches the HUD, each panel where its middle goes
    canvas.anchor = pivot_anchor(x + panel_width / 2);
    draw_wood(canvas, x, y, panel_width, panel_height, 0.85f);
    Look badge;
    badge.x = x + 6;
    badge.y = y + 6;
    draw_player_badge(canvas, BadgeFamily::big, player, world.players[static_cast<std::size_t>(player)].ball_colour, badge);
    draw_words_fit(canvas, print("%07d", std::clamp(shown, 0, s.score)), x + panel_width - 6, y + 13, Align::right_centre, ui_dull, 0.85f,
                   panel_width - 48);
    if (s.gun == 5 && s.lives > 0) {
        // decomp2: sh_hud_charge: no bullets: hammer A till the bar is down
        draw_words_fit(canvas, "{accept}{accept}{accept}!", x + 8, y + 34, Align::left_centre, ui_bright, 0.6f, 56);
        draw_fill(canvas, x + 66, y + 29, 50, 8, {0.2f, 0.2f, 0.2f, 0.8f});
        draw_fill(canvas, x + 66, y + 29, 50 * static_cast<float>(s.charge_bar) / (shot_charge * 100), 8, ui_bright);
        canvas.anchor = 0;
        return;
    }
    // bullets in the gun, then the spare
    for (int i = 0; i < shot_gun_size; ++i) {
        draw_fill(canvas, x + 8 + static_cast<float>(i) * 9, y + 28, 6, 12,
                  i < s.bullets ? Colour{1, 0.85f, 0.3f, 1} : Colour{0.2f, 0.15f, 0.1f, 0.8f});
    }
    draw_words(canvas, print("%03d", s.spare), x + panel_width - 6, y + 34, Align::right_centre, ui_dull, 0.75f);
    // decomp2: sh_hud_life: the lives as hearts left of the spare count
    for (int i = 0; i < shot_lives; ++i) {
        draw_fill(canvas, x + 66 + static_cast<float>(i) * 9, y + 29, 7, 7,
                  i < s.lives ? Colour{1, 0.3f, 0.35f, 1} : Colour{0.2f, 0.1f, 0.1f, 0.6f});
    }
    if (s.double_steps > 0) {
        draw_words(canvas, "x2", x + 66 + 5 * 9 + 2, y + 32, Align::left_centre, ui_bright, 0.6f);
    }
    canvas.anchor = 0;
}

// decomp2: the sight on the screen: x = 320 + siteX, y = 240 - siteY; a ring in the player's colour
static void draw_sight(Canvas& canvas, const World& world, int player) {
    const Gunner& s = world.shot.gunners[static_cast<std::size_t>(player)];
    const float x = 320 + s.site_x, y = 240 - s.site_y;
    Colour colour = player_colour(player);
    if (s.lives == 0 || s.gun == 5) {
        return; // decomp2: no sight without lives or bullets, only the bar to hammer
    }
    if (s.hurt_steps > 0 && (world.tick / 4) % 2 == 0) {
        colour = {1, 1, 1, 1};
    }
    // the ring as four arms and a dot
    const float r = 16 * s.sight_size, arm = 10 * s.sight_size;
    draw_fill(canvas, x - r, y - 1.5f, arm, 3, colour);
    draw_fill(canvas, x + r - arm, y - 1.5f, arm, 3, colour);
    draw_fill(canvas, x - 1.5f, y - r, 3, arm, colour);
    draw_fill(canvas, x - 1.5f, y + r - arm, 3, arm, colour);
    draw_fill(canvas, x - 1.5f, y - 1.5f, 3, 3, {1, 1, 1, colour.a});
    Look badge;
    badge.x = x + 10;
    badge.y = y - 22;
    badge.scale_x = badge.scale_y = 0.7f;
    draw_player_badge(canvas, BadgeFamily::big, player, world.players[static_cast<std::size_t>(player)].ball_colour, badge);
    // decomp2: sh_hud_reload, sh_hud_charge
    if (s.gun == 4 && (world.tick / 8) % 2 == 0) {
        draw_words(canvas, "RELOAD", x, y + 26, Align::centre, colour, 0.7f);
    } else if (s.bullets == 0) {
        draw_words(canvas, "{cancel} RELOAD", x, y + 26, Align::centre, colour, 0.7f);
    }
}

// decomp2: sh_boss_draw_shots: the sight of the player a boss's shot flies at, on it, at least 32 pixels
static void draw_boss_marks(Canvas& canvas, const World& world) {
    for (const BossShot& shot : world.shot.boss.shots) {
        float x, y;
        if (!shot.on || shot.kind != 0 || !shot_on_screen(shot.pos, x, y)) {
            continue;
        }
        const Colour colour = player_colour(shot.player);
        const float r = std::max(16.0f, shot.radius / -shot.pos.z * shot_focal);
        const float arm = 0.6f * r;
        draw_fill(canvas, x - r, y - 1, arm, 2, colour);
        draw_fill(canvas, x + r - arm, y - 1, arm, 2, colour);
        draw_fill(canvas, x - 1, y - r, 2, arm, colour);
        draw_fill(canvas, x - 1, y + r - arm, 2, arm, colour);
    }
}

// decomp2: sh_hud_warning: WARNING flies together from six sides at 174 seconds, then flashes till the boss
static void draw_warning(Canvas& canvas, const MonkeyShot& shot) {
    if (shot.phase != ShotPhase::shoot || shot.ride < 174 * 60 || shot.ride >= shot_ride_steps) {
        return;
    }
    const float late = 175.5f * 60 - static_cast<float>(shot.ride);
    if (late > 0) {
        const float n = 500 * late / 60;
        for (int i = 0; i < 6; ++i) {
            const int angle = i == 0 ? 0 : i == 1 ? 0x8000 : i == 2 ? 0x2AAA : i == 3 ? 0x5554 : i == 4 ? -0x2AAA : -0x5554;
            const float x = 320 + n * sine(angle + 0x4000), y = 240 - n * sine(angle);
            draw_words(canvas, "WARNING", x, y, Align::centre, {1, 0.15f, 0.1f, 0.5f}, 2.5f);
        }
        return;
    }
    const float level = sine(to_int(32768.0f * static_cast<float>(shot.ride % 40) / 40.0f));
    draw_words(canvas, "WARNING", 320, 240, Align::centre, {1, 0.15f + 0.85f * level, 0.1f + 0.9f * level, 1}, 2.5f);
}

// decomp2: sh_hud_goal's STAGE CLEAR, then the results: everyone by score
// font 3 with a black copy 2 down and right. decomp2: sh_put_title
static void put_title(Canvas& canvas, std::string_view text, float x, float y, float wide, float high) {
    Look look;
    look.scale_x = wide;
    look.scale_y = high;
    look.x = x + 2;
    look.y = y + 2;
    look.colour = {0, 0, 0, 1};
    draw_text(canvas, Font::text2, text, look);
    look.x = x;
    look.y = y;
    look.colour = {1, 1, 1, 1};
    draw_text(canvas, Font::text2, text, look);
}

// a column of lines per player: their names left of the first, each line's best in yellow, the best
// total in the rainbow. decomp2: sh_draw_result, sh_draw_result_player, sh_result_find_best
static void draw_results(Canvas& canvas, const World& world) {
    struct Line {
        const char* text;
        Colour colour;
        float wide;
    };
    static const Line lines[8] = {
        {"SHOT(S)", rgb(0xA0, 0xA0, 0xFF), 1},          {"HIT(S)", rgb(0xA0, 0xA0, 0xFF), 1},
        {"ACCURACY RATE", rgb(0xA0, 0xA0, 0xFF), 0.7f}, {"MAX COMBO", rgb(0xA0, 0xA0, 0xFF), 1},
        {"ENEMY POINT(S)", rgb(0xA0, 0xFF, 0xA0), 0.7f}, {"BOSS POINT(S)", rgb(0xA0, 0xFF, 0xA0), 0.7f},
        {"COMBO POINT(S)", rgb(0xA0, 0xFF, 0xA0), 0.7f}, {"TOTAL POINT(S)", rgb(0xFF, 0xA0, 0xA0), 0.7f},
    };
    // x, and the first column's right edge from x, by the number of players
    static constexpr float place_x[4] = {184, 158, 128, 72}, first_column[4] = {301, 261, 261, 261};
    static constexpr float top = 220, line_height = 16 * 1.5f, wide_number = 99999;
    static constexpr const char* levels[shot_courses] = {"-BEGINNER STAGE-", "-ADVANCED STAGE-", "-EXPERT STAGE-"};
    static constexpr float level_x[shot_courses] = {347, 345, 350};
    const MonkeyShot& shot = world.shot;
    std::array<int, max_players> who{};
    int count = 0;
    for (int i = 0; i < max_players; ++i) {
        if (shot.gunners[static_cast<std::size_t>(i)].in) {
            who[static_cast<std::size_t>(count++)] = i;
        }
    }
    if (count == 0) {
        return;
    }
    const int course = std::clamp(static_cast<int>(shot.course), 0, shot_courses - 1);
    Look banner; // decomp2: sh_draw_result's 0x1403, 20 times as wide, behind the words
    banner.x = 320;
    banner.y = 32;
    banner.align = Align::centre_top;
    banner.scale_x = 20;
    draw_bitmap(canvas, gun2(3), banner);
    put_title(canvas, "MONKEY SHOT", 80, 45, 1, 1);
    put_title(canvas, levels[course], level_x[course], 53, 0.7f, 0.6f);
    // each line's values; the boss's and the combos' points are never added to in the original
    const auto value = [&](int line, const Gunner& g) {
        switch (line) {
        case 0: return static_cast<int>(g.shots);
        case 1: return static_cast<int>(g.hits);
        case 2: return g.shots > 0 ? g.hits * 100 / g.shots : 0;
        case 3: return static_cast<int>(g.best_combo);
        case 4: return static_cast<int>(g.score);
        case 7: return static_cast<int>(g.score);
        default: return 0;
        }
    };
    std::array<int, 8> best{};
    for (int line = 0; line < 8; ++line) {
        for (int n = 0; n < count; ++n) {
            best[static_cast<std::size_t>(line)] = std::max(best[static_cast<std::size_t>(line)],
                                                            value(line, shot.gunners[static_cast<std::size_t>(who[static_cast<std::size_t>(n)])]));
        }
    }
    // past four players (ours) the columns narrow to fit
    const int layout = std::min(count, 4) - 1;
    const float x = place_x[layout];
    const float spacing = count <= 4 ? 90 : 440.0f / static_cast<float>(count);
    const float size = count <= 4 ? 1 : spacing / 90;
    const float first = count <= 4 ? first_column[layout] : 128 + spacing;
    for (int line = 0; line < 8; ++line) {
        Look look;
        look.x = x - 34;
        look.y = top + line_height * static_cast<float>(line);
        look.scale_x = lines[line].wide;
        look.colour = lines[line].colour;
        draw_text(canvas, Font::asc2_16x16, lines[line].text, look);
    }
    const float t = static_cast<float>(world.tick) + canvas.part;
    for (int n = 0; n < count; ++n) {
        const int index = who[static_cast<std::size_t>(n)];
        const Gunner& g = shot.gunners[static_cast<std::size_t>(index)];
        const float right = x + first + spacing * static_cast<float>(n);
        if (count <= 4 && index < 4) {
            // decomp2: sh_draw_result: the sight's top left 200 (1P) or 160 right of the place's x, plus 45
            put_sight_lt(canvas, index, (count == 1 ? 200 : 160) + 45 + x + 90 * static_cast<float>(n), 185, 0.3f);
        } else { // ours: 5P to 8P have no sight of their own
            Look badge;
            badge.x = right - 45 * size;
            badge.y = 185;
            badge.align = Align::centre;
            badge.scale_x = badge.scale_y = size;
            draw_player_badge(canvas, BadgeFamily::big, index, world.players[static_cast<std::size_t>(index)].ball_colour, badge);
        }
        for (int line = 0; line < 8; ++line) {
            const int v = value(line, g);
            Look look;
            look.x = right;
            look.y = 8 + top + line_height * static_cast<float>(line);
            look.align = Align::right_top;
            look.scale_x = (line >= 4 && v > wide_number ? 0.8f : 1) * size;
            look.scale_y = size;
            const bool top_one = count > 1 && v == best[static_cast<std::size_t>(line)];
            look.colour = top_one && line < 7 ? rgb(0xFA, 0xF5, 0x32) : Colour{1, 1, 1, 1};
            if (top_one && line == 7) { // decomp2: sh_rainbow, less 0x40 a channel, added
                const Colour hue = rainbow(t);
                static constexpr float less = 0x40 / 255.0f;
                look.add = {std::max(hue.r - less, 0.0f), std::max(hue.g - less, 0.0f), std::max(hue.b - less, 0.0f), 0};
            }
            draw_text(canvas, Font::asc2_16x16, line == 2 ? print("%6d%%", v) : print("%7d", v), look);
        }
    }
}

// font 3 in a black border: four black copies a pixel off on the diagonals, then the letters
static void draw_bordered2(Canvas& canvas, std::string_view text, float x, float y, float size, Colour colour) {
    static constexpr float off_x[4] = {1, 1, -1, -1}, off_y[4] = {-1, 1, 1, -1};
    Look look;
    look.align = Align::centre;
    look.scale_x = look.scale_y = size;
    look.colour = {0, 0, 0, colour.a};
    for (int i = 0; i < 4; ++i) {
        look.x = x + size * off_x[i];
        look.y = y + size * off_y[i];
        draw_text(canvas, Font::text2, text, look);
    }
    look.x = x;
    look.y = y;
    look.colour = colour;
    draw_text(canvas, Font::text2, text, look);
}

// the course's level and name over the fly-in's first 5 s: a second fading in, 3 s, a second fading out.
// decomp2: sh_hud_title
static void draw_title(Canvas& canvas, const MonkeyShot& shot) {
    static constexpr const char* levels[shot_courses] = {"-Beginner Stage-", "-Advanced Stage-", "-Expert Stage-"};
    static const Colour name_colours[shot_courses] = {rgb(0x00, 0xFF, 0x80), rgb(0x30, 0xA0, 0xFF),
                                                      rgb(0xFF, 0x00, 0x80)};
    const int course = std::clamp(static_cast<int>(shot.course), 0, shot_courses - 1);
    const float left = std::max(static_cast<float>(shot.phase_steps) - canvas.part, 0.0f);
    if (left <= 600) {
        return;
    }
    const float alpha = std::clamp(std::min(static_cast<float>(shot_intro_steps) - left, left - 600) / 60, 0.0f, 1.0f);
    draw_bordered2(canvas, levels[course], 320, 100, 1, rgb(0xFF, 0x80, 0x00, alpha));
    Colour name = name_colours[course];
    name.a = alpha;
    draw_bordered2(canvas, shot_course_name(course), 320, 320, 2, name);
}

// decomp2: sh_state_perf's fade out (0x101) over the skip's quarter second, START's fade in after it
static void draw_skip_fade(Canvas& canvas, const MonkeyShot& shot) {
    float amount = 0;
    if (shot.skip > 0) {
        amount = (static_cast<float>(shot_skip_steps - shot.skip) + canvas.part) / shot_skip_steps;
    } else if (shot.skipped && shot.phase == ShotPhase::ready) {
        amount = 1 - (static_cast<float>(shot_ready_steps - shot.phase_steps) + canvas.part) / shot_skip_steps;
    }
    amount = std::clamp(amount, 0.0f, 1.0f);
    if (amount <= 0) {
        return;
    }
    const float zoom = canvas.zoom;
    canvas.zoom = 1;
    draw_fill(canvas, 0, 0, 640, 480, {0, 0, 0, amount});
    canvas.frame.sprites.back().stretch = true;
    canvas.zoom = zoom;
}

void draw_shot_hud(Canvas& canvas, const World& world, int player, float alpha,
                   const std::array<int, max_players>& shown) {
    (void)player;
    (void)alpha;
    const MonkeyShot& shot = world.shot;
    if (shot.started == 0) {
        return;
    }
    canvas.zoom_about = Zoom::centre;
    canvas.anchor = 0;
    if (shot.phase == ShotPhase::result || shot.phase == ShotPhase::result2) {
        draw_results(canvas, world); // decomp2: sh_draw_result, through RESULT and RESULT2
        return;
    }
    if (shot.phase == ShotPhase::intro) {
        draw_title(canvas, shot);
    } else if (shot.phase == ShotPhase::ready && shot.phase_steps <= 180) {
        // decomp2: sh_state_start: READY at 3 s for 2 s, GO for the last second
        draw_words(canvas, shot.phase_steps > 60 ? "READY" : "GO!", 320, 240, Align::centre, ui_bright, 2.5f);
    } else if (shot.phase == ShotPhase::end) {
        draw_words(canvas, "STAGE CLEAR", 320, 240, Align::centre, ui_bright, 2.5f);
    } else if (shot.phase == ShotPhase::lose) {
        draw_words(canvas, "GAME OVER", 320, 240, Align::centre, ui_bright, 2.5f);
    } else if (shot.stop_steps > 0) {
        draw_words(canvas, print("STOP %d", (shot.stop_steps + 59) / 60), 320, 120, Align::centre, ui_bright, 1.4f);
    }
    draw_warning(canvas, shot);
    canvas.zoom_about = Zoom::corners;
    if (shot.phase == ShotPhase::boss) {
        canvas.zoom_about = Zoom::own;
        draw_boss_marks(canvas, world);
    }
    if (shot.phase == ShotPhase::shoot || shot.phase == ShotPhase::boss) {
        canvas.zoom_about = Zoom::own;
        // decomp2: the sights' order turns each second, so nobody is always on top
        for (int n = 0; n < max_players; ++n) {
            const int i = (n + static_cast<int>(world.tick / 60)) % max_players;
            if (shot.gunners[static_cast<std::size_t>(i)].in) {
                draw_sight(canvas, world, i);
            }
        }
    }
    // the corners over the sights: a sight at the edge goes under them
    canvas.zoom_about = Zoom::corners;
    int slot = 0;
    for (int i = 0; i < max_players; ++i) {
        if (shot.gunners[static_cast<std::size_t>(i)].in) {
            draw_panel(canvas, world, i, slot++, shown[static_cast<std::size_t>(i)]);
        }
    }
    draw_skip_fade(canvas, shot);
}
