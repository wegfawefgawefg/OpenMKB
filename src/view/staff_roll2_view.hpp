#pragma once
// Game 2's staff roll as it is seen (world/staff_roll2.hpp has the rolls).
#include "render/frame.hpp"
#include "world/world.hpp"

// false when it isn't up. decomp2: the camera staff_roll.c moves (currentCamera's eye and lookAt)
bool staff_roll2_camera(const World& last, const World& world, int player, float alpha, Mtx& camera);
// `stage_first` the stage's model 0 (its letters), `common` init/common.gma's
void draw_staff_roll2_view(ModelId stage_first, ModelId common, const World& last, const World& world, int player,
                           float alpha, Scene& scene);
