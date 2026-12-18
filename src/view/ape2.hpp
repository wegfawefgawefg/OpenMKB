#pragma once
// Game 2's monkeys ("apes"): a character's files and models, and one ape's state, stepped once a
// world step, posed by its motion state machine and drawn. decomp2: new_ape.c, ape_anim.c, ape_mal.c
#include "formats/ape2.hpp"
#include "formats/ape2_skeleton.hpp"
#include "formats/model.hpp"
#include "render/frame.hpp"

#include <array>
#include <string>
#include <vector>

struct Disc;
struct Renderer;

// what a scene's apes share, loaded once a character. decomp2: g_load_mal_files_from_disc
struct ApeCharacter {
    bool loaded = false; // or tried to
    int chara = -1;
    int scene = 0;  // the motion set: futsal's 21 (scene_names)
    ApeSkeletonDef skeleton;
    ApeMotions body;                  // %s_<scene>.mta, or %s_main.mta
    std::vector<std::string> hands;   // the names in %s_hand.mta
    ApeMal common, own;               // %s_common.mal, %s_<scene>.mal
    std::vector<int> sub_motion;      // each sub-entry's body motion: the common's, then own's
    int open_hand = 0;                // the hand motion that is a flat hand, + 1 (unk218)
    // models: %s_<lod>.gma at one detail, with copies of the body in each shirt colour
    ModelId first = -1;
    std::vector<std::string> model_names;
    std::vector<int> shirts; // the body's copy in %s_rep.tpl's colour n is first + shirts[n]
    int detail = 2;
    std::vector<int> part_models;           // each of the detail's parts' (ape2_draw.cpp), -1 none
    std::vector<std::vector<Mtx>> rest;     // each part's skin at rest, inverted
    std::array<int, 9> face_models{};       // by expression
    std::array<int, 15> eye_models{};       // through a blink
    std::array<int, 4> hand_models{};       // left fist, left flat, right fist, right flat
    // the high details' (0, 1) face, hands and Dr. Bad-Boon's tail: skeletons that motions pose.
    // decomp2: s_faceFiles, s_handrFiles, s_handlFiles, s_tailFiles
    ApeSkeletonDef face_skeleton, left_hand_skeleton, right_hand_skeleton, tail_skeleton;
    ApeMotions face_motions, hand_motions, tail_motions;
    int closed_hand = 0;  // the hand motion of a fist (unk064)
    int tail_default = 0; // MAD_TAIL_Default (unk066)
};

// a part's key pair now (decomp2: ApeMotionSlot)
struct ApeSlot {
    std::uint32_t from = 0, to = 0;
    float t = 0;
    std::uint16_t flags = 0;
};

struct Ape {
    bool used = false;
    int chara = 0;
    int shirt = 0; // 0 its own, n: %s_rep.tpl's picture n - 1
    ApeSkeleton body;
    std::vector<Mtx> last_bones; // the step before, to draw between
    // the state machine: common states, then the scene's from 100
    int state = 0;
    std::vector<std::uint16_t> state_sub; // each state's sub-entry
    std::vector<std::uint16_t> sub_flags; // each sub-entry's flags (the common's, then the scene's)
    std::array<ApeMalKey, 5> key_before{}, key_after{};
    // what is asked for and what it is in. decomp2: Ape unk068/unk06C/unk070, scene_id,
    // g_smth_with_scene, unk07C
    int ask_scene = 0, ask_state = 0, ask_sub = 0;
    int scene = -1, now_state = -1, now_sub = -1;
    std::uint32_t flags = 0; // 1 standing, 0x2000 the motion has ended
    float ask_blend = -1;    // float_0x60
    float ask_frame = -1;    // float_0x214
    // what the parts show: face expression, hands (fist under 0.5, flat over), ears in degrees
    int face = 0;
    std::array<ApeSlot, 2> hands{};
    float ears[2] = {0, 0};
    int blink = 0; // 14 to 0
    std::uint32_t luck = 1; // the blinks' dice
    // at the high details. decomp2: g_face_component, g_handl/g_handr_component, g_tail_component,
    // motionSlots, g_handl_short/g_handr_short, some_flag, unk092, unk0A4
    ApeSkeleton face_bones, tail_bones;
    std::array<ApeSkeleton, 2> hand_bones; // left, right
    ApeSlot face_shown{0xFFFFFFFF, 0xFFFFFFFF, -1, 0};
    std::array<ApeSlot, 2> hands_shown{};
    std::array<std::uint32_t, 2> hand_motion{};
    std::array<std::uint16_t, 2> hand_flags{};
    std::uint32_t tail_motion = 0xFFFFFFFF;
    std::uint16_t tail_flags = 0;
    bool teeter = false; // its ball is at an edge
    // which parts are drawn (ape2_draw.cpp ape_part_shown), as a scene's PARTS and TEXTURES set them.
    // decomp2: flag2 (parts hidden: 2 type 14, 4 type 17, 8 type 18, 0x10 type 19), flag3 (0 type 10,
    // else 2/4/8 types 11/12/13), flag4 (2/4/8/0x10 types 20-23, 0x20 type 15, 0x40 type 16; nothing sets it)
    std::uint32_t hidden_parts = 0, textures = 0, extra_parts = 0;
    // where it is drawn: the last step's facing is kept by whoever poses it, before setting this step's
    Quat facing = {0, 0, 0, 1}, last_facing = {0, 0, 0, 1};
    Vec3 pos;
};

// a scene's apes' files: one per character it uses
struct ApeCast {
    std::array<ApeCharacter, 4> characters; // AiAi, MeeMee, Baby, GonGon
};

// a character read by read_ape_character, not yet put up
struct ApeRead {
    ApeCharacter files;
    ModelSet set;
    bool okay = false;
};

// the same in two halves: all but the models' upload, touching nothing but the disc (any thread),
// then `set` put up on the frame's thread
bool read_ape_character(ApeCharacter& out, ModelSet& set, const Disc& disc, int chara, int scene, int detail,
                        bool small);
void upload_ape_character(ApeCharacter& out, const ModelSet& set, Renderer& renderer);
// of the character's models, the one whose name holds `name` (the whole name first), in model_names; -1 none
// decomp2: fn_1_10F79C
int ape_model_named(const ApeCharacter& files, const char* name);
// decomp2: load_ape (the files and models); detail 0-3 (h m l l), `small` the "s" models
void load_ape_character(ApeCharacter& out, const Disc& disc, Renderer& renderer, int chara,
                        int scene, int detail, bool small);
// decomp2: load_ape, g_init_mtas, g_load_ape_mals
void start_ape(Ape& ape, const ApeCharacter& files, int shirt);

// the requests the modes make. decomp2: fn_1_1132D0
void ape_ask(Ape& ape, const ApeCharacter& files, int scene, int state, int sub);
// decomp2: fn_1_11355C
void ape_set_speed(Ape& ape, float speed);
// decomp2: fn_1_1135E8
float ape_frame(const Ape& ape);
// decomp2: fn_1_11360C: the frame the next step starts from
void ape_ask_frame(Ape& ape, float frame);
// decomp2: fn_1_113614: a state's motion's length in frames
float ape_motion_frames(const Ape& ape, const ApeCharacter& files, int scene, int state, int sub);
// decomp2: fn_1_113768: blend into the next motion over so many frames
void ape_ask_blend(Ape& ape, float frames);
// decomp2: fn_1_11465C, fn_1_1146A4
bool ape_in_state(const Ape& ape, int scene, int state);
bool ape_in_sub(const Ape& ape, int sub);
// decomp2: g_get_ape_flag: the flags of the sub-entry it is in
std::uint16_t* ape_sub_flags(Ape& ape, const ApeCharacter& files); // nullptr: none
// decomp2: g_init_some_handl_component_stuff with a mirror table
void ape_set_mirror_table(Ape& ape, std::span<const std::uint32_t> table);
void ape_set_mirrored(Ape& ape, bool mirrored);
// one step. decomp2: ape_skel_anim_main (g_ape_anim_body)
void step_ape(Ape& ape, const ApeCharacter& files);

// a body bone in the world, `part` of the way from the last step: the matrix's place is where it
// is. The four's body bones (skel.ska): 0 hips, 3 neck, 8 left hand, 12 right hand, 18 right foot, 23 left
Mtx ape_bone_place(const Ape& ape, const Mtx& place, int bone, float part);
// after step_ape: the head turns toward `point`, a few degrees a step, if its motion lets it look.
// `look` and `look_rest` are kept between steps (start: {0, 0, -1}, false); `turn` its facing.
// decomp2: ape_lod.c ape_face_dir
void ape_face_dir(Ape& ape, const ApeCharacter& files, Vec3& look, bool& look_rest, const Mtx& turn, Vec3 ape_pos,
                  Vec3 point);
// decomp2: g_draw_ape. `place` puts the ape in the world (its position, size and facing)
void draw_ape(const Ape& ape, const ApeCharacter& files, const Mtx& place, float part, Scene& scene);
