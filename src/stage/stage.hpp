#pragma once
// A stage as the disc has it: read once, never changed. What moves or is used up is in World.
// Everything in an anim group (a part of the stage that moves as one; group 0 never moves) is
// placed in the stage as it stands before the group starts moving.
#include "math/vec.hpp"

#include <cstdint>
#include <span>
#include <string>
#include <vector>

enum class Game : std::uint8_t { one, two };

enum class Ease : std::uint8_t { step, linear, cubic };

struct Keyframe {
    Ease ease; // from this one to the next
    float seconds;
    float value;
    float tangent_in;
    float tangent_out;
};

// a value at a time; at least one keyframe
float interpolate(const std::vector<Keyframe>& keys, float seconds);

// how an anim group moves; an empty list leaves that value alone. Turns are in degrees
struct GroupMotion {
    std::vector<Keyframe> rot_x, rot_y, rot_z;
    std::vector<Keyframe> pos_x, pos_y, pos_z;
};

struct StageTriangle {
    Vec3 pos; // the first corner
    Vec3 normal;
    Angles rot; // y, x, z: from the triangle's own flat space to the group's
    std::uint16_t flags;
    // in the flat space; the first corner is (0, 0) and the first side's inward normal (0, 1)
    Vec2 corner2, corner3;
    Vec2 side2_normal, side3_normal;
};

struct StageCone {
    Vec3 pos;
    Angles rot;
    std::uint16_t flags;
    Vec3 scale; // x is the radius at the bottom, y the height
};

struct StageSphere {
    Vec3 pos;
    float radius;
    std::uint16_t flags;
};

struct StageCylinder {
    Vec3 pos;
    float radius;
    float height;
    Angles rot;
    std::uint16_t flags;
};

// a model's bounding sphere, where it stands unturned
struct ModelSphere {
    Vec3 centre;
    float radius;
};

enum class GoalKind : std::uint8_t { blue, green, red };

struct StageGoal {
    Vec3 pos;
    Angles rot;
    GoalKind kind;
};

// a bumper or a jamabar (a sliding bar)
struct StageObject {
    Vec3 pos;
    Angles rot;
    Vec3 scale;
};

struct StageBanana {
    Vec3 pos;
    bool bunch;
};

// a ball inside it has fallen out
struct FallOutBox {
    Vec3 pos;
    Vec3 size;
    Angles rot;
};

// a model of the stage. One with a small_size stands in for the one before it when that looks small
// (the view has the formula: decomp stage_draw)
struct StageModel {
    std::string name;
    std::uint32_t flags; // low two bits 1: a model; 2: a stand-in
    float small_size;
};

// game 2: a model put somewhere in a group, perhaps many times over
struct ModelInstance {
    std::string name;
    Vec3 pos;
    Angles rot;
    Vec3 scale;
};

// how a group's motion runs; game 2's switches change it
enum class GroupMode : std::uint8_t { forward, stopped, backward, fast_forward, fast_backward };

struct StageSwitch {
    Vec3 pos;
    Angles rot;
    GroupMode mode; // what it sets
    int group_id;   // which groups
};

// a ball that goes into one comes out of the other
struct StageWormhole {
    Vec3 pos;
    Angles rot;
    int other; // counted through the groups
};

struct Seesaw {
    bool on = false; // the group tips about its own z when a ball lands on it
    float give = 0, friction = 0, spring = 0;
};

// how a texture slides, in pictures a second
using Scroll = Vec2;

// which triangles are near a place, seen from above
struct TriangleGrid {
    float origin_x = 0, origin_z = 0;
    float step_x = 0, step_z = 0;
    int count_x = 0, count_z = 0;
    std::vector<std::vector<std::uint16_t>> cells; // count_x * count_z, a row of x at a time
};

struct AnimGroup {
    Vec3 pos; // what it turns about
    Angles rot;
    Vec3 conveyor; // how fast the surface carries a ball along, though it doesn't move
    GroupMotion motion;
    bool moves = false; // has a motion
    std::vector<StageTriangle> triangles;
    TriangleGrid grid;
    std::vector<StageCone> cones;
    std::vector<StageSphere> spheres;
    std::vector<StageCylinder> cylinders;
    std::vector<StageGoal> goals;
    std::vector<StageObject> bumpers;
    std::vector<StageObject> jamabars;
    std::vector<StageBanana> bananas;
    std::vector<FallOutBox> fall_out_boxes;
    std::vector<std::string> naomi_models; // by their names in the stage's old-style model file
    std::vector<StageModel> models;
    std::vector<std::string> wavy_mirrors; // models that reflect, rippling
    // game 2's alone
    int id = 0;
    GroupMode mode = GroupMode::forward; // as the stage starts
    bool plays_once = false;             // stops at the end of its motion
    float loop_start = 0, loop_end = 0;  // seconds
    Seesaw seesaw;
    bool has_bounds = false; // nothing in the group reaches out of this sphere
    Vec3 bounds_centre = {0, 0, 0};
    float bounds_radius = 0;
    Scroll scroll = {0, 0};
    std::vector<ModelInstance> instances;
    std::vector<StageSwitch> switches;
    std::vector<StageWormhole> wormholes;
};

// how a background object moves and fades. Turns are in degrees
struct BackgroundMotion {
    float loop_start = 0, loop_end = 0; // seconds
    std::vector<Keyframe> scale_x, scale_y, scale_z;
    std::vector<Keyframe> rot_x, rot_y, rot_z;
    std::vector<Keyframe> pos_x, pos_y, pos_z;
    std::vector<Keyframe> visible; // shown at 0.5 and over
    std::vector<Keyframe> translucency;
};

// a lit window of the night city, changing pictures
struct NightWindow {
    Vec3 pos;
    Angles rot;
    std::int8_t list; // which list of pictures
};

// a fire of the storm background
struct StormFire {
    Vec3 pos;
    std::int8_t first_frame;
};

struct BackgroundObject {
    std::uint32_t flags;
    std::string model;
    Vec3 pos;
    Angles rot;
    Vec3 scale;
    float translucency;
    BackgroundMotion motion;
    std::vector<NightWindow> windows;
    std::vector<StormFire> fires;
    // game 2's
    std::uint16_t motion_flags = 0; // bit 0: the motion stops at its end
    Scroll scroll = {0, 0};
};

// game 2: some stages have their own fog, which changes
struct StageFog {
    bool on = false;
    std::uint8_t kind = 0; // GXFogType
    std::vector<Keyframe> start, end, red, green, blue;
};

// a line round a race track, by how far round it is: 0 to 100
struct RacePath {
    std::vector<Keyframe> x, y, z;
};

// something lying on the track
struct RacePlate {
    Vec3 pos;
    Angles rot;
};

// what a Monkey Race track has besides
struct RaceTrack {
    std::vector<Vec3> starts;
    RacePath path;               // the middle
    std::vector<RacePath> lines; // what the computers follow
    std::vector<RacePlate> dash_plates;
    std::vector<RacePlate> rings; // game 2's: rolling through one ends what hit the racer
};

Vec3 path_point(const RacePath& path, float dist);

// Monkey Golf's: the cup, and the fly-over's eye and look paths by percent, if it has them
struct GolfHole {
    bool has = false;
    Vec3 cup = {0, 0, 0};
    RacePath eye, look;
};

// game 1's ending stage: the bananas piled in the house. decomp: struct Stage_Child90
struct HouseBanana {
    bool seal = false; // SEAL_BANANA, else HOUSE_BANANA
    Vec3 pos;
    Angles turn; // z then y then x
    Vec3 size;
};

struct Stage {
    Game game = Game::one;
    std::uint16_t id = 0;
    int loop_start = 0, loop_end = 0; // the groups' motion goes round in these seconds
    Vec3 start;
    Angles start_rot;
    std::vector<Vec3> starts; // game 1: all of them, for the games that have one each
    float fall_out_y = 0;
    std::vector<AnimGroup> groups;
    std::vector<BackgroundObject> background; // stands still
    std::vector<BackgroundObject> foreground; // tilts with the stage
    std::vector<std::string> mirrors;         // models that reflect, flat
    RaceTrack race;                           // no starts: it isn't one
    GolfHole golf;
    std::vector<HouseBanana> house_bananas;
    StageFog fog;
    std::vector<Keyframe> light_x, light_y, light_z; // game 2: the way the light shines, if it moves
    // what a ball hits of them; each place has its own models, or else common.gma's
    ModelSphere bumper = {{5.9604645e-08f, 0.35000002f, -4.4703484e-08f}, 0.42438197f};
    ModelSphere jamabar = {{0, 0.5f, 0}, 1.8874586f};
    ModelSphere name_button = {{0, 0.5f, 0}, 1.0f}; // stage 199's BUTTON
    // game 2's switches, by the GroupMode they set: BUTTON_P, _S, _R, _FF, _FR
    ModelSphere switches[5] = {};
};

// the stages' biggest number of anim groups, in either game
inline constexpr int max_groups = 112;

// an unpacked stage file of game 1, and of game 2
bool parse_stage(std::span<const std::uint8_t> bytes, Stage& stage, std::string& error);
bool parse_stage2(std::span<const std::uint8_t> bytes, Stage& stage, std::string& error);
