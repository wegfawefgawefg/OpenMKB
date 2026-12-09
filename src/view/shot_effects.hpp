#pragma once
// What Monkey Shot's two effect files share. decomp2: shooting_effect.c
#include "view/shot_view.hpp"

// decomp2: shooting_mode.c, each course's effect models (lbl_15_bss_68, 6C, 70, 24, 60, 64, 80, 90)
struct ShotFxModels {
    int hit, hit_glow, puff;
    int wave;   // where a wave comes from
    int digits; // 0 to 9
    int times2; // the doubled score's mark
    int spark;  // a spark in each of the four players' colours
    int ring;   // the sight's ring, the boss's gather and shock
};
inline constexpr ShotFxModels shot_fx_models[3] = {
    {25, 19, 18, 13, 89, 99, 114, 118},
    {191, 185, 37, 0, 73, 83, 208, 212},
    {21, 15, 14, 10, 113, 123, 139, 158},
};

inline constexpr int shot_fps = 60; // the original's FPS

float shot_fx_random01(std::uint32_t& seed);
// a model facing the camera at `pos` (mathutil_mtxA_sq_from_identity)
Mtx shot_fx_facing(const Scene& scene, Vec3 pos, const Mtx& to_world);
void add_shot_fx(Scene& scene, ModelId model, const Mtx& m, float alpha, Colour tint, bool on_top);
