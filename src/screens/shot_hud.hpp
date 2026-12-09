#pragma once
// Monkey Shot's HUD: every player's corner (score, bullets), their sights over the one shared view,
// the course's name, the clock and the results. decomp2: shooting_sprite.c
#include "screens/draw.hpp"

#include "world/world.hpp"

#include <array>

// `shown`: each player's score as the HUD counts it in, the pop-ups' points as they land (the view's)
void draw_shot_hud(Canvas& canvas, const World& world, int player, float alpha,
                   const std::array<int, max_players>& shown);
