// Monkey Tennis's HUD messages, each made by its show and moved a step at a time by its main.
// decomp2: tn_sprite.c
#include "screens/tennis_hud.hpp"

#include <algorithm>
#include <cmath>

namespace {

enum : std::uint16_t {
    bmp_change_court = 0x151F, bmp_point = 0x153F, bmp_play = 0x1537, bmp_dash = 0x154C, bmp_advantage = 0x154B,
    bmp_deuce = 0x155E, bmp_digit = 0x1541, bmp_games_digit = 0x1523, bmp_games_board = 0x154F, bmp_games_label = 0x152D,
    bmp_sets_digit = 0x155A, bmp_stats_board = 0x150E, bmp_stats_digit = 0x150F, bmp_win = 0x151C, bmp_and = 0x1507,
    bmp_match_more = 0x1506, bmp_tie_break = 0x1550,
};
constexpr int name_bitmaps[5] = {0x153C, 0x1538, 0x1539, 0x153A, 0x153B}; // COM, 1P to 4P
constexpr int com_names[4] = {0x153C, 0x153C, 0x153E, 0x153D};
constexpr int small_names[5] = {0x1532, 0x152E, 0x152F, 0x1530, 0x1531}; // the games' and statistics'
constexpr int big_names[5] = {0x1509, 0x1500, 0x1501, 0x1502, 0x1503};   // the winners'
constexpr int big_com_names[4] = {0x1509, 0x1509, 0x150B, 0x150A};

float sq(float x) {
    return x * x;
}

// decomp2: mathutil_sin: 0x10000 a turn
float turn_sine(int angle) {
    return std::sin(static_cast<float>(static_cast<std::int16_t>(angle)) * (6.28318531f / 65536));
}

TennisSprite* at(TennisHud& hud, int i) {
    TennisSprite& s = hud.sprites[static_cast<std::size_t>(i)];
    return s.bitmap ? &s : nullptr;
}

// white and bigger, t 0 to 1. decomp2: hud_sprite_flash
void flash(TennisSprite* s, float t) {
    if (!s) {
        return;
    }
    s->add = static_cast<float>(static_cast<std::uint8_t>(255.0f * t)) / 255.0f;
    s->scale_x = s->scale_y = 1.0f + 0.1f * (t * t);
}

// decomp2: hud_sprites_create; each made with a placeholder bitmap the show replaces
void make(TennisHud& hud, int first, int count) {
    for (int i = first; i < first + count; ++i) {
        hud.sprites[static_cast<std::size_t>(i)] = {};
        hud.sprites[static_cast<std::size_t>(i)].bitmap = 0x1500;
    }
}

void free_sprites(TennisHud& hud, int first, int count) {
    for (int i = first; i < first + count && i < tennis_hud_sprites; ++i) {
        hud.sprites[static_cast<std::size_t>(i)].bitmap = 0;
    }
}

void place(TennisSprite* s, float x, float y) {
    if (s) {
        s->x = x;
        s->y = y;
    }
}

// the name of the player in `slot`
int slot_name(const TennisHud& hud, int slot, const int (&names)[5], const int (&coms)[4], int com_one, int com_two) {
    const int name = hud.names[static_cast<std::size_t>(slot)];
    if (name != 0) {
        return names[name];
    }
    if (hud.player_count == 2) {
        return names[0];
    }
    if (slot == 1 && hud.names[2] == 2) {
        return hud.doubles_7 ? com_two : com_one;
    }
    return coms[slot];
}

int plate_name(const TennisHud& hud, int slot) {
    return slot_name(hud, slot, name_bitmaps, com_names, 0x153E, 0x153D);
}

// the points: two digits a team, the dash, the names and DEUCE; x, y the middle. decomp2: hud_move_points
void move_points(TennisHud& hud, float x, float y, float scale) {
    const float w = 84.0f * scale, h = 70.0f * scale;
    const float xs[10] = {x - w, x - w, x + w, x + w, x, x - w, x - w, x + w, x + w, x};
    const float ys[10] = {y, y, y, y, y, y - h, y - h, y - h, y - h, y + h};
    for (int i = 0; i < 10; ++i) {
        TennisSprite* s = at(hud, 18 + i);
        if (!s) {
            continue;
        }
        s->x = xs[i];
        s->y = ys[i];
        s->scale_x = s->scale_y = scale;
        s->wide_x = x;
    }
    // the digits overlap a little; a 1 sits further left
    for (int team = 0; team < 2; ++team) {
        TennisSprite* tens = at(hud, 18 + team * 2);
        TennisSprite* ones = at(hud, 19 + team * 2);
        if (!tens) {
            continue;
        }
        const float ofs = tens->align != 4 ? 2.0f : 0.0f;
        tens->x += ofs - (tens->bitmap == bmp_digit + 1 ? 16.0f * scale : 0);
        if (ones) {
            ones->x -= ofs;
        }
    }
}

void set_digits(TennisSprite* tens, TennisSprite* ones, int points, std::uint8_t tens_align, std::uint8_t ones_align) {
    if (!tens || !ones) {
        return;
    }
    if (points <= 40) {
        tens->bitmap = static_cast<std::uint16_t>(bmp_digit + points / 10);
        tens->align = tens_align;
        ones->bitmap = static_cast<std::uint16_t>(bmp_digit + points % 10);
        ones->align = ones_align;
    } else {
        tens->bitmap = ones->bitmap = bmp_advantage;
        tens->align = ones->align = 4;
    }
}

// decomp2: tn_hud_points_show
void points_show(TennisHud& hud) {
    make(hud, 18, 10);
    for (int i = 0; i < 2; ++i) {
        const int team = i ^ hud.serving_team;
        set_digits(at(hud, 18 + i * 2), at(hud, 19 + i * 2), hud.prev_points[static_cast<std::size_t>(team)], 7, 1);
    }
    at(hud, 22)->bitmap = bmp_dash;
    for (int i = 0; i < 4; ++i) {
        const int slot = i ^ (hud.serving_team * 2);
        TennisSprite* s = at(hud, 23 + i);
        s->bitmap = static_cast<std::uint16_t>(plate_name(hud, slot));
        if (hud.player_count == 4) {
            s->align = slot % 2 ? 1 : 7;
        }
    }
    at(hud, 27)->bitmap = bmp_deuce;
    at(hud, 27)->opacity = 0;
    move_points(hud, 320, -80, 1);
    hud.timer = 32;
}

// from above to the middle, the changed side flashes or turns over, then into the corner. decomp2: tn_hud_points_main
bool points_main(TennisHud& hud) {
    static constexpr int times[4] = {16, 16, 32, 64};
    float t = sq(static_cast<float>(hud.timer));
    switch (hud.step) {
    case 0:
        move_points(hud, 320, 240 - 0.3125f * t, 1);
        break;
    case 1:
    case 2:
        for (int i = 0; i < 2; ++i) {
            const int team = i ^ hud.serving_team;
            const int was = hud.prev_points[static_cast<std::size_t>(team)], now = hud.points[static_cast<std::size_t>(team)];
            TennisSprite* a = at(hud, 18 + i * 2);
            TennisSprite* b = at(hud, 19 + i * 2);
            if (was == now || !a || !b) {
                continue;
            }
            if (was < now) {
                const float f = hud.step == 1 ? 1.0f - static_cast<float>(hud.timer) / 16 : static_cast<float>(hud.timer) / 16;
                flash(a, f);
                flash(b, f);
                if (hud.step == 1 && hud.timer == 0) {
                    set_digits(a, b, now, 7, 1);
                    move_points(hud, 320, 240, 1);
                }
            } else if (hud.step == 1) { // folds up, then down again with the new number
                for (TennisSprite* s : {a, b}) {
                    s->align = 3;
                    s->y = 196;
                    s->scale_y = t / 256;
                }
                if (hud.timer == 0) {
                    a->bitmap = static_cast<std::uint16_t>(bmp_digit + now / 10);
                    a->align = 8;
                    a->y = 284;
                    b->bitmap = static_cast<std::uint16_t>(bmp_digit + now % 10);
                    b->align = 2;
                    b->y = 284;
                }
            } else {
                a->scale_y = b->scale_y = 1.0f - t / 256;
                if (hud.timer == 0) {
                    a->align = 7;
                    b->align = 1;
                    a->y = b->y = 240;
                }
            }
        }
        if (hud.step == 1 && (hud.points[0] >= 40 || hud.points[0] == 6) && hud.points[0] == hud.points[1] && at(hud, 27)) {
            at(hud, 27)->opacity = 1.0f - static_cast<float>(hud.timer) / 16;
        }
        break;
    case 3: {
        t /= 1024;
        const float x = hud.side ? 528.0f - 208.0f * t : 112.0f + 208.0f * t;
        move_points(hud, x, 64 + 176 * t, 0.6f + 0.4f * t);
        break;
    }
    case 4:
        if (hud.timer == 0) {
            return false;
        }
        break;
    }
    if (hud.timer == 0 && hud.step < 4) {
        hud.timer = times[hud.step++];
    }
    return true;
}

// up and away. decomp2: points_hide_main
bool points_hide_main(TennisHud& hud) {
    const float t = static_cast<float>(16 - hud.timer);
    const float x = at(hud, 22) ? at(hud, 22)->x : 320;
    move_points(hud, x, 64 - 0.5f * t * t, 0.6f);
    if (hud.timer == 0) {
        free_sprites(hud, 18, 8);
        return false;
    }
    return true;
}

// in from the right, a flash, out to the left. decomp2: play_main
bool play_main(TennisHud& hud) {
    static constexpr int times[3] = {16, 16, 32};
    TennisSprite* s = at(hud, 0);
    if (!s) {
        return false;
    }
    switch (hud.step) {
    case 0:
        s->x = s->wide_x = 320 + 0.46875f * sq(static_cast<float>(hud.timer));
        break;
    case 1:
        flash(s, 1.0f - static_cast<float>(hud.timer) / 16);
        break;
    case 2:
        flash(s, static_cast<float>(hud.timer) / 16);
        break;
    case 3:
        s->x = s->wide_x = 320 - 0.46875f * sq(static_cast<float>(32 - hud.timer));
        if (hud.timer == 0) { // the original reads past its times here and keeps it off screen
            free_sprites(hud, 0, 1);
            return false;
        }
        break;
    }
    if (hud.timer == 0) {
        hud.timer = times[hud.step++];
    }
    return true;
}

void play_show(TennisHud& hud) {
    make(hud, 0, 1);
    at(hud, 0)->bitmap = bmp_play;
    place(at(hud, 0), 1320, 240);
    hud.timer = 32;
}

// four copies of the word on top of each other, which fly apart. decomp2: fault_main
bool fault_main(TennisHud& hud) {
    static constexpr int times[2] = {16, 32};
    float t = sq(static_cast<float>(hud.timer));
    switch (hud.step) {
    case 0:
        for (int i = 0; i < 4; ++i) {
            if (TennisSprite* s = at(hud, i)) {
                s->x = s->wide_x = 320 + 0.46875f * t;
            }
        }
        break;
    case 2:
        t = sq(static_cast<float>(32 - hud.timer));
        for (int i = 0; i < 4; ++i) {
            if (TennisSprite* s = at(hud, i)) {
                s->x = s->wide_x = 320 + (i / 2 ? 0.3125f * t : -0.3125f * t);
                s->y = 240 + (i % 2 ? 0.29296875f * t : -0.29296875f * t);
                s->opacity = 0.2f + 0.00078125f * sq(static_cast<float>(hud.timer));
            }
        }
        if (hud.timer == 0) {
            free_sprites(hud, 0, 4);
            return false;
        }
        break;
    }
    if (hud.timer == 0) {
        hud.timer = times[hud.step++];
    }
    return true;
}

void fault_show(TennisHud& hud) {
    static constexpr int words[5] = {0x1536, 0x1535, 0x1521, 0x1520, 0x1533}; // out, net, fault, double fault, let
    make(hud, 0, 4);
    for (int i = 0; i < 4; ++i) {
        TennisSprite* s = at(hud, i);
        s->bitmap = static_cast<std::uint16_t>(words[hud.kind - 5]);
        place(s, 1320, 240);
        s->depth = 1.1f;
    }
    hud.timer = 32;
}

// four copies of the word, which come together. decomp2: ace_main
bool ace_main(TennisHud& hud) {
    static constexpr int times[3] = {16, 16, 32};
    switch (hud.step) {
    case 0: {
        const float t = sq(static_cast<float>(hud.timer)) / 1024;
        for (int i = 0; i < 4; ++i) {
            if (TennisSprite* s = at(hud, i)) {
                place(s, 320 + (i / 2 ? 320 * t : -320 * t), 240 + (i % 2 ? 300 * t : -300 * t));
                s->opacity = 0.2f + 0.00078125f * sq(static_cast<float>(32 - hud.timer));
                s->wide_x = s->x;
            }
        }
        break;
    }
    case 1:
    case 2: {
        const float t = hud.step == 1 ? 1.0f - static_cast<float>(hud.timer) / 16 : static_cast<float>(hud.timer) / 16;
        for (int i = 0; i < 4; ++i) {
            flash(at(hud, i), t);
        }
        break;
    }
    case 3:
        if (hud.timer == 0) {
            free_sprites(hud, 0, 4);
            return false;
        }
        break;
    }
    if (hud.timer == 0) {
        hud.timer = times[hud.step++];
    }
    return true;
}

void ace_show(TennisHud& hud) {
    static constexpr int words[2] = {0x154D, 0x1540}; // service ace, return ace
    make(hud, 0, 4);
    for (int i = 0; i < 4; ++i) {
        TennisSprite* s = at(hud, i);
        s->bitmap = static_cast<std::uint16_t>(words[hud.kind - 10]);
        place(s, 1320, 240);
        s->depth = 0.2f;
    }
    hud.timer = 32;
}

// four plates a match of four, in the order 0, 2, 1, 3
int player_order(int i) {
    return (i >> 1) | ((i & 1) * 2);
}

// a player's plate, the character's name and the player's. decomp2: hud_move_face
void move_face(TennisHud& hud, int i, float x, float y) {
    const int k = player_order(i);
    const float ofs = hud.characters[static_cast<std::size_t>(k)] % 2 ? 80.0f : 62.0f;
    if (!at(hud, 6 + i * 3)) {
        return;
    }
    place(at(hud, 6 + i * 3), x, y);
    place(at(hud, 7 + i * 3), x + (i == k ? -16.0f : 16.0f), y - 12);
    place(at(hud, 8 + i * 3), x + (i == k ? ofs : -ofs), y - 18);
}

// each in from its side in turn, held, then out. decomp2: tn_hud_players_main
bool players_main(TennisHud& hud) {
    static constexpr float xs[4] = {472, 200, 520, 116};
    static constexpr float ys[4] = {156, 268, 268, 156};
    static constexpr int times[2] = {128, 16};
    switch (hud.step) {
    case 0: {
        const int f = hud.timer % 16;
        const float ofs = 2.5f * static_cast<float>(f * f);
        const int i = hud.player_count - 1 - hud.timer / 16;
        const int k = player_order(i);
        move_face(hud, i, xs[i] + (i == k ? -ofs : ofs), ys[i]);
        break;
    }
    case 2: {
        const int f = 16 - hud.timer;
        const float ofs = 2.5f * static_cast<float>(f * f);
        for (int i = 0; i < hud.player_count; ++i) {
            move_face(hud, i, xs[i] + (i == 0 || i == 3 ? -ofs : ofs), ys[i]);
        }
        if (hud.timer == 0) {
            free_sprites(hud, 6, 12);
            return false;
        }
        break;
    }
    }
    if (hud.timer == 0) {
        hud.timer = times[hud.step++];
    }
    return true;
}

void players_show(TennisHud& hud) {
    static constexpr int plates[4] = {0x1557, 0x1556, 0x1555, 0x1554};
    static constexpr int characters[5] = {0x1551, 0x1559, 0x1552, 0x1553, 0x1558};
    make(hud, 6, hud.player_count * 3);
    for (int i = 0; i < hud.player_count; ++i) {
        const int k = player_order(i);
        const int character = hud.characters[static_cast<std::size_t>(k)];
        TennisSprite* plate = at(hud, 6 + i * 3);
        plate->bitmap = static_cast<std::uint16_t>(plates[character % 2 * 2 + (k == i ? 0 : 1)]);
        plate->depth = 0.2f;
        at(hud, 7 + i * 3)->bitmap = static_cast<std::uint16_t>(characters[character]);
        TennisSprite* name = at(hud, 8 + i * 3);
        name->bitmap = static_cast<std::uint16_t>(plate_name(hud, k));
        name->scale_x = name->scale_y = 0.7f;
        move_face(hud, i, 320, -256);
    }
    hud.timer = hud.player_count * 16;
}

// the games and sets. decomp2: hud_move_games
void move_games(TennisHud& hud, float x, float y) {
    const float xs[12] = {x, x, x - 30, x - 58, x + 58, x + 30, x - 136, x + 136, x - 136, x - 136, x + 136, x + 136};
    const float ys[12] = {y, y - 16, y - 16, y - 16, y - 16, y - 16, y, y, y - 38, y - 38, y - 38, y - 38};
    for (int i = 0; i < 12; ++i) {
        place(at(hud, 50 + i), xs[i], ys[i]);
    }
}

void games_show(TennisHud& hud) {
    make(hud, 50, 12);
    at(hud, 50)->bitmap = bmp_games_board;
    at(hud, 50)->depth = 0.2f;
    at(hud, 51)->bitmap = bmp_games_label;
    at(hud, 52)->bitmap = static_cast<std::uint16_t>(bmp_games_digit + hud.games[0] % 10);
    at(hud, 53)->bitmap = static_cast<std::uint16_t>(bmp_games_digit + hud.games[0] / 10);
    at(hud, 54)->bitmap = static_cast<std::uint16_t>(bmp_games_digit + hud.games[1] % 10);
    at(hud, 55)->bitmap = static_cast<std::uint16_t>(bmp_games_digit + hud.games[1] / 10);
    at(hud, 56)->bitmap = static_cast<std::uint16_t>(bmp_sets_digit + hud.sets[0]);
    at(hud, 57)->bitmap = static_cast<std::uint16_t>(bmp_sets_digit + hud.sets[1]);
    for (int i = 0; i < 4; ++i) {
        TennisSprite* s = at(hud, 58 + i);
        const int slot = hud.player_count == 2 ? (i & 2) : i;
        s->bitmap = static_cast<std::uint16_t>(small_names[hud.names[static_cast<std::size_t>(slot)]]);
        s->align = hud.player_count == 2 ? 4 : (i % 2 ? 1 : 7);
    }
    if (hud.timers[14] > 0) { // coming back while going
        hud.timer = 24 - hud.timers[14];
        hud.timers[14] = 0;
    } else {
        hud.timer = 24;
    }
    move_games(hud, 320, 368 + 0.41666666f * sq(static_cast<float>(hud.timer)));
}

bool games_main(TennisHud& hud) {
    move_games(hud, 320, 368 + 0.41666666f * sq(static_cast<float>(hud.timer)));
    return hud.timer > 0;
}

bool games_hide_main(TennisHud& hud) {
    move_games(hud, 320, 368 + 0.38888887f * sq(static_cast<float>(24 - hud.timer)));
    if (hud.timer == 0) {
        free_sprites(hud, 50, 12);
        return false;
    }
    return true;
}

void games_hide_show(TennisHud& hud) {
    if (hud.timers[13] > 0) {
        hud.timer = 24 - hud.timers[13];
        hud.timers[13] = 0;
    } else {
        hud.timer = 24;
    }
}

// CHANGE COURT turns round to face us, then the games come up. decomp2: change_main
bool change_main(TennisHud& hud) {
    TennisSprite* s = at(hud, 0);
    switch (hud.step) {
    case 0: {
        int angle = static_cast<std::int16_t>(hud.timer * hud.timer * 0xC000 / 4096 + 0x4000);
        if (s) {
            s->flip_x = angle < 0;
            s->scale_x = turn_sine(angle < 0 ? -angle : angle);
        }
        if (hud.timer == 0) {
            if (hud.side == 0) {
                return false;
            }
            hud.timer = 24;
            hud.step++;
        }
        break;
    }
    case 1:
        move_games(hud, 320, 368 + 0.41666666f * sq(static_cast<float>(hud.timer)));
        if (hud.timer == 0) {
            return false;
        }
        break;
    }
    return true;
}

void change_show(TennisHud& hud, bool tie_break_on) {
    if (hud.side) {
        games_show(hud);
    }
    make(hud, 0, 1);
    TennisSprite* s = at(hud, 0);
    s->bitmap = bmp_change_court;
    place(s, 320, tie_break_on ? 124.0f : 100.0f);
    s->scale_x = 0;
    hud.timer = 64;
}

bool change_hide_main(TennisHud& hud) {
    const int t = 24 - hud.timer;
    if (hud.side) {
        move_games(hud, 320, 368 + 0.38888887f * static_cast<float>(t * t));
    }
    if (TennisSprite* s = at(hud, 0)) {
        s->scale_x = turn_sine(0x4000 - static_cast<std::int16_t>(((t * t) << 14) / 24 / 24));
    }
    if (hud.timer == 0) {
        if (hud.side) {
            free_sprites(hud, 50, 12);
        }
        free_sprites(hud, 0, 1);
        return false;
    }
    return true;
}

// the match's end: sets, four statistics a side, the winners. decomp2: tn_hud_stats_show
void stats_show(TennisHud& hud) {
    make(hud, 50, hud.player_count == 2 ? 25 : 27);
    int p = 50;
    const auto put = [&](int bitmap, float x, float y, std::uint8_t align = 4) {
        TennisSprite* s = at(hud, p++);
        s->bitmap = static_cast<std::uint16_t>(bitmap);
        s->align = align;
        place(s, x, y);
        return s;
    };
    put(bmp_stats_board, 320, 368)->depth = 0.2f;
    put(bmp_sets_digit + hud.sets[0], 168, 368);
    put(bmp_sets_digit + hud.sets[1], 472, 368);
    for (int i = 0; i < 4; ++i) {
        for (int j = 0; j < 2; ++j) {
            const int n = std::min(hud.stats[static_cast<std::size_t>(i)][static_cast<std::size_t>(j)], 99);
            const float y = 322.0f + 32.0f * static_cast<float>(i);
            put(bmp_stats_digit + n % 10, j == 0 ? 254 : 418, y);
            put(bmp_stats_digit + n / 10, j == 0 ? 230 : 394, y);
        }
    }
    for (int i = 0; i < 4; ++i) {
        if (hud.player_count == 2) {
            put(small_names[hud.names[static_cast<std::size_t>(i & 2)]], i < 2 ? 168 : 472, 328);
        } else {
            put(small_names[hud.names[static_cast<std::size_t>(i)]], i < 2 ? 172 : 468, 328, i % 2 ? 1 : 7);
        }
    }
    int n = hud.sets[0] > hud.sets[1] ? 0 : 2;
    if (hud.player_count == 2) {
        put(bmp_win, 392, 62);
        put(big_names[hud.names[static_cast<std::size_t>(n)]], 248, 62);
    } else {
        put(bmp_win, 490, 62);
        put(bmp_and, 248, 62);
        put(slot_name(hud, n, big_names, big_com_names, 0x150B, 0x150B), 224, 62, 7);
        put(slot_name(hud, n + 1, big_names, big_com_names, 0x150B, 0x150B), 272, 62, 1);
    }
    hud.kind = 0;
}

// GAME, SET or MATCH and the winners. decomp2: tn_hud_win_main
bool win_main(TennisHud& hud) {
    static constexpr int times[2] = {16, 128};
    const int count = hud.player_count + (hud.kind == 18 ? 2 : 1);
    switch (hud.step) {
    case 0: {
        const float ofs = 0.22222222f * sq(static_cast<float>(hud.timer));
        int p = 0;
        if (hud.kind != 18) {
            place(at(hud, p++), 320 + ofs, 64 - ofs);
        } else {
            place(at(hud, p++), 288 + ofs, 60 - ofs);
            place(at(hud, p++), 416 + ofs, 120 - ofs);
        }
        for (int i = 0; i < hud.player_count; ++i) {
            const float y = hud.player_count == 2 ? 400.0f : (i < 2 ? 374.0f : 426.0f);
            place(at(hud, p++), 224 - ofs, y + ofs);
        }
        break;
    }
    case 1:
        for (int i = 0; i < count; ++i) {
            flash(at(hud, i), 1.0f - static_cast<float>(hud.timer) / 16);
        }
        break;
    case 2:
        if (hud.timer >= 112) {
            for (int i = 0; i < count; ++i) {
                flash(at(hud, i), static_cast<float>(hud.timer - 112) / 16);
            }
        }
        if (hud.timer == 0) {
            return false;
        }
        break;
    }
    if (hud.timer == 0) {
        hud.timer = times[hud.step++];
    }
    return true;
}

void win_show(TennisHud& hud) {
    static constexpr int words[3] = {0x1504, 0x150C, 0x150C}; // game, set, match
    static constexpr int characters[5] = {0x1505, 0x151B, 0x1508, 0x150D, 0x1519};
    make(hud, 0, hud.player_count + (hud.kind == 18 ? 2 : 1));
    int p = 0;
    const auto put = [&](int bitmap, std::uint8_t align) {
        TennisSprite* s = at(hud, p++);
        s->bitmap = static_cast<std::uint16_t>(bitmap);
        s->align = align;
        place(s, 320, -256);
    };
    put(words[hud.kind - 16], 4);
    if (hud.kind == 18) {
        put(bmp_match_more, 4);
    }
    for (int i = 0; i < hud.player_count / 2; ++i) {
        const int k = i + (hud.side ? 0 : 2);
        put(plate_name(hud, k), 7);
        put(characters[hud.characters[static_cast<std::size_t>(k)]], 1);
    }
    hud.timer = 24;
}

// GAME POINT, SET POINT, MATCH POINT, BREAK POINT in from the side. decomp2: tn_hud_point_call_main
bool point_call_main(TennisHud& hud) {
    static constexpr int times[3] = {16, 16, 96};
    TennisSprite* a = at(hud, 0);
    TennisSprite* b = at(hud, 1);
    switch (hud.step) {
    case 0: {
        const float t2 = sq(static_cast<float>(hud.timer));
        const float x = hud.side ? 112.0f - 0.875f * t2 : 528.0f + 0.875f * t2;
        if (a) {
            a->x = x;
        }
        if (b) {
            b->x = x - 4;
        }
        break;
    }
    case 1:
    case 2: {
        const float t = hud.step == 1 ? 1.0f - static_cast<float>(hud.timer) / 16 : static_cast<float>(hud.timer) / 16;
        flash(a, t);
        flash(b, t);
        break;
    }
    case 3:
        if (hud.timer == 0) {
            free_sprites(hud, 0, 2);
            return false;
        }
        break;
    }
    if (hud.timer == 0) {
        hud.timer = times[hud.step++];
    }
    return true;
}

void point_call_show(TennisHud& hud) {
    static constexpr int words[4] = {0x1522, 0x154E, 0x1534, 0x151E}; // game, set, match, break
    make(hud, 0, 2);
    TennisSprite* a = at(hud, 0);
    a->bitmap = bmp_point;
    a->depth = 0.4f;
    place(a, -256, 410);
    a->wide_x = hud.side ? 96.0f : 544.0f;
    TennisSprite* b = at(hud, 1);
    b->bitmap = static_cast<std::uint16_t>(words[hud.kind - 19]);
    b->depth = 0.3f;
    place(b, -256, 394);
    b->wide_x = a->wide_x;
    hud.timer = 16;
}

// TIE BREAK, with copies sliding through it. decomp2: tn_hud_tie_break_main
bool tie_break_main(TennisHud& hud) {
    static constexpr int times[2] = {96, 32};
    TennisSprite* s[5] = {at(hud, 0), at(hud, 1), at(hud, 2), at(hud, 3), at(hud, 4)};
    const auto slide = [&](int first, int second) {
        float ofs = 1.25f * static_cast<float>(first * first);
        if (s[1]) {
            s[1]->y = 240 - ofs;
        }
        if (s[2]) {
            s[2]->y = 240 + ofs;
        }
        ofs = hud.timer < 8 ? 640.0f : 1.25f * static_cast<float>(second * second);
        if (s[3]) {
            s[3]->y = 240 - ofs;
        }
        if (s[4]) {
            s[4]->y = 240 + ofs;
        }
    };
    switch (hud.step) {
    case 0:
        if (s[0]) {
            s[0]->opacity = static_cast<float>((32 - hud.timer) / 8) / 4;
        }
        slide((hud.timer + 15) % 16 + 1, (hud.timer + 23) % 16 + 1);
        break;
    case 2:
        if (s[0]) {
            s[0]->opacity = static_cast<float>(hud.timer / 8) / 4;
        }
        slide((46 - hud.timer) % 16 + 1, (54 - hud.timer) % 16 + 1);
        if (hud.timer == 0) {
            free_sprites(hud, 0, 3); // the original's; the other two are far off the screen by now
            return false;
        }
        break;
    }
    if (hud.timer == 0) {
        hud.timer = times[hud.step++];
    }
    return true;
}

void tie_break_show(TennisHud& hud) {
    make(hud, 0, 5);
    for (int i = 0; i < 5; ++i) {
        TennisSprite* s = at(hud, i);
        s->bitmap = bmp_tie_break;
        place(s, 320, i == 0 ? 240.0f : -256.0f);
        s->opacity = i == 0 ? 0.0f : 0.125f;
        if (i == 0) {
            s->depth = 0.2f;
        }
    }
    hud.timer = 32;
}

} // namespace

// decomp2: tn_hud_show (the cup's round, 27 and 28, and the replay's 23 are not here)
bool show_tennis_hud(TennisHud& hud, int kind) {
    if (hud.timers[static_cast<std::size_t>(kind)] > 0) {
        return false;
    }
    hud.steps[static_cast<std::size_t>(kind)] = 0;
    hud.timer = 0;
    hud.kind = kind;
    switch (kind) {
    case 1: // clear
        for (int i = 2; i < tennis_hud_kinds; ++i) {
            hud.timers[static_cast<std::size_t>(i)] = 0;
        }
        free_sprites(hud, 0, tennis_hud_sprites);
        hud.kind = 0;
        break;
    case 2: points_show(hud); break;
    case 3: hud.timer = 16; break;
    case 4: play_show(hud); break;
    case 5: case 6: case 7: case 8: case 9: fault_show(hud); break;
    case 10: case 11: ace_show(hud); break;
    case 12: players_show(hud); break;
    case 13: games_show(hud); break;
    case 14: games_hide_show(hud); break;
    case 15: stats_show(hud); break;
    case 16: case 17: case 18: win_show(hud); break;
    case 19: case 20: case 21: case 22: point_call_show(hud); break;
    case 24: change_show(hud, false); break;
    case 25: hud.timer = 24; break;
    case 26: tie_break_show(hud); break;
    }
    hud.timers[static_cast<std::size_t>(kind)] = hud.timer;
    return true;
}

// decomp2: tn_hud_main
void move_tennis_hud(TennisHud& hud) {
    for (int i = 0; i < tennis_hud_kinds; ++i) {
        if (hud.timers[static_cast<std::size_t>(i)] == 0) {
            continue;
        }
        hud.kind = i;
        hud.step = hud.steps[static_cast<std::size_t>(i)];
        hud.timer = hud.timers[static_cast<std::size_t>(i)] - 1;
        bool going = true;
        switch (i) {
        case 2: going = points_main(hud); break;
        case 3: going = points_hide_main(hud); break;
        case 4: going = play_main(hud); break;
        case 5: case 6: case 7: case 8: case 9: going = fault_main(hud); break;
        case 10: case 11: going = ace_main(hud); break;
        case 12: going = players_main(hud); break;
        case 13: going = games_main(hud); break;
        case 14: going = games_hide_main(hud); break;
        case 24: going = change_main(hud); break;
        case 25: going = change_hide_main(hud); break;
        case 16: case 17: case 18: going = win_main(hud); break;
        case 19: case 20: case 21: case 22: going = point_call_main(hud); break;
        case 26: going = tie_break_main(hud); break;
        }
        hud.steps[static_cast<std::size_t>(i)] = hud.step;
        hud.timers[static_cast<std::size_t>(i)] = going ? hud.timer : 0;
    }
}
