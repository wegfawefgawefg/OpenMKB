#pragma once
// game 2's focus blur over a scene: its picture as drawn, four taps shifted left, right, up and down,
// averaged and laid over at 3/4. decomp2: rend_efc_focus_draw
#include "render/frame.hpp"

// `blur`: the shift, in pixels of the original's 640 by 448
void add_focus_blur(Scene& scene, float blur);
