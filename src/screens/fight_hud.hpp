#pragma once
// Monkey Fight's screen: the clock, everyone's panel, the count down, the winners, the results.
#include "render/frame.hpp"
#include "screens/bomb_fuse.hpp"
#include "screens/draw.hpp"
#include "world/world.hpp"

#include <array>

// a round won, popping in
struct FightHudStar {
    float scale = 0, scale_vel = 0, target = 0;
    float turn = 0, turn_vel = 0; // in 65536ths
    float alpha = 0, target_alpha = 0;
};

// one of game 2's handicap lamps: its colour and what is added to it, 0 to 255
struct FightHudLamp {
    float base[3] = {136, 128, 128};
    float add[3] = {0, 0, 0};
};

// what a panel shows a step behind the world: the score rolls up to it
struct FightHudPanel {
    float score = 0, score_vel = 0;
    int stars = 0;
    std::array<FightHudStar, 5> star{};
    float bar_drop = 0, bar_vel = 0; // game 2's win bar, down in a sudden death
    std::array<FightHudLamp, 5> lamps{};
};

// game 1's prize-giving: each fighter's KO points and rounds won over their podium
struct FightPodiumPanel {
    FightHudPanel panel{};
    int total = 0;   // what the score springs to once the podium has been on screen
    int timer = 0;   // the stars come one each 16 steps
    bool seen = false;
};

// a winner's words flying to their place, and under game 1's the monkey's face bouncing about it.
// decomp: FightWinCard, fight_hud_win_card_main, fight_hud_kachi_zaru_main
struct FightWinCard {
    float x = 0, y = 0, to_x = 0, to_y = 0;
    float scale = 0, to_scale = 0;
    float smile = 0; // 0 to 1, through the face's frames
    float face_x = 0, face_y = 0, face_turn = 0; // the face's own, a tenth of the way after it each step
};

struct FightHud {
    std::uint8_t round = 0; // the panels were set up for
    std::uint32_t ticks = 0; // steps seen
    std::array<FightHudPanel, max_players> panels{};
    std::array<FightPodiumPanel, max_players> podiums{};
    BombSpark spark; // game 1's clock's fuse
    int last_clock = 0;
    std::array<FightWinCard, max_players> cards{};
    bool cards_out = false; // this round's end has set them going
};

// game 2's win bar and handicap gauge (fight_hud2.cpp)
void step_fight_panel2(FightHudPanel& panel, const World& world, int player, Colour colour, std::uint32_t ticks);
void draw_fight_panel2(Canvas& canvas, const FightHudPanel& panel, int need, int player, float x, float y, float size);

// after every world step
void step_fight_hud(FightHud& hud, const World& world);
// game 1's prize-giving: the counters over the podiums seen in `scene`; marks those seen
void draw_fight_podiums(Canvas& canvas, const Scene& scene, FightHud& hud, const World& world);
// one for the whole window, `alpha` of the way to the next step
void draw_fight_hud(Canvas& canvas, const FightHud& hud, const World& world, float alpha);
