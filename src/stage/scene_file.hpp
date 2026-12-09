#pragma once
// Game 2's story scenes: a chapter's file (scnplay/scndat_*.bin) holds its scenes, each a list of
// objects whose ten channels (on, position, turn, size) are keyed over the scene's frames.
// decomp2: scnplay.c load_scene_data, g_parse_scene_data, scn_joints_load_channels; mot_joint.c
#include "math/vec.hpp"
#include "math/mtx.hpp"

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

// decomp2: SCNOBJ_*
enum class SceneObjectKind : std::uint16_t {
    model,       // a stage, background or common model by name
    ape,         // name: a character (ape_character_names' upper case), param: its detail
    motion,      // the linked ape's motion by name, started as it turns on
    ball,        // the linked ape's ball, its colour by name; param 1: it rolls
    dialog,      // a line: "SERIFU<id>", or "SARU<id>" said by the linked ape
    instance,    // a model again, or "SARU": the linked ape again
    light,       // infinite
    point_light,
    spot_light,  // its second joint is the target and the cone
    eye,
    look_at,
    lens,        // rot.x the field of view, rot.z the roll
    soft_effect, // scnplay_fx.c's, param its kind
    look,        // where the linked ape looks
    part,        // an ape part shown
    textures,    // an ape's texture set
    ambient,
    fade,        // the whole screen: colour from scale, how much from pos.y
    count
};

struct SceneKey {
    float frame;
    std::uint8_t type; // 1-3 Hermite with 1-3 values, 4 straight, 5 a step
    float in, out, value;
};

// a run of SceneFile::keys; none: the channel's default
struct SceneChannel {
    std::uint32_t first = 0;
    std::uint16_t count = 0;
};

struct SceneObject {
    SceneObjectKind kind;
    std::uint16_t param, link;
    std::string name;
    std::vector<std::array<SceneChannel, 10>> joints; // on, x y z, turns x y z (radians), sizes
};

struct SceneDef {
    std::string name;
    int length;    // frames
    int stage;
    int ape_scene; // + 27 the apes' motion set
    std::vector<SceneObject> objects;
};

struct SceneFile {
    std::vector<SceneDef> scenes; // numbered from 1 by the original
    std::vector<SceneKey> keys;
};

// a joint at a frame. decomp2: fn_1_44DC8
struct SceneJointPose {
    float on = 1;
    Vec3 pos = {0, 0, 0};
    Vec3 rot = {0, 0, 0};
    Vec3 size = {1, 1, 1};
    Mtx turn; // z, then y, then x
};

bool parse_scene_file(std::span<const std::uint8_t> file, SceneFile& out, std::string& error);
SceneJointPose pose_scene_joint(const SceneFile& file, const SceneObject& object, int joint, float frame);
// on at this frame: its first channel is 1
bool scene_object_on(const SceneFile& file, const SceneObject& object, int frame);
