#pragma once
// Game 1's monkey skeletons and motions: test/motskl.bin, test/motdat.lz and test/motinfo.lz, and
// the hands' tables inside the program.
#include "math/mtx.hpp"

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

enum class Monkey : std::uint8_t { aiai, meemee, baby, gongon };
inline constexpr int monkey_count = 4;

inline constexpr int body_bones = 28;
inline constexpr int hand_bones = 17;
// the files' turns are in radians
inline constexpr float radians_to_angle = 10430.378f;

// the body's bones that code asks for
enum Bone : int {
    bone_root = 0,
    bone_chest = 1,
    bone_head = 5,
    bone_left_hand = 10,
    bone_right_hand = 15,
};

// a point of a curve
struct MotionKey {
    float frame;
    float value;
    float slope_in, slope_out; // a second
};

// a curve: a run of MotionSet::keys. No keys is 0 all along
struct MotionChannel {
    std::uint32_t first_key = 0;
    std::uint32_t key_count = 0;
};

struct Motion {
    int frames = 0; // the first is frame 1
    // x, y, z of where the bone reaches for, then its turns about x, y, z
    std::array<std::array<MotionChannel, 6>, body_bones> channels;
};

// where each bone starts on its parent
struct Skeleton {
    std::array<Vec3, body_bones> body;
    std::array<Vec3, hand_bones> hands[2]; // left, right
    Mtx pelvis_turn;
};

// a motion a monkey can be in, and how it goes into and out of it
struct MotionChoice {
    float speed_limit; // for going faster than this there is another choice after it
    bool last;         // of those picked by speed
    int motion;
    int blend_frames;  // to come into it
    float rate;        // frames a step
    int loop_frame;    // goes round to this frame
    int face;          // its first FaceKey; 0 for none
    bool looks;        // the head turns to what is worth looking at
    bool finishes;     // plays to its end before another takes over
    bool runs_on;      // keeps moving while the next one blends in
    bool keeps_stride; // starts as far through as the one before was
};

// the groups of choices
enum class MotionGroup : std::uint8_t {
    move,   // by speed, standing still to flat out
    idle,   // by how long
    act,    // teetering, three speeds in each of four directions; then single ones
    fall,   //
    tumble, // hit hard, by speed
    goal,   // two for each fifth of the time left: the dance, the leap
    pose,   // the selection screen's
    mini,   //
    select, //
    sad,    // time over
    target, // Monkey Target's, in the open ball
    golf,   // Monkey Golf's: the swings
    commend, // the prize-giving's, by rank (decomp's group 10, at 0x400 in each monkey's table)
    count
};

// a face or an ear changing during a motion
struct FaceKey {
    int kind; // of face
    int frame;
    int value;
    int next;      // the same part's next FaceKey; 0 for none
    int part;      // 0 the face, 1 and 2 the hands, 3 and 4 the ears
    int next_part; // the motion's next part's first FaceKey; 0 for none
};

// what the fingers do during a motion
struct HandCue {
    enum Kind : std::uint8_t {
        end,
        play_right,
        play_left,
        play_both,
        close_right,
        close_left,
        close_both
    };
    Kind kind;
    int frame;
    int value;  // play: the hand motion. close: the frame it's done by
    int amount; // play: 1 to run by itself, 0 to be set by `close`. close: how far through, percent
};

struct MotionSet {
    std::vector<Motion> motions; // by the disc's numbers, from 1
    std::vector<MotionKey> keys;
    std::array<Skeleton, monkey_count> skeletons;
    std::vector<MotionChoice> choices; // motion_choice finds one
    std::vector<FaceKey> face_keys;
    std::vector<HandCue> hand_cues;
    std::vector<int> first_hand_cue; // by motion; -1 for none
};

// the hands' tables in the program (disc_read_program)
inline constexpr std::uint32_t hand_tables_address = 0x80114F78;
inline constexpr std::size_t hand_tables_size = 0x2834;

bool load_motions(std::span<const std::uint8_t> skeletons, std::span<const std::uint8_t> motions,
                  std::span<const std::uint8_t> choices, std::span<const std::uint8_t> hand_tables,
                  MotionSet& out, std::string& error);

const MotionChoice& motion_choice(const MotionSet& set, Monkey monkey, MotionGroup group,
                                  int index);

// every bone in the monkey's own space at a time in frames (from 1, with a fraction)
void pose_body(const MotionSet& set, Monkey monkey, int motion, float frame,
               std::array<Mtx, body_bones>& bones);
// a hand's, on its bone_left_hand or bone_right_hand; motion 0 is at rest
void pose_hand(const MotionSet& set, Monkey monkey, bool right, int motion, float frame,
               std::array<Mtx, hand_bones>& bones);

// each bone's turn, where it is on the bone above it, and where the root is: what a blend starts at
struct PoseParts {
    std::array<Quat, body_bones> turns;
    std::array<Vec3, body_bones> places;
};
void pose_to_parts(const std::array<Mtx, body_bones>& bones, PoseParts& out);
// `part` of the way from `from` to the pose that is in `bones`
void blend_pose(const PoseParts& from, float part, std::array<Mtx, body_bones>& bones);
// `part` of the way from one turn to the other. decomp: mathutil_quat_slerp
Quat slerp(const Quat& from, const Quat& to, float part);
