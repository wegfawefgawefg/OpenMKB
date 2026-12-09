#pragma once
// World 10, Dr. Bad-Boon's base: its background's teal light. decomp2: bg_electric_*
#include "render/frame.hpp"

inline constexpr int base_theme = 23;

// The background's light turned about y and its ambient pulsing, `ticks` steps of the background's
// clock in. decomp2: bg_electric_tick, bg_electric_disp
void light_base(float ticks, Light& sun, Colour& ambient);
