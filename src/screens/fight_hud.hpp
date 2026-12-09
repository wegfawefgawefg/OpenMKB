#pragma once
// Monkey Fight's screen: the clock, everyone's panel, the count down, the winners, the results.
#include "screens/draw.hpp"
#include "world/world.hpp"

#include <array>

// a round won, popping in
struct FightHudStar {
    float scale = 0, scale_vel = 0, target = 0;
    float turn = 0, turn_vel = 0; // in 65536ths
    float alpha = 0, target_alpha = 0;
};

// what a panel shows a step behind the world: the score rolls up to it
struct FightHudPanel {
    float score = 0, score_vel = 0;
    int stars = 0;
    std::array<FightHudStar, 5> star{};
};

struct FightHud {
    std::uint8_t round = 0; // the panels were set up for
    std::array<FightHudPanel, max_players> panels{};
};

// after every world step
void step_fight_hud(FightHud& hud, const World& world);
// one for the whole window, `alpha` of the way to the next step
void draw_fight_hud(Canvas& canvas, const FightHud& hud, const World& world, float alpha);
