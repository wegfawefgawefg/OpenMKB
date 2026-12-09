#pragma once
// Game 1's ranking (ranking_screen.c): the coloured title bars wiping in, the RANKING letter balls
// dropping and bouncing, the rows sliding in one by one, and all of it going out again. Stepped once
// a world step by whoever shows it (name entry, the attract loop); drawn between two of its steps.
#include "screens/draw.hpp"

#include <array>
#include <cstdint>

// a row of a table, as the ranking shows it
struct NameTableRow {
    char name[4] = {};
    int score = 0;
    int floor = 0xFF;
    int extra = 0; // 0 a floor, 1 Extra's, 2 Master's
};
using RankingTables = std::array<std::array<NameTableRow, 5>, 3>; // by difficulty

// decomp: struct RankingLetterBall
struct RankingBall {
    float y = 0;     // unkC
    float fall = 0;  // unk14
    int turn = 0;    // rotation, s16
    int spin = 0;    // unk4
};

// decomp: struct RankingEntry
struct RankingRow {
    float x = 640, to = 640;
    int wait = 0;
    int table = -1; // which difficulty's row it shows; -1 none (unkC)
    int next = -1;  // the table it goes out for (unk10)
};

// decomp: rankingScreen
struct RankingScreen {
    bool open = false;  // unk0
    int state = 0;      // unk4
    int wait = 0;       // unk8
    float fade = 0;     // unkC: the balls' and the heads'
    float fade_to = 0;  // unk10
    float lift = 0;     // unk14: 32 in the attract loop
    bool attract = false; // unk18
    bool balls = false;   // unk1C
    std::array<RankingBall, 7> letters{};
    std::array<RankingRow, 5> rows{};
    int wipe = 0, wipe_to = 0; // unk12C, unk130: the bars' width
    float bar[3] = {}, bar_to[3] = {}, line[3] = {}, line_to[3] = {};
    int difficulty = 0;
    std::uint32_t seed = 1;
};

void reset_ranking(RankingScreen& screen);                                 // decomp: ranking_screen_reset
void open_ranking(RankingScreen& screen, int difficulty, bool attract);   // decomp: init_ranking_screen
void close_ranking(RankingScreen& screen, bool now);                       // decomp: ranking_screen_close
void step_ranking(RankingScreen& screen);                                  // decomp: update_ranking_screen
void draw_ranking(Canvas& canvas, const RankingScreen& last, const RankingScreen& now, float alpha,
                  const RankingTables& tables);
// one row: place, name, floor, score and the line under it, at x, y. decomp: draw_name_entry_hud's
void draw_ranking_row(Canvas& canvas, float x, float y, int place, const NameTableRow& row, int anim);
// a row's slide, stretched on a wide window so it starts and ends past the window's edge
float ranking_slide(const Canvas& canvas, float x);
// RANK NAME FLOOR SCORE over the rows
void draw_ranking_heads(Canvas& canvas, float x, float y, float fade);
