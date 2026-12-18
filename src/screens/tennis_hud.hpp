#pragma once
// Monkey Tennis's HUD: the original's sprites (bmp_tennis), each message made when the match calls for it
// and moved a step at a time: the players' plates, PLAY, the points between points, the calls, game point,
// the games and sets, change court, tie break and the match's statistics. decomp2: tn_sprite.c
#include "screens/draw.hpp"
#include "world/world.hpp"

#include <array>
#include <cstdint>

// one of tn_sprite.c's sprites; bitmap 0 is none
struct TennisSprite {
    std::uint16_t bitmap = 0; // 0x15xx: bmp_tennis's xx
    std::uint8_t align = 4;   // textAlign: Align's order
    bool flip_x = false;      // its u's swapped (change court's back)
    float x = 0, y = 0;
    float scale_x = 1, scale_y = 1;
    float opacity = 1;
    float depth = 0.1f;   // the larger, the further back
    float add = 0;        // white added, 0 to 1
    float wide_x = 320;   // where it pivots on a wide window (widescreen_translation_x)
};

inline constexpr int tennis_hud_sprites = 80;
inline constexpr int tennis_hud_kinds = 29;

// decomp2: struct TnHud
struct TennisHud {
    std::array<TennisSprite, tennis_hud_sprites> sprites;
    std::array<int, tennis_hud_kinds> timers = {}; // each message's, 0 not running
    std::array<int, tennis_hud_kinds> steps = {};
    int kind = 0, timer = 0, step = 0; // the message being moved
    int side = 0;                      // unk80: which side a message comes from or goes to
    int serving_team = 0;              // on the points' left
    int player_count = 2;              // 2 or 4
    bool doubles_7 = false;            // tn_get_pairs() == 7: 1P and COM against 2P and 3P
    std::array<int, 4> names = {};      // by slot (0, 1 a side, 2, 3 the other): 0 COM, 1 to 4 the player
    std::array<int, 4> characters = {}; // by slot
    std::array<int, 2> points = {}, prev_points = {}; // as called: 0, 15, 30, 40, 41 for advantage
    std::array<int, 2> games = {}, sets = {};
    std::array<std::array<int, 2>, 4> stats = {};
    bool points_up = false; // unk6C8: the points are up, the toss sends them away
    // what follows the world: messages asked for after some steps (the original's sequence timers)
    struct Later {
        int steps, kind;
    };
    std::array<Later, 4> later = {};
    int later_count = 0;
    std::uint32_t starts = 0; // the World::starts it is for
};

// tennis_hud_show.cpp: decomp2: tn_hud_show, tn_hud_main
bool show_tennis_hud(TennisHud& hud, int kind);
void move_tennis_hud(TennisHud& hud);
// tennis_hud.cpp: follows the match a step at a time; `before` is the world a step before
void step_tennis_hud(TennisHud& hud, const World& before, const World& world);
void draw_tennis_hud(Canvas& canvas, const TennisHud& hud, const World& world, int player);
