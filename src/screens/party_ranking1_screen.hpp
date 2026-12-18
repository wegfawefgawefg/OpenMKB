#pragma once
// Game 1's party ranking on screen: the game's backdrop, its frame and title, the headings, the five rows
// with this machine's players' new ones typed into, and the help bar. decomp: mini_ranking.c
// mini_ranking_draw_bg, mini_ranking_draw_bowling and the row pieces they call
#include "render/frame.hpp"

#include <array>

struct Canvas;
struct World;

struct Ranking1Row {
    char name[4];
    int ball;
    int value, floor, extra;
    int owner; // the world's player whose row this is on this machine, -1 none
};

struct Ranking1Shown {
    std::array<Ranking1Row, 6> rows{};
    int mode = 0;
    TextureId backdrop = no_texture; // spr_bg's picture for the mode, read the first time
    int backdrop_of = -1;            // which picture it is
};

void draw_party_ranking1(Canvas& canvas, Ranking1Shown& shown, const World& world);
