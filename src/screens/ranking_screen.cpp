// Game 1's ranking screen. decomp: ranking_screen.c (update_ranking_screen, draw_ranking_screen,
// draw_title_bar, draw_ranking_floor_num).
#include "screens/ranking_screen.hpp"
#include "math/trig.hpp"
#include "screens/text.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

// decomp: difficultyBarColors, difficultyBarColorsLight
static constexpr float bar_colours[4][3] = {{0, 171, 40}, {0, 86, 228}, {255, 163, 36}, {228, 13, 14}};
static constexpr float line_colours[4][3] = {{179, 230, 191}, {179, 205, 247}, {255, 228, 190}, {247, 183, 183}};
// decomp: difficultyTitleChars: the word's row in rnk_obiword and its width
static constexpr int title_widths[4] = {0xEE, 0xF6, 0xCC, 0xD1};
// decomp: s_rankingBallBmpIds, letterBallPos
static constexpr Bitmap ball_bitmaps[7] = {bmp_rnk_ball_r, bmp_rnk_ball_a, bmp_rnk_ball_n, bmp_rnk_ball_k,
                                           bmp_rnk_ball_i, bmp_rnk_ball_n, bmp_rnk_ball_g};
static constexpr float ball_x[7] = {150, 207, 263, 319, 376, 433, 490};
static constexpr float ball_rest[7] = {64, 76, 64, 78, 64, 76, 64};
static constexpr float row_slide = 21.333333333333332f;
static constexpr float row_gone = -562;

static int next_random(RankingScreen& screen) {
    screen.seed = screen.seed * 1103515245u + 12345u;
    return static_cast<int>(screen.seed >> 16 & 0x7FFF);
}

static float toward(float at, float to, float by) {
    return at > to ? std::max(at - by, to) : std::min(at + by, to);
}

void reset_ranking(RankingScreen& screen) {
    screen.open = false;
    screen.state = 0;
    screen.balls = false;
    screen.fade = screen.fade_to = 0;
    screen.wipe = screen.wipe_to = 0;
}

void open_ranking(RankingScreen& screen, int difficulty, bool attract) {
    const bool fresh = !screen.open;
    screen.open = true;
    screen.state = 1;
    screen.difficulty = std::clamp(difficulty, 0, 3);
    for (int c = 0; c < 3; ++c) {
        screen.bar_to[c] = bar_colours[screen.difficulty][c];
        screen.line_to[c] = line_colours[screen.difficulty][c];
    }
    screen.attract = attract;
    screen.lift = attract ? 32.0f : 0.0f;
    const int table = std::clamp(difficulty, 0, 2);
    for (int i = 0; i < 5; ++i) {
        RankingRow& row = screen.rows[static_cast<std::size_t>(i)];
        row.wait = i * 12;
        if (fresh) {
            row = {640, 640, i * 12, table, -1};
        } else if (row.table >= 0) {
            row.next = table;
        } else {
            row.table = table;
        }
    }
}

// decomp: ranking_screen_slide_out
static void slide_out(RankingScreen& screen) {
    int wait = 0;
    for (RankingRow& row : screen.rows) {
        row.to = row_gone;
        row.next = -1;
        if (row.x == 0 && row.wait == 0) {
            row.wait = wait;
        }
        wait += 12;
    }
}

void close_ranking(RankingScreen& screen, bool now) {
    if (!screen.open) {
        return;
    }
    if (now) {
        screen.open = false;
    } else {
        screen.state = 8;
    }
}

// decomp: ranking_screen_entries_settled
static bool rows_settled(const RankingScreen& screen) {
    for (const RankingRow& row : screen.rows) {
        if (row.table >= 0 && row.to != row.x && row.wait <= 0) {
            return false;
        }
    }
    return true;
}

static void step_state(RankingScreen& screen) {
    switch (screen.state) {
    case 1:
        if (screen.wipe == 0) {
            if (screen.attract) {
                screen.state = 3;
            } else {
                screen.state = 2;
                screen.wait = 90;
            }
            std::fill(std::begin(screen.bar), std::end(screen.bar), 512.0f); // a white flash
        } else {
            screen.state = 3;
        }
        screen.wipe_to = 640;
        break;
    case 2:
        if (--screen.wait < 0) {
            screen.state = 3;
        }
        break;
    case 3:
        if (screen.balls) {
            screen.state = 5;
        } else {
            screen.state = 4;
            screen.wait = 0;
            screen.balls = true;
            for (RankingBall& ball : screen.letters) {
                ball.turn = next_random(screen) & 0x7FFF;
                ball.spin = (next_random(screen) & 0x3FFF) - 0x1FFF;
                ball.y = -32.0f - 128.0f * static_cast<float>(next_random(screen)) / 32767.0f;
                ball.fall = 16.0f * static_cast<float>(next_random(screen)) / 32767.0f;
            }
        }
        screen.fade_to = 1;
        break;
    case 4:
        if (--screen.wait < 0) {
            screen.state = 5;
        }
        break;
    case 5:
        screen.state = 7;
        for (int i = 0; i < 5; ++i) {
            RankingRow& row = screen.rows[static_cast<std::size_t>(i)];
            if (row.x == 640) {
                row.wait = i * 12;
                row.to = 0;
            }
        }
        break;
    case 8:
        screen.state = 0;
        screen.wipe_to = 0;
        screen.fade_to = 0;
        slide_out(screen);
        break;
    default:
        break;
    }
}

// the letters bounce, each settling upright. decomp: update_ranking_screen's unk1C part
static void step_ball(RankingBall& ball, float rest) {
    ball.fall += 0.512f;
    ball.y += ball.fall;
    ball.spin -= ball.spin >> 5;
    ball.turn = static_cast<std::int16_t>(ball.turn + ball.spin);
    if (ball.y <= rest) {
        return;
    }
    ball.y = rest;
    if (ball.fall > 0) {
        ball.fall *= static_cast<float>(-0.15 * (3.0 - sine(ball.turn + 0x4000)));
    }
    if (ball.turn > -16 && ball.turn < 16) {
        ball.turn += ball.turn < 0 ? 1 : ball.turn > 0 ? -1 : 0;
    } else {
        ball.turn -= ball.turn >> 4;
    }
    ball.spin >>= 2;
    ball.spin -= ball.turn >> 4;
}

void step_ranking(RankingScreen& screen) {
    if (!screen.open) {
        return;
    }
    step_state(screen);
    if (screen.balls) {
        for (int i = 0; i < 7; ++i) {
            step_ball(screen.letters[static_cast<std::size_t>(i)], ball_rest[i]);
        }
    }
    screen.fade = toward(screen.fade, screen.fade_to, 1.0f / 30);
    for (RankingRow& row : screen.rows) {
        if (row.table < 0) {
            continue;
        }
        if (row.wait > 0) {
            row.wait -= 1;
            continue;
        }
        if (row.next >= 0) {
            row.to = row_gone;
        }
        row.x = toward(row.x, row.to, row_slide);
        if (row.x == row_gone) {
            row = {640, 0, 0, row.next, -1};
        }
    }
    screen.wipe = static_cast<int>(toward(static_cast<float>(screen.wipe), static_cast<float>(screen.wipe_to), 0x15));
    for (int c = 0; c < 3; ++c) {
        screen.bar[c] += (screen.bar_to[c] - screen.bar[c]) * 0.045f;
        screen.line[c] += (screen.line_to[c] - screen.line[c]) * 0.045f;
    }
    if (screen.wipe == 0 && screen.fade_to == screen.fade && rows_settled(screen)) {
        reset_ranking(screen);
    }
}

static void put(Canvas& canvas, Font font, std::string_view text, float x, float y, float fade = 1,
                Colour add = {0, 0, 0, 0}) {
    Look look;
    look.x = x;
    look.y = y;
    look.colour.a = fade;
    look.add = add;
    draw_text(canvas, font, text, look);
}

// decomp: draw_ranking_floor_num; Master's icon flashes, each row a little after the one above
static void put_floor(Canvas& canvas, float x, float y, int place, const NameTableRow& row, int anim) {
    char text[8];
    std::snprintf(text, sizeof text, "%d", row.floor);
    const float len = static_cast<float>(std::strlen(text));
    if (row.extra == 0) {
        if (row.floor == 0xFF) {
            put(canvas, Font::num_26x31, "--", x + 302, y);
            return;
        }
        put(canvas, Font::num_26x31, text, x + 328 - len * 13, y);
        return;
    }
    Look icon;
    icon.x = x + 328 - (row.extra == 1 ? 29 : 47);
    icon.y = y;
    if (row.extra == 1) {
        draw_bitmap(canvas, bmp_rnk_ex_icon, icon);
        put(canvas, Font::num_26x31, text, icon.x + 32, y);
        return;
    }
    const float flash = static_cast<float>(384.0 * (sine(static_cast<std::int16_t>((anim << 10) + place)) - 0.5));
    float text_fade = 1;
    if (flash > 0) {
        text_fade = flash < 128 ? 1 - flash / 128 : 0;
        const auto part = [&](int less) { return std::clamp(static_cast<int>(flash) - less, 0, 255) / 255.0f; };
        icon.add = {part(0), part(24), part(64), 0};
    }
    draw_bitmap(canvas, bmp_rnk_ex2_icon, icon);
    put(canvas, Font::num_26x31, text, x + 328 - len * 13, y, text_fade);
}

float ranking_slide(const Canvas& canvas, float x) {
    return x * std::max(screen_spread(canvas) / 320, 1.0f);
}

void draw_ranking_row(Canvas& canvas, float x, float y, int place, const NameTableRow& row, int anim) {
    put(canvas, Font::rank_places, std::string(1, static_cast<char>('1' + place)), x + 65, y);
    put(canvas, Font::asc_30x31, std::string_view(row.name, strnlen(row.name, 3)), x + 172, y);
    put_floor(canvas, x, y, place, row, anim);
    char digits[16];
    std::snprintf(digits, sizeof digits, "%07d", std::clamp(row.score, 0, 9999999));
    put(canvas, Font::num_26x31, digits, x + 396, y);
    Look line;
    line.x = x + 39;
    line.y = y + 32;
    draw_bitmap_part(canvas, bmp_rnk_lines, {0, 250, 256, 6}, line);
    line.x += 256;
    draw_bitmap_part(canvas, bmp_rnk_lines, {0, 238, 50, 6}, line);
    line.x += 50;
    draw_bitmap_part(canvas, bmp_rnk_lines, {0, 244, 256, 6}, line);
}

void draw_ranking_heads(Canvas& canvas, float x, float y, float fade) {
    put(canvas, Font::rank_words, "0", x + 65, y, fade);
    put(canvas, Font::rank_words, "1", x + 180, y, fade);
    put(canvas, Font::rank_words, "2", x + 289, y, fade);
    put(canvas, Font::rank_words, "3", x + 460, y, fade);
}

// decomp: draw_title_bar: from the colour at the left to (0.8r, 0.7g, 0.6b) at the right, in strips
static void draw_title_bar(Canvas& canvas, float x1, float y1, float x2, float y2, const float* colour) {
    static constexpr int strips = 32;
    if (x2 <= x1) {
        return;
    }
    const float width = (x2 - x1) / strips;
    for (int i = 0; i < strips; ++i) {
        const float t = (static_cast<float>(i) + 0.5f) / strips;
        const auto mix = [&](int c, float right) {
            const float left = std::min(colour[c], 255.0f);
            return (left + (std::min(colour[c] * right, 255.0f) - left) * t) / 255.0f;
        };
        Sprite& strip = canvas.frame.sprites.emplace_back();
        strip.x = x1 + width * static_cast<float>(i);
        strip.y = y1;
        strip.width = width + 0.5f; // no seams
        strip.height = y2 - y1;
        strip.colour = {mix(0, 0.8f), mix(1, 0.7f), mix(2, 0.6f), 1};
        strip.stretch = true;
    }
}

void draw_ranking(Canvas& canvas, const RankingScreen& last, const RankingScreen& now, float alpha,
                  const RankingTables& tables) {
    if (!now.open && !last.open) {
        return;
    }
    const auto mix = [&](float a, float b) { return a + (b - a) * alpha; };
    const float lift = now.lift;
    const float fade = mix(last.fade, now.fade);

    // the lines behind RANKING, then RANK NAME FLOOR SCORE
    Look lines;
    lines.y = 60 + lift;
    lines.colour.a = fade;
    lines.x = 26;
    draw_bitmap_part(canvas, bmp_rnk_lines, {0, 67, 256, 67}, lines);
    lines.x = 282;
    draw_bitmap_part(canvas, bmp_rnk_lines, {0, 134, 76, 67}, lines);
    lines.x = 358;
    draw_bitmap_part(canvas, bmp_rnk_lines, {0, 0, 256, 67}, lines);
    draw_ranking_heads(canvas, 0, 136 + lift, fade);

    // the rows, each sliding by itself
    const int anim = static_cast<int>(canvas.tick);
    for (int i = 0; i < 5; ++i) {
        const RankingRow& a = last.rows[static_cast<std::size_t>(i)];
        const RankingRow& b = now.rows[static_cast<std::size_t>(i)];
        if (b.table < 0 || b.table > 2) {
            continue;
        }
        const float x = std::abs(b.x - a.x) > 100 || a.table != b.table ? b.x : mix(a.x, b.x);
        draw_ranking_row(canvas, std::floor(ranking_slide(canvas, x)), 160 + 46 * static_cast<float>(i) + lift, i,
                         tables[static_cast<std::size_t>(b.table)][static_cast<std::size_t>(i)], anim);
    }

    // the letter balls over them
    if (now.balls) {
        for (int i = 0; i < 7; ++i) {
            const RankingBall& a = last.letters[static_cast<std::size_t>(i)];
            const RankingBall& b = now.letters[static_cast<std::size_t>(i)];
            Look ball;
            ball.x = ball_x[i];
            ball.y = std::floor((last.balls ? mix(a.y, b.y) : b.y) + lift);
            ball.align = Align::centre;
            const float turn = last.balls ? mix(static_cast<float>(a.turn),
                                                static_cast<float>(a.turn + static_cast<std::int16_t>(b.turn - a.turn)))
                                          : static_cast<float>(b.turn);
            ball.turn = turn * 360.0f / 65536.0f;
            ball.colour.a = fade;
            draw_bitmap(canvas, ball_bitmaps[i], ball);
        }
    }

    // the title bars wiping across, top from the right, bottom from the left
    const float wipe = mix(static_cast<float>(last.wipe), static_cast<float>(now.wipe));
    float bar[3], line[3];
    for (int c = 0; c < 3; ++c) {
        bar[c] = mix(last.bar[c], now.bar[c]);
        line[c] = mix(last.line[c], now.line[c]);
    }
    draw_title_bar(canvas, 0, 448, wipe, 480, bar);
    draw_title_bar(canvas, 640 - wipe, 0, 640, 32, bar);
    draw_title_bar(canvas, 0, 448, wipe, 450, line);
    draw_title_bar(canvas, 640 - wipe, 30, 640, 32, line);

    // and the difficulty's word riding on them
    const int d = now.difficulty;
    const Part word = {0, 18.0f * static_cast<float>(d) + 0.5f, 246, 17};
    Look top;
    top.x = 664 - wipe;
    top.y = 7;
    draw_bitmap_part(canvas, bmp_rnk_obiword, word, top);
    Look bottom;
    bottom.x = -24 - static_cast<float>(title_widths[d]) + wipe;
    bottom.y = 455;
    draw_bitmap_part(canvas, bmp_rnk_obiword, word, bottom);
}
