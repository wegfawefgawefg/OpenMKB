#pragma once
// Game 2's stages and the worlds they are in.
#include "disc/disc.hpp"
#include "render/frame.hpp"
#include "view/stage_view.hpp"
#include "view/theme2_bonus.hpp"
#include "view/theme2_bubble.hpp"
#include "view/theme2_gear.hpp"
#include "view/theme2_lava.hpp"
#include "view/theme2_park.hpp"
#include "view/theme2_pot.hpp"
#include "view/theme2_sea.hpp"
#include "view/theme2_space.hpp"
#include "view/theme2_whale.hpp"
#include "world/world.hpp"

#include <array>

struct Renderer;

// one of the jungle's waters, its picture bent by itself as it drifts. decomp2: BGJun2Water
struct JungleWater {
    bool foreground = false;
    std::size_t object = 0;          // in the stage's background or foreground
    bool see_through = false;        // its model has see-through shapes
    bool edge = false;               // a splash's edge: see-through, it bends only in split screen
    TextureId picture = no_texture;  // the model's first, as the bend
    float start[2] = {0, 0};         // where the bend's place begins
    float speed[2] = {0, 0};         // and how far it drifts a step
    float size[2] = {1, 1};          // how many times it repeats
    float bend[2] = {0, 0};          // texels a bend's step: GX's indirect matrix
};

struct Stage2View {
    StageView base;     // as game 1's have it, but for the background
    int theme = 0;      // the world it is in
    ModelId first = -1; // of the stage's models, numbered as in its file
    ModelId switches[5] = {-1, -1, -1, -1, -1}; // by GroupMode
    PlaceModel wormhole;
    bool background_has_sun = false; // some worlds' backgrounds are lit from elsewhere
    // the background alone, not the stage: Golf 2's state 0x2000 (golf_draw: background, apes, effects)
    bool background_only = false;
    Light background_sun;
    std::vector<JungleWater> waters;
    std::map<std::string, std::vector<Mtx>> skins; // the skinned models' Model::rest_inverse, by name
    std::map<std::string, std::vector<int>> bone_parents; // and their Model::bone_parents
    LavaView lava;
    SeaView sea;
    PotView pot;
    WhaleView whale;
    ParkView park;
    BubbleView bubble;
    GearView gear;
    SpaceView space;
    BonusView bonus;
    std::uint32_t viewed = 0; // steps its background took in View stage while the world stood
};

// where each viewer's camera is (world to camera) at a step, if it has one: the players' by number,
// then View stage's
struct Stage2Eyes {
    std::array<bool, stage2_viewers> seen{};
    std::array<Mtx, stage2_viewers> cameras{};
    const ProbeAnswers* probes = nullptr; // what the last frame's depth probes saw, if anything asked
};

// where a background object's motion has it at a time (seconds of the world's clock)
struct BackgroundPose2 {
    bool shown;
    Vec3 pos;
    Angles rot;
    Vec3 size;
    float translucency;
};
BackgroundPose2 pose_background2(const BackgroundObject& object, float seconds);

// the models and light of a stage, in place of the last one's
void load_stage2_view(Stage2View& view, const Disc& disc, const Stage& stage, Renderer& renderer);
void free_stage2_view(Stage2View& view, Renderer& renderer);
// decomp2: bg_jun2_init
void start_jungle_waters(Stage2View& view, const Stage& stage, const Renderer& renderer);
// how a jungle water draws, if `object` is one: see-through ones sort as one and write no depth, and
// most bend. decomp2: jun2_waters_draw
void draw_jungle_water(const Stage2View& view, bool foreground, std::size_t object, float seconds,
                       ModelDraw& draw, Scene& scene);
// its world's light, for view.theme
void load_stage2_light(Stage2View& view, const Disc& disc);
// its world's own parts, once its models are loaded. decomp2: the worlds' bg_*_init
void start_stage2_theme(Stage2View& view, const Stage& stage, const Renderer& renderer);
// the background's clock: the world's, and on in View stage while the world stands (the original's
// backgrounds stand only in the pause menu). decomp2: ev_background_main, is_game_paused_and_in_view_stage
std::uint32_t background_clock(const Stage2View& view, const World& world);
// after every world step, its world's own parts; `shared` is all but what follows the eyes (View
// stage steps only its own eyes while the world goes on). decomp2: the worlds' bg_*_tick
void step_stage2_theme(Stage2View& view, const Stage& stage, const World& world, const Stage2Eyes& eyes,
                       bool shared);
// what of its world follows a viewer's eyes, over everything else in its view (viewer.player is the
// viewer's number in Stage2Eyes). `untilt` as draw_stage2's
void draw_stage2_air(const Stage2View& view, const EffectViewer& viewer, const Mtx& untilt, float part,
                     Scene& scene);
// as draw_stage. What else is in the scene is to be lit by its first light alone
std::size_t draw_stage2(const Stage2View& view, const Stage& stage, const World& last, const World& world,
                        const Mtx& untilt, float part, Scene& scene);
