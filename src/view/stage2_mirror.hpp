#pragma once
// Game 2's flat mirrors (stage2_mirror.cpp) and the wavy mirror's numbers. decomp2: rend_efc_mirror.c
#include "view/stage2_view.hpp"

struct View;
struct EffectViewer;

// the stage file's reflective models, a group's each (touches nothing but the disc)
std::vector<StageMirror2> read_mirrors2(const Disc& disc, int stage);
// while one of them is in view: the stage drawn reflected into a picture, then the models showing it
// from the screen. `aspect` the view's width over height
void draw_stage2_mirrors(View& view, const Stage& stage, const World& last, const World& world, int player,
                         const Mtx& untilt, float part, float aspect, const EffectViewer& seen, Scene& scene);

// the wavy mirror's alpha (0 to 1) and the height of the level plane it reflects about, by stage: 138-140
// Monkey Boat's courses (140 adds the player's water level), 159 Bowling 2's lane. decomp2:
// rend_efc_wavy_mirror_init, make_wavy_mirror_texture
float wavy_mirror_alpha(int stage);
float wavy_mirror_height(int stage);
