#pragma once
// Game 2's sea floor (world 3): one current through the water that drives everything; vents that puff
// bubbles; marine snow round each viewer; the sea's top overhead, warped; light through the waves on
// the stage, the background and the ball; sails and ropes swaying on the wreck; a lamp and glow on
// each vent. Only for show, on the view's own seed. decomp2: bg_wat2.c
#include "render/frame.hpp"
#include "view/stage_view.hpp"

#include <array>
#include <map>

struct Ball2Models;
struct Renderer;
struct Stage2Eyes;
struct World;

inline constexpr int sea_theme = 18;
inline constexpr int sea_author_theme = 39; // the story scenes' copy: the same functions (WAT2_AUTHOR)

inline bool sea_world(int theme) {
    return theme == sea_theme || theme == sea_author_theme;
}
inline constexpr int sea_bubbles = 512;
inline constexpr int sea_flakes = 128;
inline constexpr int sea_vents = 32;
inline constexpr int sea_sails = 4;
inline constexpr int sea_ropes = 12;
inline constexpr int sea_skin_bones = 24;

// where a background object is: the stage's background list or its foreground's
struct SeaObject {
    bool foreground = false;
    std::uint16_t object = 0;
};

// a WA2_POKOPOKO: its lamp's picture swings, and it puffs bubbles as it swells. decomp2: BGWat2Bubbler
struct SeaVent {
    SeaObject at;
    float owed = 0; // bubbles; whole ones come out
    int angle = 0, angle_speed = 0;
    float u = 0, u_vel = 0, u_accel = 0, v = 0; // the lamp's picture
    float last_u = 0, last_v = 0;
    bool shown = false; // where its motion had it at the step
    Vec3 pos, last_pos, size, last_size;
    Angles rot;
};

// a bubble, or a flake of marine snow. decomp2: BGWat2Particle
struct SeaMote {
    bool used = false;
    int timer = 0; // steps left
    Vec3 pos, vel;
    float radius = 0, end_radius = 0, last_radius = 0;
    float alpha = 0, end_alpha = 0, last_alpha = 0;
    float follow = 0; // how fast it takes the current's speed
};

// light through the waves: two layers of the sea top's picture drifting on sines. decomp2: BGWat2Caustics
struct SeaCaustics {
    float reach[2] = {}, reach_speed[2] = {};
    int drift[2][3] = {}, drift_speed[2][3] = {};
    int wobble[2][3] = {}, wobble_speed[2][3] = {}; // their sizes
};

// decomp2: BGWat2SailBone
struct SeaSailBone {
    Vec3 pos, dir, side, vel;
    Vec3 last_pos, last_dir;
    Mtx rest; // its turn at rest, without the move
    float length = 0; // to its parent
    int parent = -1;
};

// decomp2: BGWat2RopeBone
struct SeaRopeBone {
    Vec3 pos, vel, dir, rest_dir;
    Vec3 last_pos, last_dir;
    Mtx rest;
    float twist = 0, twist_vel = 0, last_twist = 0;
    bool pinned = false; // an end: it stays
    bool end = false;    // the last: drawn as at rest
    float drag = 0, drag_side = 0;
    int parent = -1, child = -1;
    float parent_length = 0, child_length = 0;
};

// a sail, skinned. decomp2: BGWat2Skin
struct SeaSail {
    SeaObject at;
    int bone_count = 0;
    std::array<SeaSailBone, sea_skin_bones> bones;
    std::array<Mtx, sea_skin_bones> rest_inverse;
};

// a rope, skinned. decomp2: BGWat2Skin
struct SeaRope {
    SeaObject at;
    int bone_count = 0;
    std::array<SeaRopeBone, sea_skin_bones> bones;
    std::array<Mtx, sea_skin_bones> rest_inverse;
};

struct SeaView {
    std::uint32_t seed = 1;
    std::uint32_t steps = 0; // the background's clock
    std::uint32_t tick = 0;  // the world's at the last step
    bool still = false; // its clock stands (the world paused, not in View stage): so does the sea
    int wobble = 0;          // decomp2: backgroundInfo.u_otherSeed
    TextureId snow_picture = no_texture, snow_mask = no_texture;
    TextureId top_picture = no_texture, top_bend = no_texture, light_by_side = no_texture;
    ModelId lamp = -1;
    PlaceModel vent;   // WA2_POKOPOKO
    float mote_radius = 0; // WA2_SNOW's: a bubble's and a flake's size is in it
    PlaceModel glow;   // game 2's common model 95
    bool has_top = false;
    SeaObject top;
    bool has_ship = false;
    SeaObject ship;
    int vent_count = 0;
    std::array<SeaVent, sea_vents> vents;
    float amount = 1; // of the bubbles
    std::array<SeaMote, sea_bubbles> bubbles;
    std::array<SeaMote, sea_flakes> flakes;
    SeaCaustics caustics;
    // the water's flow, in the world, and how it changes. decomp2: BGWat2Work
    Vec3 current;
    bool hurried = false; // it picked up with 11 seconds left
    float current_low = 0, current_high = 0;
    int phase = 0, phase_speed = 0;
    float sway[2] = {}; // x and y
    int sway_angle[2] = {}, sway_speed[2] = {};
    int sail_count = 0, rope_count = 0;
    std::array<SeaSail, sea_sails> sails;
    std::array<SeaRope, sea_ropes> ropes;
};

// decomp2: bg_wat2_init
void start_sea(SeaView& sea, const StageView& base, const Stage& stage,
               const std::map<std::string, std::vector<Mtx>>& skins,
               const std::map<std::string, std::vector<int>>& parents, const Renderer& renderer);
// after every world step; nothing moves while the world doesn't. decomp2: bg_wat2_tick
void step_sea(SeaView& sea, const Stage& stage, const World& world, std::uint32_t clock, const Stage2Eyes& eyes);
// how one of the background's objects draws, if it is one of the sea's: false if the sea draws it
// itself or not at all. decomp2: bg_wat2_disp, wat2_draw_surface, wat2_draw_sails, wat2_draw_ropes
bool draw_sea_object(const SeaView& sea, const BackgroundObject& object, bool foreground,
                     std::size_t index, const Mtx& base, float part, ModelDraw& draw, Scene& scene);
// the light through the waves on the stage, a Scene::surfaces index or -1. decomp2: wat2_envmap_stage
int add_sea_caustics(const SeaView& sea, const Mtx& base, float part, Scene& scene);
// the light through the waves on each ball in the scene from `from` on: its outside drawn again, added.
// decomp2: ball_draw_callback's ballEnvMapFunc, wat2_envmap_ball
void add_sea_ball_light(const SeaView& sea, const Ball2Models& balls, std::size_t from, const Mtx& base,
                        float part, Scene& scene);
// theme2_sea_air.cpp: the bubbles, puffed by the vents a viewer sees. decomp2: wat2_bubblers_tick,
// wat2_bubbles_tick
void step_sea_bubbles(SeaView& sea, const Stage& stage, float seconds, const Stage2Eyes& eyes);
// the marine snow, as much as the clock says. decomp2: wat2_snow_tick
void step_sea_snow(SeaView& sea, const World& world);
// the vents' lamps and glows, the bubbles and the snow round a viewer. decomp2: wat2_draw_lights,
// wat2_draw_bubbles, wat2_snow_deferred_draw
void draw_sea_air(const SeaView& sea, const Mtx& untilt, float part, Scene& scene);
