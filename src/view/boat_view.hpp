#pragma once
// Monkey Boat's own things: the boats, item boxes and what is fired (m_boa2.gma). decomp2: boat_draw.c
#include "disc/disc.hpp"
#include "render/frame.hpp"
#include "view/sets_ahead.hpp"
#include "world/world.hpp"

#include <array>
#include <map>
#include <string>
#include <vector>

struct Renderer;

// decomp2: boat_wake.c: a point of a boat's wake, the water line across the boat
inline constexpr int boat_wake_points = 48;
struct BoatWakePoint {
    Vec3 left, right, centre;
    Vec3 side; // half the width, sideways: it spreads by 0.2 of it a step
    float alpha = 0;
    float v = 0; // the picture's v, scrolling with the distance
};
struct BoatWake {
    int head = 0; // the newest point
    float v = 0;
    std::array<BoatWakePoint, boat_wake_points> points{};
};

// decomp2: boat_particle.c: a particle with its emitter's timing (every request here makes one or two)
inline constexpr int boat_sprays = 200;
struct BoatSpray {
    Vec3 pos, last_pos, vel, accel;
    float drag = 1, size = 1, alpha = 0, last_alpha = 0;
    Angle turn = 0;
    std::int16_t steps = 0; // left
    std::int16_t fade = 0;  // fading from here
    std::int8_t model = -1; // in BoatView::spray_models; -1 free
};
// decomp2: boat_effect.c's water column (effect 0x29): 0.3 s, rising and fading on a sine
inline constexpr int boat_columns = 32;
struct BoatColumn {
    Vec3 pos;
    float height = 0;
    std::int16_t steps = 0; // left, 0 free
};

// a whirlpool's spiral: its vertices at rest, moved onto the water each frame. decomp2: BoatVortexModel
struct BoatSpiral {
    std::vector<Vec3> rest;
    std::vector<std::array<float, 2>> uv;
    std::vector<std::array<float, 4>> colour; // the vertices' own
    std::vector<std::uint32_t> indices;
};

inline constexpr int boat_burst_steps = 39; // BOWL_BOMB01-39, a picture a step
struct BoatBurst {
    Vec3 pos;
    std::uint8_t steps; // left
};
// what a boat shows of its items: the new one's icon, the submarine while the power-up lasts
struct BoatPower {
    float grow, last_grow; // the parts out of the boat, 0 to 1; the cover's swing
    std::array<std::int16_t, 2> screw, last_screw, screw_speed; // the left and right screws' turn
    std::int16_t icon_steps;
    BoatItem icon_item;
};

struct BoatWaterGrid {
    ModelId model = -1;
    Vec3 centre = {0, 0, 0};
    float radius = 0;
    bool unbent = false;   // drawn without the bend (decomp2: flag 4)
    bool unmirrored = false; // not drawn in the reflection (flag 8)
};

struct BoatView {
    bool loaded = false; // or tried to
    // BALL_COLOR, BALL_COLOR_L1 and _L2 (decomp2: boatModels[32 + the ball's kind]) in each ball colour,
    // and their middles
    ModelId boats[3][10] = {{-1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
                            {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
                            {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1}};
    Vec3 boat_centres[3] = {};
    ModelId box = -1;
    ModelId torpedo = -1, vortex = -1, whale = -1;
    ModelId spiral[2] = {-1, -1}; // SPIRAL_B, SPIRAL_B2: a whirlpool
    std::array<BoatSpiral, 2> spirals{};
    TextureId spiral_texture = no_texture; // their first two layers'
    TextureId spiral_mask = no_texture;    // their third
    TextureId whirl_bend = no_texture;     // TAR_IND_MAP_B: boatModels[16]
    float spiral_texels = 256;             // the spiral picture's size
    ModelId arrows[5] = {-1, -1, -1, -1, -1}; // common.gma's ARROW_1P..4P, ARROW_COM: over the other boats
    TextureId wake_texture = no_texture; // WAVE_EFFECT01_vtx's
    std::array<BoatWake, max_players> wakes{};
    int wakes_started = -1; // BoatRace::started the wakes were laid for
    ModelId spray_models[2] = {-1, -1}; // SPLASH_B, WAVE_EFFECT02: boatModels 18 and 15
    ModelId column = -1;                // MIZUBASHIRA_A
    std::array<BoatSpray, boat_sprays> sprays{};
    std::array<BoatColumn, boat_columns> columns{};
    std::uint32_t seed = 1;
    ModelId bombs[boat_burst_steps] = {}; // BOWL_BOMB01-39
    ModelId sub_engine = -1, sub_scope = -1, sub_screw = -1; // SUB_ENGINE_L, SUB_SCOPE, SUB_SCREW
    ModelId item_icons[4] = {-1, -1, -1, -1};                // ITEM_A-D, by BoatItem - 1
    std::array<BoatBurst, 16> bursts{};
    std::array<BoatPower, max_players> powers{};
    int effects_started = -1; // BoatRace::started they were for
    float box_radius = 1, torpedo_radius = 1, vortex_radius = 1, whale_radius = 1; // their bound spheres
    // the stage's WAVE_GRID models in order, and Water Dragon Route's falls (decomp2: boatWave)
    int water_stage = -1;
    std::vector<BoatWaterGrid> grids;
    std::array<BoatWaterGrid, 3> falls{};
};

// common: init/common.gma's models by name (Monkeys::common)
// starts reading its files while its stage comes in
void read_boat_ahead(const BoatView& view, SetsAhead& ahead, const Disc& disc2);
void load_boat_view(BoatView& view, SetsAhead& ahead, const Disc& disc2, const std::map<std::string, ModelId>& common,
                    Renderer& renderer);
// boat_wake.cpp: the wakes, once a world step; drawn on the water
void step_boat_wakes(BoatView& view, const World& world);
void draw_boat_wakes(const BoatView& view, const World& world, Scene& scene);
// boat_splash.cpp: the oars' splashes, the spray off a boat coming down, the whale's lift; once a world
// step (apes: where the oars are) and drawn facing the camera
struct BallApes;
void step_boat_sprays(BoatView& view, const BallApes& apes, const World& world);
void draw_boat_sprays(const BoatView& view, float part, Scene& scene);
// boat_whirl.cpp: the whirlpools' water, the spirals on the waves and the dip
struct ModelSet;
void load_boat_whirls(BoatView& view, const ModelSet& set, ModelId first, Renderer& renderer);
void draw_boat_whirls(const BoatView& view, const World& last, const World& world, float part, Scene& scene);
// the whirlpools sinking the water now, each its x, z and depth at the middle; at most `most`
int boat_whirl_dips(const World& last, const World& world, float part, float dips[][3], int most);
// boat_water.cpp: the water's grids, moved by the waves, and the reflection drawn on them
struct StageView;
void load_boat_water(BoatView& view, const StageView& stage);
// the frames the waves have run (decomp2: boatWave.frame)
float boat_wave_frames(const World& world, float part);
// mirror: the grids again 0.02 lower showing Frame::reflections, before the water itself
void draw_boat_water(const BoatView& view, const World& last, const World& world, float part, bool mirror,
                     Scene& scene);
struct Ball2Models;
// in the reflection: the boats alone (decomp2: fn_14_4808)
void draw_boat_hulls(const BoatView& view, const Ball2Models& balls, const World& last, const World& world, int player,
                     int screens, float part, Scene& scene);
// boat_stage.cpp: which stage models a view draws (boat_draw.c's rules by anim group)
struct BoatStageCut {
    Vec3 eye;       // the view's camera
    bool water_cut; // course 3 cuts what is across the water from the camera
};
bool boat_model_hidden(const BoatStageCut& cut, int group, Vec3 centre);
bool boat_instance_hidden(const BoatStageCut& cut, int group, float y);
float boat_group_lift(const BoatStageCut& cut, int group);
struct StageView;
void draw_boat_gate(const StageView& stage, const World& world, int player, Scene& scene);
void draw_boat_podiums(const StageView& stage, const World& world, int player, Scene& scene);
struct Stage;
void draw_boat_reflected_stage(const StageView& view, const Stage& stage, const World& world, const BoatStageCut& cut,
                               Scene& scene);
bool boat_seen(const World& world, int player, int index); // in that player's view
// boat_effects.cpp: the bursts, the submarine and the item icon; once a world step, and drawn
struct Ball2Models;
void step_boat_effects(BoatView& view, const World& world);
void draw_boat_effects(const BoatView& view, const Ball2Models& balls, const World& last, const World& world,
                       int player, int screens, float part, Scene& scene);
// decomp2: boat.c's ball kinds, by the views on the screen (`screens`, Monkeys::screens)
int boat_ball_kind(int screens);
// player: whose view this is; aspect: the view's width over height
void draw_boats(const BoatView& view, const Ball2Models& balls, const World& last, const World& world, int player,
                int screens, float part, float aspect, Scene& scene);
