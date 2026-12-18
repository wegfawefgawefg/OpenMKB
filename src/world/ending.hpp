#pragma once
// Game 1's ending (ending.c, ending_camera.c's aims): after a course, the monkey on the ending stage
// (198). Beginner: a banana floats down and the monkey, dropped from above, takes it and talks, then
// floats off. Advanced: the monkey rises from the floor in its ball, breaks out of it three times
// over, talks, flies away under falling bananas. Expert: the four float down to the island, the
// player's one talks, bananas fall. It is code, not scene files: the states, the monkeys and the
// camera's aims are here; the bananas, sparkles and the camera that follows the aims are the view's
// (view/ending_view.cpp), the speech box the HUD's (screens/ending_screen.cpp).
#include "math/vec.hpp"

#include <cstdint>

inline constexpr int ending_stage = 198;
inline constexpr int ending_song = 68;

enum class EndingKind : std::uint8_t { beginner, advanced, expert };

// decomp: endingFuncs, by number: two a scene (init, main)
enum class EndingState : std::uint8_t {
    start = 0,
    beginner_intro = 1,
    beginner_dialogue = 3,
    beginner_end = 5,
    advanced_intro = 7,
    advanced_dialogue = 9,
    advanced_end = 11,
    expert_intro = 13,
    expert_dialogue = 15,
    expert_fall_banana = 17,
    expert_house = 19,
    expert_walk_in = 21,
    expert_break_in = 23,
    expert_end = 25,
    expert_ape_camera = 27,
    expert_gorilla_camera = 29,
    end = 31,
    done = 32,
};

// one of the four monkeys. decomp: struct EndingSceneCharacter
struct EndingActor {
    Vec3 pos;
    Vec3 vel;
    Vec3 look;                // unk74: what it faces when `looks` is 2
    std::int16_t turn[3];      // unk30: x y z
    std::int16_t ball_turn[3]; // unk58, unk5A, unk5C: its ball's
    std::int16_t timer;
    std::int16_t frame;     // the motion's, from 1 (u_currKeyframe)
    float fraction;         // through that frame
    std::int8_t state;
    std::int8_t motion;      // unk8: what it asks for
    std::int8_t next_motion; // unkA: -1 none
    std::int8_t playing;     // unk9C: what it is in, -1 none
    std::int8_t ball;        // unk56: its ball's colour, -1 none
    std::uint8_t monkey;     // 0-3, 0xFF not there
    std::uint8_t flags;      // ending_actor_*
    std::uint8_t looks;      // unk70: 1 at the camera, 2 at `look`
    std::uint8_t held;       // chara->model: the banana in its hand, ending_held_*
    std::uint8_t pad[3];
};
inline constexpr std::uint8_t ending_held_none = 0;
inline constexpr std::uint8_t ending_held_aiai = 1;    // AIAI_BNN on joint 10
inline constexpr std::uint8_t ending_held_meemee = 2;  // GAL_BNN on joint 15
inline constexpr std::uint8_t ending_actor_hidden = 1;    // ape flag 0x20
inline constexpr std::uint8_t ending_actor_once = 2;      // 0x1000: stops at the motion's end
inline constexpr std::uint8_t ending_actor_stopped = 4;   // 0x2000
inline constexpr std::uint8_t ending_actor_shadows = 8;   // unk36 & 1: its joints' shadows

// where the camera goes and looks. decomp: struct SomeBigEndingStruct_sub (unkAA54)
struct EndingAim {
    std::uint8_t eye_mode;  // unk0: 0 at `eye`, 1 eased to it, 2 at an actor's joint, 3 held where it is
    std::uint8_t look_mode; // unk2: the same, for what it looks at
    std::uint8_t eye_actor, eye_joint;   // unk1C, unk1E
    std::uint8_t look_actor, look_joint; // unk44, unk46
    std::uint8_t cuts;  // the camera is placed afresh when this changes (camera->subState = 0)
    std::uint8_t drag;  // 1: a held eye is eased to (unk0 1), and its velocity slows 0.99 a step
    // a straight glide the view works out from what only it knows (the camera, a joint), from
    // `glide_at` (Ending::steps) over `glide_steps`: ending_glide_*
    std::uint16_t glide_at;
    std::uint8_t glide_steps;
    std::uint8_t glide;
    Vec3 eye, eye_vel;  // unk4, unk10
    Vec3 eye_at;        // unk20: from the joint
    Vec3 look, look_vel; // unk2C, unk38
    Vec3 look_at;        // unk48
};
inline constexpr std::uint8_t ending_glide_none = 0;
inline constexpr std::uint8_t ending_glide_look = 1;    // look: from the camera's look to `look`
inline constexpr std::uint8_t ending_glide_out = 2;     // eye: from the camera's, out and up (gorcam's end)
inline constexpr std::uint8_t ending_glide_face = 3;    // eye: from `eye` to before the leader's face (apecam)

// the house dropped on the island, its door the wall piece (Expert). decomp: ending_hgate_*, unkAA04
struct EndingGate {
    Vec3 pos;       // unk8: STONE_GATE's
    Vec3 wall;      // unk20: WALL_PARTS'
    Vec3 wall_vel;  // unk2C
    Vec3 shake;     // unk44
    std::int16_t turn[3]; // unk38, unk3A, unk3C: the wall's x y z
    std::int16_t spin[3]; // unk3E, unk40, unk42
    std::int16_t timer;   // unk4
    std::uint8_t state;   // unk2: 0 none, 1-2 falling, 3 down, 4-5 knocked, 6 flying off
    std::uint8_t pad;
};

// decomp: struct EndingWork, endingInfo, modeCtrl's timers
struct Ending {
    EndingAim aim;
    EndingActor actors[4];
    float seconds;    // unk0: counts while flags & 2
    float face;       // unkAAA8: the face close-up over the picture, 0-1
    float face_side;  // unkAAAC: where its camera is beside the face
    std::uint16_t steps;
    std::uint16_t page_at; // steps when this page of the speech opened
    std::int16_t timer;    // modeCtrl.submodeTimer
    std::int16_t talk;     // the actor's unk38: steps to its next murmur
    EndingKind kind;
    EndingState state;
    std::uint8_t next_state; // 0xFF none
    std::uint8_t flags;      // endingInfo.flags
    std::uint8_t wait;       // modeCtrl.unk18: steps before A turns the page
    std::uint8_t line;       // unkAACC: the next line to show
    std::uint8_t lines;      // left to show
    std::uint8_t page_lines; // on this page
    std::uint8_t box;        // the speech box: 0 none, 1 open, 2 closing
    std::uint8_t talker;     // whose speech: an actor
    std::uint8_t murmurs;    // unk3A
    std::uint8_t banana;     // the banana handed over: 0 none, 1 floating down, 2 held
    EndingGate gate;
};
inline constexpr std::uint8_t ending_flag_house = 1;   // the house's bananas are out
inline constexpr std::uint8_t ending_flag_seconds = 2; // `seconds` counts
inline constexpr std::uint8_t ending_flag_door = 4;    // the door swings open
inline constexpr std::uint8_t ending_flag_cheer = 0x10; // apecam: their cheers sound
inline constexpr std::uint8_t ending_flag_face = 0x20;  // the face close-up over the picture

// decomp: dialogueVoices and the lines' counts (ending_dialogue.c characterDialogues)
int ending_line_count(int monkey, EndingKind kind);
