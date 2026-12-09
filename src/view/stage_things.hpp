#pragma once
// Everything on a stage that isn't floor: bananas, bumpers, jamabars, and what hangs in the goals.
#include "view/goal_view.hpp"
#include "view/stage_view.hpp"

struct BananaModel {
    ModelId model;
    float radius;
    float at_size; // on a 480 line screen; from that big on this is the one
};

struct BumperView {
    float swell = 1;
    int hit_steps = 0; // left of being hit
    int spin = 0;
    int spin_speed = 0;
};

// one on its way to the corner of the screen
struct TakenBanana {
    Vec3 offset; // from the ball that took it
    Vec3 pos;
    float size;
    int turn;
    int steps;
    std::uint8_t player;
    bool bunch;
};

struct StageThings {
    BananaModel bananas[4]; // the finest first
    BananaModel bunches[2];
    GoalModels goal_models;
    ModelId bumper_ring;
    ModelId ending_banana = -1; // game 1's ending's, handed to the Beginner (OBJ_BANANA_ENDING)
    ModelId av_ball = -1;       // game 1's attract loop's rolling AV logo (NLMODEL_common_av_ball)
    ModelId airship = -1;       // its opening demo's blimp (NLMODEL_common_AIRSHIP)
    ModelId ape_shadow = -1;    // and the apes' shadows (polyshadow01)
    // the how-to's pad: the stick and A button over their bases (common.gma)
    ModelId stick = -1, stick_base = -1, button = -1, button_base = -1;
    ModelId common_bumper;
    ModelId common_jamabar;
    ModelId start_sign = -1; // game 2's, which View stage spins at the start
    PlaceModel lava_ring;    // game 2's common model 94: the volcano's bumpers glow in it
    PlaceModel bumper_ball;  // game 2's common bumper, its size
    ModelId common2 = -1;    // game 2's init/common.gma's model 0

    std::uint32_t starts = 0; // World::starts of what these are for
    std::vector<GoalView> goals;
    std::vector<BumperView> bumpers;
    std::vector<TakenBanana> taken;
};

// once; `common` is model 0 of common.gma, which the monkeys have uploaded
bool load_things(const Disc& disc, Renderer& renderer, ModelId common, StageThings& things,
                 std::string& error);
// game 2's, from its disc; game 1's `one` where it has none
void load_things2(const Disc& disc, Renderer& renderer, const StageThings& one,
                  StageThings& things);
// after every world step
void step_stage_things(StageThings& things, const World& world, const Stage& stage);
// the bananas on game 2's minimap, `size` across in its camera's space whatever the stage's scale,
// turned as the map is. `camera` takes the world to the map's. decomp2: item_coin_draw (matrices[2])
void draw_map_bananas(const StageThings& things, const Stage& stage, const World& last, const World& world,
                      float part, const Mtx& camera, float size, Scene& scene);
// after the stage; `untilt` as draw_stage has it: bananas stay upright
void draw_things(const StageThings& things, const StageView& view, const Stage& stage,
                 const World& last, const World& world, const Mtx& untilt, float part,
                 Scene& scene);
// game 2's START sign over the start while the stage gets ready
void draw_start_sign2(const StageThings& things, const Stage& stage, const World& last, const World& world,
                      float part, Scene& scene);
