#pragma once
// Game 2's skeleton player: a body's bones posed from a motion's key curves, two motions blended,
// played mirrored, and arms and legs reaching with two-bone chains. Below the world so that a mode
// can know where a bone is (the baseball bat's swing, stage/bat_swing.cpp); the view plays it for
// every ape. Blending turns with a slerp, so only unblended poses are the same on every machine.
// decomp2: ape_anim.c
#include "formats/ape2.hpp"

// a motion being played. decomp2: struct SkeletonStateSub
struct ApeTrack {
    std::uint16_t flags = 0; // 1 stops at its end, 2 has stopped
    std::uint16_t start = 0, end = 0, loop = 0; // frames
    float step = 1;
    float frame = 0;
    float frames = 0; // the motion's
    std::uint16_t loops = 0;
};

// decomp2: struct ApeMirror (a mirror table's entry: mini_futsal.c's mirrorTable for the body)
struct ApeMirror {
    std::uint8_t flags; // 1 2 4 turn x y z of where it is round, 8 0x10 0x20 its turns about x y z,
                        // 0x40 plays its own keys
    std::int8_t turn[3]; // x y z, in 45 degree steps
    std::uint16_t bone;  // whose keys it plays
};

// decomp2: struct BoneState
struct ApeBone {
    int parent = -1;
    std::uint16_t flags = 0;
    Vec3 translation;
    float distance = 0;
    Mtx rotation1, rotation2;
    Mtx mtx;
    Vec3 scale = {1, 1, 1};
    Vec3 local; // where it is on its parent
    // 0-8 this motion's channels, 9-17 the one before while they blend
    std::array<ApeKeyRun, ape_channels * 2> keys{};
    Quat blend;
};

// decomp2: struct SkeletonState
struct ApeSkeleton {
    std::uint16_t flags = 0; // 1 the motion before runs while it blends, 2 mirrored, 4 ended,
                             // 0x10 poses without moving on
    float speed = 1;
    Vec3 pos, blend_pos;
    float blend_time = 0, blend_length = 0;
    ApeTrack now, before;
    std::vector<ApeBone> bones;
    std::vector<ApeMirror> mirror;
};

// decomp2: ape_anim.c
void start_skeleton(ApeSkeleton& skeleton, const ApeSkeletonDef& def);
void start_motion(ApeSkeleton& skeleton, const ApeMotions& motions, const ApeTrack* range, int motion);
void change_motion(ApeSkeleton& skeleton, const ApeMotions& motions, const ApeTrack& range,
                   int motion, int blend, int flags);
void pose_skeleton(ApeSkeleton& skeleton, const ApeMotions& motions);
void advance_skeleton(ApeSkeleton& skeleton);
// the motion's pose `t` of the way from one frame to another, without moving on (a face between two
// expressions, a hand closing). decomp2: fn_1_10BFE8
void pose_skeleton_between(ApeSkeleton& skeleton, const ApeMotions& motions, float from, float to, float t);
