#pragma once
// The invader as a red phantom: tinted see-through red with a glow, red mist trailing it, gathering
// as it arrives and bursting as it leaves (docs/features.md "Invasions").
#include "view/effects.hpp"
#include "world/world.hpp"

// how a player's monkey and ball look: false for anyone but the invader
bool phantom_look(const World& world, int player, Colour& tint, Colour& glow);
// after every world step, with the other effects
void step_phantom_mist(Effects& effects, const World& world);
