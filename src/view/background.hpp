#pragma once
// The place around a stage, and what in it moves by itself. Everything here is for show.
#include "render/frame.hpp"
#include "stage/stage.hpp"

#include <array>

struct Renderer;
struct StageView;
struct World;

// decomp: enum BG_TYPE. 1 to 11 are the arcade's
enum class Place : std::uint8_t {
    blue_sky = 1,
    jungle = 13,
    water,
    night,
    sunset,
    space,
    sand,
    ice,
    storm,
    bonus,
    pilot,
    master = 26,
    ending,
};

struct PlaceModel {
    ModelId id = -1;
    Vec3 centre = {0, 0, 0}; // a ball round it
    float radius = 0;
    bool translucent = false; // has see-through shapes
};

enum class ObjectLook : std::uint8_t {
    plain,
    sliding,     // its picture slides over it
    haze,        // the same, and hides nothing behind it
    hidden,
    water_top,   // of the sea, from below
    in_water,    // rippling light falls on it
    bubbler,     // a submarine's screw
    fountain,
    cloud_maker,
    wobbling,    // Saturn
    sea,         // Target's: the scene mirrored in it, bent by waves
    paradise,    // a floating island, with water under it
};

// one of the stage's background objects
struct PlaceObject {
    PlaceModel model;
    ObjectLook look = ObjectLook::plain;
    float slide[2] = {0, 0}, slide_step[2] = {0, 0}; // step: where its speed is heading
    float slide_vel[2] = {0, 0};
    Angle turn = 0, turn_step = 0;
    float due = 0; // until the next cloud or bubble
};

// a meteor, a bubble or a puff of cloud
struct Drifter {
    ModelId model = -1;
    Vec3 pos, vel, end_vel;
    Vec3 home; // of a puff: where it came from
    int turn[3] = {0, 0, 0}, turn_step[3] = {0, 0, 0}; // x y z
    float size = 1, end_size = 1;
    float opacity = 1;
    int steps_left = 0;
    bool fixed = false;
    bool flat = false; // square to the camera
};

// over the arcade floors
struct Kite {
    Vec3 pos = {0, 0, 0}, vel = {0, 0, 0};
    int turn[3] = {0, 0, 0}, turn_step[3] = {0, 0, 0}; // x y z, as 16 bits
    int cruise = 0;     // its own turn when nothing is near
    float above = 0;    // over the ball, where it stops climbing
    float wait = 0;     // until it climbs
    bool climbing = false;
};

struct RainDrop {
    Vec3 pos = {0, 0, 0};
    float width = 0.01f;
};

struct SkyRing {
    ModelId model = -1;
    int tilt[3] = {0, 0, 0}; // x y z
    int turn = 0, turn_step = 0;
};

struct StarPoint {
    Vec3 pos;
    Angle pulse, pulse_step;
};

// one of the three wave pictures sliding over Target's sea. decomp: BGPilotWork_sub
struct SeaWave {
    Vec3 pos = {0, 0, 0}, last = {0, 0, 0}, vel = {0, 0, 0};
    float size[2] = {1, 1};
    int turn = 0;
};

// a ripple the ball leaves where it skims Target's sea, drawn into the wave picture.
// decomp: Struct800993A8_sub
struct SeaRipple {
    int life = 0; // steps left; 0 for none
    Vec3 pos = {0, 0, 0}, last_pos = {0, 0, 0}, vel = {0, 0, 0}; // on the sea
    ModelId model = -1;
    float size = 0, last_size = 0, grow = 0;
    Angle turn = 0, last_turn = 0, spin = 0;
    float bright = 0, last_bright = 0;
};

inline constexpr int max_sea_ripples = 256;

struct Background {
    std::uint32_t seed = 1;
    std::uint32_t steps = 0;
    bool hurried = false; // its clouds sped up for the clock
    std::vector<PlaceObject> objects; // Stage::background's, then Stage::foreground's
    std::vector<Drifter> drifters;
    std::vector<PlaceModel> drifter_models;
    float next_meteor = 0;
    float core_size = 230;
    std::vector<StarPoint> stars; // of bonus stages
    std::array<RainDrop, 64> drops; // in a 6x9x6 box, tiled round the eye
    bool raining = false;
    Vec3 rain = {0, 0, 0}, rain_step = {0, 0, 0}; // where the boxes are, and their fall a step
    std::array<std::array<ModelId, 18>, 7> windows; // lit in turn
    std::array<int, 7> window_counts = {};
    std::array<ModelId, 32> fires;
    PlaceModel star, rain_model, water_top, fountain[6], puff;
    TextureId pictures[6] = {-1, -1, -1, -1, -1, -1}; // of the water and Saturn
    Vec3 ripple_at[2] = {};
    Angle ripple_turn[3] = {0, 0, 0};
    std::array<Kite, 16> kites;
    int kite_count = 0;
    std::array<SkyRing, 6> rings;
    PlaceModel kite;
    std::array<SeaWave, 3> waves; // Target's sea
    int sea = -1;                 // in `objects`
    PlaceModel sea_mask;
    TextureId wave_picture = no_texture, glint_picture = no_texture;
    std::array<SeaRipple, max_sea_ripples> ripples;
    int next_ripple = 0;  // counts down
    std::array<float, 8> ripple_due = {}; // each player's ball: a ripple when it passes 1
    std::array<PlaceModel, 8> ripple_models;
    int ripple_model_count = 0;
    // the sand's heat haze: the bend picture's size over the view, where it is and how it drifts,
    // and how far it bends. decomp: BGSandWork
    TextureId heat_picture = no_texture;
    float heat_size[2] = {6, 4};
    float heat_at[2] = {0, 0}, heat_was[2] = {0, 0};
    Vec3 heat_drift = {0, 0, 0};
    float heat_bend[2] = {0, 0};
    // the water under the floating islands: its sparkle's slide, the bend's slide and size, and the
    // clock its bend turns by. decomp: BGMasterWork, BGEndWork
    PlaceModel paradise_water;
    TextureId sparkle_picture = no_texture, cloud_picture = no_texture;
    float sparkle_at[2] = {0, 0}, sparkle_step[2] = {0, 0};
    float bend_at[2] = {0, 0}, bend_step[2] = {0, 0}, bend_size[2] = {1, 1};
    std::uint32_t water_clock = 0;
};

// once its models are loaded
void start_background(StageView& view, const Stage& stage, const Renderer& renderer);
// after every world step
void step_background(StageView& view, const Stage& stage, const World& world);
// `base` is where level ground is. Rain and such stay out of mirrors
void draw_background(const StageView& view, const Stage& stage, const World& world, const Mtx& base,
                     float part, Scene& scene);

// where an object's motion has it
struct ObjectPose {
    bool shown = true;
    Vec3 pos, size;
    Angles rot;
    float opacity = 1;
};
ObjectPose object_pose(const BackgroundObject& object, float seconds);

// background_air.cpp
void start_air(StageView& view, const Stage& stage);
void step_air(StageView& view, const Stage& stage, const World& world);
void draw_air(const StageView& view, const Stage& stage, const World& world, const Mtx& base,
              float part, Scene& scene);

// the storm's rain, streaked by its fall and the camera's move a step (`from` and `to`, each step's
// camera; `moved` false after a cut). Not in mirrors. decomp: bg_storm_draw
void draw_storm_rain(const StageView& view, const Mtx& base, float part, bool moved, const Mtx& from,
                     const Mtx& to, Scene& scene);

// background_sky.cpp: the arcade floors' blue sky
void start_sky(StageView& view, const Stage& stage);
void step_sky(Background& place, const World& world);
void draw_sky(const StageView& view, const Mtx& base, float part, Scene& scene);

// pilot_sea.cpp: Target's sea
void start_pilot_sea(StageView& view, const Renderer& renderer);
void step_pilot_sea(Background& place, const World& world);
// the sea's place in the world, turned over when the eye is under it; false without a sea
bool pilot_sea_place(const StageView& view, const Stage& stage, const Mtx& base, Vec3 eye, Mtx& sea);
void draw_pilot_sea(const StageView& view, const Stage& stage, const Mtx& base, float part, Scene& scene);

// background_heat.cpp: the sand's heat haze, over a whole window's view
void start_heat(StageView& view, const Renderer& renderer);
void step_heat(Background& place);
void draw_heat(const StageView& view, float aspect, float part, Scene& scene);

// paradise_water.cpp: the water under master's and the ending's floating islands
void start_paradise_water(StageView& view, const Renderer& renderer);
void step_paradise_water(Background& place);
void draw_paradise_water(const StageView& view, const BackgroundObject& object, const Mtx& base, float part,
                         Scene& scene);

// water_light.cpp: the scene's surface for the light that falls through water, -1 elsewhere
void start_water_light(StageView& view, const Renderer& renderer);
void step_water_light(Background& place);
int add_water_light(const StageView& view, const Mtx& base, bool on_stage, Scene& scene);
int add_water_top(const StageView& view, const Mtx& place, Scene& scene);
int add_wobble(const StageView& view, Scene& scene);
