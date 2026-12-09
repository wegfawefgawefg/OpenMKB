// Game 2's ranking screen. decomp2: ranking_screen.c (fn_1_CEDC0 its step, fn_1_CF730 its draw,
// fn_1_D0160 the heads, fn_1_D02B8 the floor column)
#include "screens/ranking_screen2.hpp"

#include "math/trig.hpp"
#include "screens/text.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>

static constexpr float row_slide = 21.333333333333332f;
static constexpr float row_gone = -562;
static constexpr float row_waiting = 740;

static constexpr Bitmap rnk2(int index) {
    return static_cast<Bitmap>((bank_rnk2 << 8) + index);
}
static constexpr Bitmap com2(int index) {
    return static_cast<Bitmap>((bank_com2 << 8) + index);
}

// decomp2: difficultyBannerBmps: the bar in the difficulty's colour
static constexpr int banner_bitmaps[4] = {0x2B, 0x2A, 0x2C, 0x2D};
// decomp2: apeIconFrames*: each monkey's face, then its other face
static constexpr int face_frames[4][4] = {
    {0x0F, 0x48, 0x48, 0x48}, {0x20, 0x31, 0x31, 0x31}, {0x33, 0x41, 0x41, 0x41}, {0x03, 0x5D, 0x5D, 0x5D}};

Ranking2Tables default_ranking2_tables() {
    static constexpr const char* names[5] = {" AIAI ", "MEEMEE", " BABY ", "GONGON", "BANANA"};
    static constexpr int monkeys[5] = {0, 1, 2, 3, 0};
    Ranking2Tables tables{};
    for (auto& table : tables) {
        for (std::size_t i = 0; i < 5; ++i) {
            std::snprintf(table[i].name, sizeof table[i].name, "%s", names[i]);
            table[i].monkey = monkeys[i];
            table[i].score = 50000 - 10000 * static_cast<int>(i);
        }
    }
    return tables;
}

static float toward(float at, float to, float by) {
    return at > to ? std::max(at - by, to) : std::min(at + by, to);
}

void reset_ranking2(RankingScreen2& screen) {
    screen.open = false;
    screen.state = 0;
    screen.letters = false;
    screen.fade = screen.fade_to = 0;
    screen.wipe = screen.wipe_to = 0;
}

void open_ranking2(RankingScreen2& screen, int difficulty, bool attract) {
    const bool first = !screen.open;
    screen.open = true;
    screen.state = 1;
    screen.difficulty = std::clamp(difficulty, 0, 3);
    screen.attract = attract;
    int wait = 0;
    for (Ranking2Entry& row : screen.rows) {
        row.wait = wait;
        wait += 12;
        if (first) {
            row.table = screen.difficulty;
            row.next = -1;
            row.x = row.to = row_waiting;
        } else if (row.table >= 0) {
            row.next = screen.difficulty;
        } else {
            row.table = screen.difficulty;
        }
    }
}

void slide_out_ranking2(RankingScreen2& screen) {
    int wait = 0;
    for (Ranking2Entry& row : screen.rows) {
        row.to = row_gone;
        row.next = -1;
        if (row.x == 0 && row.wait == 0) {
            row.wait = wait;
        }
        wait += 12;
    }
}

void close_ranking2(RankingScreen2& screen, bool now) {
    if (!screen.open) {
        return;
    }
    if (now) {
        screen.open = false;
    } else {
        screen.state = 8;
    }
}

// decomp2: ranking_screen_entries_settled
static bool rows_settled(const RankingScreen2& screen) {
    for (const Ranking2Entry& row : screen.rows) {
        if (row.table >= 0 && row.to != row.x && row.wait <= 0) {
            return false;
        }
    }
    return true;
}

static void step_state(RankingScreen2& screen) {
    switch (screen.state) {
    case 1:
        if (screen.wipe == 0 && !screen.attract) {
            screen.state = 2;
            screen.wait = 0x5A;
        } else {
            screen.state = 3;
        }
        screen.wipe_to = 640;
        break;
    case 2:
        screen.wait -= 1;
        screen.state = screen.wait < 0 ? 3 : 2;
        break;
    case 3:
        // the RANKING letters' balls start here, but game 2 never draws them
        screen.state = screen.letters ? 5 : 4;
        screen.wait = 0;
        screen.letters = true;
        screen.fade_to = 1;
        break;
    case 4:
        screen.wait -= 1;
        screen.state = screen.wait < 0 ? 5 : 4;
        break;
    case 5: {
        screen.state = 7;
        int wait = 0;
        for (Ranking2Entry& row : screen.rows) {
            if (row.x == row_waiting) {
                row.wait = wait;
                row.to = 0;
            }
            wait += 12;
        }
        break;
    }
    case 8:
        screen.state = 0;
        screen.wipe_to = 0;
        screen.fade_to = 0;
        slide_out_ranking2(screen);
        break;
    default:
        break;
    }
}

void step_ranking2(RankingScreen2& screen) {
    screen.steps += 1;
    if (!screen.open) {
        return;
    }
    step_state(screen);
    screen.fade = toward(screen.fade, screen.fade_to, 0.03333333333333333f);
    for (Ranking2Entry& row : screen.rows) {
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
            row.x = row_waiting;
            row.to = 0;
            row.table = row.next;
            row.next = -1;
            row.wait = 0;
        }
    }
    screen.wipe = static_cast<int>(toward(static_cast<float>(screen.wipe), static_cast<float>(screen.wipe_to), 0x15));
    if (screen.wipe == 0 && screen.fade_to == screen.fade && rows_settled(screen)) {
        reset_ranking2(screen);
    }
}

// one nlSprPut: the part u0-u1, v0-v1 of a picture, zoom times the whole picture's size
struct Put {
    float x = 0, y = 0;
    float zoom_x = 1, zoom_y = 1;
    float u0 = 0, v0 = 0, u1 = 1, v1 = 1;
    Align align = Align::left_top;
    bool black = false; // base_color 0: a shadow
    float alpha = 1;    // trnsl
    float turn = 0;     // degrees
    bool flip = false;
};

static void put(Canvas& canvas, Bitmap bitmap, const Put& at) {
    const Picture picture = find_picture(canvas, bitmap);
    if (picture.width == 0) {
        return;
    }
    const auto width = static_cast<float>(picture.width);
    const auto height = static_cast<float>(picture.height);
    const Part part = {at.u0 * width, at.v0 * height, (at.u1 - at.u0) * width, (at.v1 - at.v0) * height};
    Look look;
    look.x = at.x;
    look.y = at.y;
    look.align = at.align;
    look.scale_x = part.width > 0 ? at.zoom_x * width / part.width : 1;
    look.scale_y = part.height > 0 ? at.zoom_y * height / part.height : 1;
    look.colour = at.black ? Colour{0, 0, 0, at.alpha} : Colour{1, 1, 1, at.alpha};
    look.turn = at.turn;
    look.flip_x = at.flip;
    draw_bitmap_part(canvas, bitmap, part, look);
}

static void print(Canvas& canvas, Font font, const char* text, float x, float y, bool black, float alpha,
                  float scale = 1) {
    Look look;
    look.x = x;
    look.y = y;
    look.scale_x = look.scale_y = scale;
    look.colour = black ? Colour{0, 0, 0, alpha} : Colour{1, 1, 1, alpha};
    draw_text(canvas, font, text, look);
}

// RANK NAME FLOOR SCORE. decomp2: fn_1_D0160
static void draw_heads(Canvas& canvas, float fade) {
    struct Head {
        float x, width, v0;
    };
    static constexpr Head heads[5] = {{41, 0.49107143f, 0},
                                      {188, 0.5f, 0.140625f},
                                      {322, 0.625f, 0.5625f},
                                      {429, 0.58035713f, 0.421875f},
                                      {538, 0.6964286f, 0.703125f}};
    for (const Head& head : heads) {
        Put at;
        at.x = head.x;
        at.y = 74;
        at.zoom_x = head.width;
        at.zoom_y = 0.140625f;
        at.u1 = head.width;
        at.v0 = head.v0;
        at.v1 = head.v0 + 0.140625f;
        at.alpha = fade;
        put(canvas, rnk2(0x24), at);
    }
}

// the floor column: "--" with no floor, else the floor, after the course's icon. decomp2: fn_1_D02B8
static void draw_floor(Canvas& canvas, float x, float y, const Ranking2Row& row) {
    if (row.course == 0 && row.floor == 0xFF) {
        Put dash;
        dash.zoom_x = 1.0f / 3;
        dash.u0 = 1.0f / 3;
        dash.u1 = 2.0f / 3;
        for (const bool black : {true, false}) {
            dash.black = black;
            dash.y = black ? y + 3 : y;
            dash.x = black ? x + 3 : x;
            put(canvas, rnk2(0x21), dash);
            dash.x += 20;
            put(canvas, rnk2(0x21), dash);
        }
        return;
    }
    char floor[16];
    std::snprintf(floor, sizeof floor, "%2d", std::clamp(row.floor, 0, 99));
    if (row.course >= 1 && row.course <= 3) {
        Put icon;
        icon.align = Align::centre_top;
        for (const bool black : {true, false}) {
            icon.black = black;
            icon.x = black ? x - 1 : x - 3;
            icon.y = black ? y + 2 : y;
            put(canvas, rnk2(row.course), icon);
        }
    }
    const float drop = row.course == 0 ? 0 : 1;
    const float shadow_x = row.course <= 1 ? 12 : 10;
    print(canvas, Font::rank2_floor_num, floor, x + shadow_x, y + 2 + drop, true, 1);
    print(canvas, Font::rank2_floor_num, floor, x + 10, y + drop, false, 1);
}

static void draw_row(Canvas& canvas, float x, float y, int place, const Ranking2Row& row, int steps) {
    // the frame
    Put frame;
    frame.x = x;
    frame.y = y;
    frame.zoom_x = 2.5f;
    frame.alpha = 0.9f;
    put(canvas, rnk2(0x14), frame);

    // the place, the name, the floor
    const char digit[2] = {static_cast<char>('1' + place), 0};
    print(canvas, Font::rank2_places, digit, x + 39, y + 3, true, 1);
    print(canvas, Font::rank2_places, digit, x + 36, y, false, 1);
    print(canvas, Font::rank2_asc_32x32, row.name, x + 122, y + 3, true, 0.8f, 0.99f);
    print(canvas, Font::rank2_asc_32x32, row.name, x + 119, y, false, 1, 0.99f);
    draw_floor(canvas, x + 340, y, row);

    // the score: seven digits, the leading zeros too
    int score = std::clamp(row.score, 0, 9999999);
    int column = 0;
    for (int div = 1000000; div > 0; div /= 10, ++column) {
        const int d = score / div;
        score %= div;
        Put number;
        number.zoom_x = 1.0f / 6;
        number.zoom_y = 0.5f;
        number.u0 = static_cast<float>(d % 6) / 6;
        number.u1 = number.u0 + 1.0f / 6;
        number.v0 = d < 6 ? 0 : 0.5f;
        number.v1 = number.v0 + 0.5f;
        number.x = static_cast<float>(column * 18 + 407) + x;
        number.y = y + 2;
        put(canvas, rnk2(0x1E), number);
        number.black = true;
        number.alpha = 0.8f;
        number.x += 3;
        number.y += 3;
        put(canvas, rnk2(0x1E), number);
    }

    // the monkey's face, wobbling, the next face fading over it every 15 steps
    if (row.monkey < 0 || row.monkey >= 4) {
        return;
    }
    const int frame_at = steps / 15;
    const int* faces = face_frames[row.monkey];
    Put face;
    face.x = x + 573;
    face.y = y + 12;
    face.zoom_x = 0.5f;
    face.zoom_y = 0.328125f;
    face.align = Align::centre;
    face.turn = 5120.0f * sine(steps << 9) * 360.0f / 65536.0f;
    put(canvas, com2(faces[(frame_at + 1) % 4]), face);
    face.alpha = 1.0f - static_cast<float>(steps % 15) / 15;
    put(canvas, com2(faces[frame_at % 4]), face);
}

void draw_ranking2(Canvas& canvas, const RankingScreen2& last, const RankingScreen2& now, float alpha,
                   const Ranking2Tables& tables) {
    if (!now.open && !last.open) {
        return;
    }
    const auto mix = [&](float a, float b) { return a + (b - a) * alpha; };
    draw_heads(canvas, mix(last.fade, now.fade));

    // the difficulty's bars, top and bottom
    Put banner;
    banner.zoom_x = 80;
    banner.y = 20;
    put(canvas, rnk2(banner_bitmaps[now.difficulty]), banner);
    banner.y = 440;
    put(canvas, rnk2(banner_bitmaps[now.difficulty]), banner);

    // the RANKING emblem, its left half and the same turned over, each over its shadow
    for (const bool flip : {false, true}) {
        Put emblem;
        emblem.x = 320;
        emblem.align = flip ? Align::left_top : Align::right_top;
        emblem.flip = flip;
        emblem.black = true;
        emblem.alpha = 0.5f;
        emblem.zoom_x = 0.9f;
        emblem.y = 22;
        put(canvas, rnk2(0x29), emblem);
        emblem.black = false;
        emblem.alpha = 1;
        emblem.zoom_x = 1;
        emblem.y = 16;
        put(canvas, rnk2(0x29), emblem);
    }

    // the rows
    for (std::size_t i = 0; i < now.rows.size(); ++i) {
        const Ranking2Entry& row = now.rows[i];
        const Ranking2Entry& before = last.rows[i];
        if (row.table < 0) {
            continue;
        }
        // a row that went round from the left edge to the right is drawn where it is now
        const float x = std::abs(row.x - before.x) > row_slide * 2 ? row.x : mix(before.x, row.x);
        const float y = (now.attract ? 116.0f : 112.0f) + 62.0f * static_cast<float>(i);
        draw_row(canvas, x, y, static_cast<int>(i), tables[static_cast<std::size_t>(row.table)][i], now.steps);
    }

    // the difficulty's title: the word and its name, each over its shadow
    for (const bool black : {true, false}) {
        Put title;
        title.black = black;
        title.alpha = black ? 0.3f : 1;
        title.x = black ? 149 : 146;
        title.y = black ? 31 : 28;
        put(canvas, rnk2(0x2F), title);
        Put name;
        name.black = black;
        name.alpha = title.alpha;
        name.x = black ? 393 : 390;
        name.y = title.y;
        name.align = Align::centre_top;
        name.zoom_y = 0.25f;
        name.v0 = 0.25f * static_cast<float>(now.difficulty);
        name.v1 = name.v0 + 0.25f;
        put(canvas, rnk2(0x00), name);
    }
}
