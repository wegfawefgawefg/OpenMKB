#pragma once
// Monkey Shot's bosses on their skeletons (ape/kumo.skl, tako.skl, lion.skl): which motion plays and where in
// it, in the world; the bones posed from that, the same on every machine (our trig, no libm), so shots meet
// the spheres on the bones where they are drawn. decomp2: shooting_motion.c, ape_anim.c
#include "math/vec.hpp"

#include <cstdint>
#include <string_view>
#include <vector>

struct ApeMotions;
struct ShotSkeleton;
struct ShotSkelPart;

#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic error "-Wpadded"
#endif

// decomp2: struct SkeletonStateSub, the boss's (shBossSkel->g_skeleton_state_subA_1)
struct BossMotion {
    float frame;        // unkC
    float end;          // unk10: the motion's frames
    float speed;        // unk8, set each step from the boss's motion speed
    float before_frame; // the motion it blends away from, held where it was
    float blend_time, blend_length;
    std::int16_t motion; // -1 none
    std::int16_t before; // -1 none
    std::uint16_t loops; // unk14: it has come round
    std::uint8_t pad[2];
};

#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

// decomp2: sh_motion_play_name (g_unk_ape_anim1 with no range: from frame 1, looping)
void play_boss_motion(BossMotion& motion, const ApeMotions& motions, std::string_view name, int blend);
// decomp2: g_unk_ape_anim2 (after posing)
void advance_boss_motion(BossMotion& motion);
// decomp2: MOTION_ENDED: the next step goes past the end
bool boss_motion_ended(const BossMotion& motion);
// the bones in the boss's space; empty without the files. decomp2: fn_1_10BE3C (pose and blend)
void pose_boss(const ShotSkeleton& skeleton, const BossMotion& motion, std::vector<Mtx>& bones);
// a bone's matrix as the drawing and the hit spheres use it: scaled `size` (20 kumo and lion, 10 tako),
// moved to the part's place, the bone, then 0.1. decomp2: sh_boss_draw
Mtx boss_part_place(const Mtx& place, const std::vector<Mtx>& bones, const ShotSkelPart& part, float size,
                    bool place_first);

// decomp2: mathutil_quat_mult, quat_slerp, g_math_quat_smth2 (a times b's inverse)
Quat boss_quat_times(Quat a, Quat b);
Quat boss_quat_slerp(Quat a, Quat b, float t);
Quat boss_quat_undo(Quat a, Quat b);
// decomp2: g_math_unk8: the spin a ball of radius r rolling at `vel` over `up` gets
Quat boss_quat_roll(float r, Vec3 vel, Vec3 up);
// decomp2: mathutil_mtxA_to_euler_yxz's y
Angle boss_turn_y_of(const Mtx& m);
// decomp2: mathutil_mtxA_rotate_y_sin_cos and the x and z ones: m = m * the turn
void turn_y_sc(Mtx& m, float s, float c);
void turn_x_sc(Mtx& m, float s, float c);
void turn_z_sc(Mtx& m, float s, float c);
