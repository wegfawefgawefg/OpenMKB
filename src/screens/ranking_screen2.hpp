#pragma once
// Game 2's ranking (its own ranking_screen.c): the difficulty's bars at the top and bottom, its title
// and the RANKING emblem, RANK NAME FLOOR SCORE fading in, then five framed rows sliding in from the
// right one after another, each with its place, name, floor, score and the monkey's face; out to the
// left again. Stepped once a world step by whoever shows it (the attract loop); drawn between steps.
#include "screens/draw.hpp"

#include <array>

// a row of game 2's challenge table. decomp2: struct NERankEntry
struct Ranking2Row {
    char name[8] = {};
    int monkey = 0; // apeType
    int score = 0;
    int floor = 0xFF;
    int course = 0; // 0 a floor, 1-3 the course's icon by it
    int bananas = 0, seconds = 0; // Story's
};
using Ranking2Tables = std::array<std::array<Ranking2Row, 5>, 4>; // Beginner, Advanced, Expert, Master

// decomp2: nameentry2.c g_init_rankings_to_defaults (the tables before any is won)
Ranking2Tables default_ranking2_tables();

// decomp2: struct RankingEntry
struct Ranking2Entry {
    float x = 740, to = 740;
    int wait = 0;      // delay
    int table = -1;    // the row it shows, by difficulty; -1 none (record)
    int next = -1;     // the table it goes out for (nextRecord)
};

// decomp2: rankingScreen
struct RankingScreen2 {
    bool open = false;  // active
    int state = 0;
    int wait = 0;       // timer
    float fade = 0, fade_to = 0; // opacity, targetOpacity
    bool attract = false; // flags & 1 (gameMode 5)
    bool letters = false; // lettersShown
    std::array<Ranking2Entry, 5> rows{};
    int wipe = 0, wipe_to = 0; // wipeX, targetWipeX
    int difficulty = 0;        // title
    int steps = 0;             // globalAnimTimer, for the faces
};

void reset_ranking2(RankingScreen2& screen);                                 // decomp2: ranking_screen_reset
void open_ranking2(RankingScreen2& screen, int difficulty, bool attract);   // decomp2: init_ranking_screen
void close_ranking2(RankingScreen2& screen, bool now);                       // decomp2: ranking_screen_close
void slide_out_ranking2(RankingScreen2& screen);                             // decomp2: ranking_screen_slide_out
void step_ranking2(RankingScreen2& screen);                                  // decomp2: fn_1_CEDC0
void draw_ranking2(Canvas& canvas, const RankingScreen2& last, const RankingScreen2& now, float alpha,
                   const Ranking2Tables& tables);
