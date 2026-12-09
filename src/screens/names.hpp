#pragma once
// Friends' names over their balls, and arrows at the edge to those out of sight.
#include "screens/draw.hpp"

struct State;

// in one of the frame's scenes, as `player` sees it; the canvas' rect is the scene's
void draw_names(const State& state, Canvas& canvas, const Scene& scene, int player, float alpha);
