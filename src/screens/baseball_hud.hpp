#pragma once
// Monkey Baseball's HUD: the original's sprites (bmp_bbl), each call made when the game calls for it and
// moved a step at a time: the title, the draw's text, PLAY BALL, the batter's plate, the count's lamps,
// the inning, the score, the map, STRIKE, BALL, FOUL, OUT, the hits, HOME RUN, the runs coming in, the
// scoreboard at the change, GAME SET and the result. decomp2: bb_hud.c, bb_sprite.c
#include "screens/draw.hpp"
#include "world/world.hpp"

#include <array>
#include <cstdint>

// one of bb_sprite.c's sprites; bitmap 0 is none
struct BaseballSprite {
    std::uint16_t bitmap = 0; // 0x16xx: bmp_bbl's xx; 0x00xx: game 2's common bank (the faces)
    std::uint8_t align = 4;   // textAlign: Align's order
    std::uint8_t player = 0;  // a 3P to 8P plate: drawn as words (the disc has 1P, 2P and COM)
    std::int8_t line = -1;    // a line of the draw's text, not a picture
    float x = 0, y = 0;
    float scale_x = 1, scale_y = 1;
    float opacity = 1;
    float depth = 0.1f;   // the larger, the further back
    float add = 0;        // white added, 0 to 1
    float wide_x = 320;   // where it pivots on a wide window (widescreen_translation_x)
};

struct BaseballMapSpot {
    float x = 0, z = 0;
};

inline constexpr int baseball_hud_sprites = 128;
inline constexpr int baseball_hud_calls = 0x3B;

// decomp2: struct BbHud
struct BaseballHud {
    std::array<BaseballSprite, baseball_hud_sprites> sprites;
    std::array<int, baseball_hud_calls> timers = {}; // each call's, 0 not running
    std::array<int, baseball_hud_calls> steps = {};
    int call = 0, timer = 0, step = 0; // the call being moved
    std::array<std::array<int, 2>, 13> runs = {}; // [0] the totals, then by inning; -1 not played
    std::array<int, 2> player = {};   // by side (0 bats first): 0 the computer, 1 to 8 the player
    std::array<int, 2> team = {};     // by side: the monkey
    std::array<int, 3> count = {};    // strikes, balls, outs
    int is_top = 1, inning = 1, inning_count = 9;
    int batter = 0;                   // the place in the order, from 0
    int batter_team = 0;              // the batter's monkey
    int lot_text = 0;                 // of the draw: 0-2 who stops it, 3-10 what came of it
    int lot_player = 0;               // the number in text 0's "1P"
    bool game_over = false;           // bb_judge_game_over: the out ends the game
    BaseballMapSpot ball;
    std::array<BaseballMapSpot, 7> fielders = {}; // bb_hud.c sets four
    std::array<BaseballMapSpot, 4> runners = {};
    int runner_count = 0;
    float run_scale = 1;              // bbRunScale
    // what follows the world
    int hit_timer = 0;                // after the hit the count goes and the map stays
    int fade_in = 0;                  // steps left of the fade into the half after the draw
    int bases_before = 0;             // the bases as the call came
    int hit_bases = 0;                // 1 to 3, 4 a home run
    int runs_coming = 0;              // runs the call brings in
    std::uint32_t starts = 0;         // the World::starts it is for
};

// baseball_hud_show.cpp: decomp2: bb_sprite_show, bb_sprite_draw
bool show_baseball_hud(BaseballHud& hud, int call);
void move_baseball_hud(BaseballHud& hud);
// baseball_hud_score.cpp: the score, the runs, the result
void score_show(BaseballHud& hud);
void runs_show(BaseballHud& hud);
void run_show(BaseballHud& hud);
bool run_main(BaseballHud& hud);
void final_show(BaseballHud& hud);
bool final_main(BaseballHud& hud);
// baseball_hud_board.cpp: the scoreboard, the title, the map, the draw's text
void board_show(BaseballHud& hud);
bool board_hide_main(BaseballHud& hud);
void title_show(BaseballHud& hud);
bool title_main(BaseballHud& hud);
bool title_hide_main(BaseballHud& hud);
void map_show(BaseballHud& hud);
void map_move(BaseballHud& hud);
bool map_zoom_main(BaseballHud& hud);
void lot_show(BaseballHud& hud);
void lot_set_text(BaseballHud& hud, int text);
bool lot_main(BaseballHud& hud);
bool lot_hide_main(BaseballHud& hud);
const char* baseball_lot_line(int line);
// shared by both
void make_sprites(BaseballHud& hud, int first, int count);
void free_sprites(BaseballHud& hud, int first, int count);
void flash_sprite(BaseballSprite& s, float t);
// baseball_hud.cpp: follows the game a step at a time; `before` is the world a step before
void step_baseball_hud(BaseballHud& hud, const World& before, const World& world);
void draw_baseball_hud(Canvas& canvas, const BaseballHud& hud, const World& world, int player);
