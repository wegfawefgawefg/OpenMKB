#pragma once
// Monkey Baseball's bat: where it sits in the batter's hands through each motion (key frames in
// mkb2.baseball.rel), and its path through the swing worked out once from the swing motion's
// bone 2, so the world can sweep it as the original does without a skeleton of its own.
// decomp2: bb_obj.c (bb_bat_animate, bb_bat_check_ball, bb_bat_set_cylinder), bb_anim.c
#include "math/vec.hpp"

#include <array>
#include <vector>

struct GameData;

// decomp2: struct BbKey
struct BatKey {
    float time, value, slope_in, slope_out;
};

// x, y and z by key frames; 0 past the last key. decomp2: struct BbAnim
struct BatAnim {
    std::array<std::vector<BatKey>, 3> channels;
};

// the batter's motions, each a sub-entry pair of the bball MAL's state 1. decomp2: bbBatterMotions
inline constexpr int bat_motions = 7; // ready, stance, wait, swing, follow, walk, take
inline constexpr int bat_swing_motion = 3;
inline constexpr float bat_radius = 0.3f, bat_handle = 0.3f, bat_tip = 1.7f; // along its length

// one character's bat on one side of the plate (0 stands at x 1.2: the even sub-entries)
struct BatSide {
    std::array<BatAnim, bat_motions> turn;  // degrees
    std::array<BatAnim, bat_motions> place; // tenths
    // the swing motion as the MAL plays it
    float first = 1, last = 1, speed = 1;
    float meet = 1; // the frame its bat comes nearest the middle of the plate (the computer's aim)
    std::vector<Mtx> hand; // bone 2 in the ball's space, posed at each whole frame from 0 to last
    // per hundredth of a frame from 0 to last: the bat's handle and tip ends in bone 2's space
    std::vector<std::array<Vec3, 2>> path;
};

struct BatData {
    bool read = false;
    bool ok = false;
    std::array<std::array<BatSide, 2>, 4> sides; // AiAi, MeeMee, Baby, GonGon
    BatAnim lot_eye, lot_target; // the draw's camera flight. decomp2: bbLotEye, bbLotTarget
};

// read when first asked for
const BatData& bat_data(GameData& data);
// x, y and z at a time. decomp2: bb_anim_get
Vec3 bat_anim_value(const BatAnim& anim, float time);
// the bat's place on bone 2 at a frame of a batter motion. decomp2: bb_bat_animate
Mtx bat_in_hand(const BatSide& side, int motion, float frame);
