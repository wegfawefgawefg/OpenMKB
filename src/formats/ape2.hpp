#pragma once
// Game 2's monkeys ("apes"): body skeletons (ape/skel.ska), motion archives (ape/%s_<scene>.mta) and
// the motion state machines (ape/%s_common.mal, ape/%s_<scene>.mal). decomp2: new_ape.c,
// ape_anim.c, ape_archive.c, ape_mal.c
#include "math/mtx.hpp"

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// game 2's characters, in its own order (chara_names)
inline constexpr int ape_characters = 17;
extern const char* const ape_character_names[ape_characters];
// the motion sets, by scene number: 1 "main", 21 "futsal", ... (decomp2: scene_names)
inline constexpr int ape_scenes = 43;
extern const char* const ape_scene_names[ape_scenes];
int ape_scene_number(std::string_view name); // -1 for none

// a motion channel's key: Hermite (flags & 3 == 0) or straight (1) to the next
struct ApeKey {
    std::uint16_t flags;
    std::uint16_t frame;
    float value;
    float slope_in, slope_out; // per 30 frames
};

// a run of ApeMotions::keys; no keys leaves the channel as it is
struct ApeKeyRun {
    std::uint32_t first = 0;
    std::uint16_t count = 0;
};

// channels of a bone: 0-2 scale x y z, 3-5 turn x y z (degrees), 6-8 where it is x y z
inline constexpr int ape_channels = 9;

struct ApeMotion {
    int frames = 0;
    std::vector<std::array<ApeKeyRun, ape_channels>> bones;
};

// a motion archive, its motions by name
struct ApeMotions {
    std::vector<std::string> names;
    std::vector<ApeMotion> motions;
    std::vector<ApeKey> keys;
};

struct ApeBoneDef {
    int parent; // -1 for none
    std::uint16_t flags; // 1 reaches for where its keys say (two-bone chain), 2 the chain's top,
                         // 8 the chain bends the other way, 0x10 its length is fixed
    Mtx rotation1, rotation2; // before its turn keys; in their place when it has none
    Vec3 translation;         // from its parent
    std::string name;
};

struct ApeSkeletonDef {
    std::vector<ApeBoneDef> bones;
};

// a key of a state machine's track: what a part (face, hand, ear) does from a body frame on
struct ApeMalKey {
    std::uint16_t flags; // 4 holds the key before; 2 a hand's motion runs by itself
    std::uint16_t frame;
    std::int16_t weight; // x 10000
    std::uint8_t slot;
    std::uint32_t value; // a name's place in the names; the view turns it into a number
};

struct ApeMalTrack {
    std::uint8_t count = 0;
    std::uint16_t first = 0; // in the file's keys
};

// one body motion of a state and how it is played
struct ApeMalSub {
    std::uint16_t flags; // 1 starts at the same point of its length as the motion before, 2 the
                         // one before keeps running while it blends, 8 isn't cut off before its
                         // end, 0x10 loops
    std::uint8_t blend;  // frames; 0 cuts
    std::uint16_t first_frame, last_frame, loop_frame;
    float speed;
    std::uint32_t motion_name; // in the names
    std::uint32_t flag_name;
    int first_track;           // in ApeMal::tracks, slots of them
};

struct ApeMalState {
    std::string name;
    int first_sub;
    int sub_count;
};

struct ApeMal {
    int slots = 0; // 5: face, right hand, left hand, tail or left ear, right ear
    std::vector<ApeMalState> states;
    std::vector<ApeMalSub> subs;
    std::vector<ApeMalTrack> tracks;
    std::vector<ApeMalKey> keys;
    std::vector<char> names;
};

// decomp2: ape_archive_offsets_to_pointers, fn_1_10DFDC
bool read_ape_archive(std::span<const std::uint8_t> file, std::vector<std::string>& names,
                      std::vector<std::uint32_t>& offsets, std::string& error);
// decomp2: g_table_index
int ape_name_index(const std::vector<std::string>& names, std::string_view name);
bool load_ape_skeletons(std::span<const std::uint8_t> ska, std::vector<ApeSkeletonDef>& out,
                        std::string& error);
// one lone skeleton file (ape/kumo.skl)
void load_ape_skeleton(std::span<const std::uint8_t> skl, ApeSkeletonDef& out);
bool load_ape_motions(std::span<const std::uint8_t> mta, ApeMotions& out, std::string& error);
bool load_ape_mal(std::span<const std::uint8_t> mal, ApeMal& out, std::string& error);
// a name in a state machine's names
std::string_view ape_mal_name(const ApeMal& mal, std::uint32_t at);
// the frames of the body motion of a state's sub-entry: `state` of the common MAL for scene 0, of the
// scene's own MAL otherwise; 1 when there is none. decomp2: fn_1_113614
int ape_state_frames(const ApeMotions& body, const ApeMal& common, const ApeMal& own, int scene, int state, int sub);
