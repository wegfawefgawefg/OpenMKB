#pragma once
// The frame rate in the bottom right corner, when the Video page's Show FPS is on.
#include "frame_pace.hpp"
#include "screens/draw.hpp"

void draw_frame_meter(Canvas& canvas, const FramePace& pace);
