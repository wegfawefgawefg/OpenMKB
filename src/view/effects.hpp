#pragma once
// Sparks, stars, confetti and ripples. Only for show.
#include "view/stage_view.hpp"

enum class EffectKind : std::uint8_t { spark, star, flash, paper, twinkle, ripple, mist }; // mist: phantom.cpp

struct Effect {
    EffectKind kind = EffectKind::spark;
    Vec3 pos = {0, 0, 0}, last = {0, 0, 0}, vel = {0, 0, 0};
    Vec3 normal = {0, 1, 0}; // of what it was struck off
    bool over_floor = false;
    Vec3 floor = {0, 0, 0}, floor_normal = {0, 1, 0};
    float height = 0; // over that, smoothed
    int steps = 0;    // left
    int age = 0;      // steps it has moved
    int period = 0;   // a twinkle's, in steps; 0 for game 1's, which doesn't
    int turn[3] = {0, 0, 0}, turn_step[3] = {0, 0, 0}; // x y z
    float size = 1, end_size = 1;
    float light = 1;
    Colour colour;
    ModelId model = -1;
    int player = -1; // only in this player's view; -1 in everyone's
};

struct EffectModels {
    ModelId line = -1, star = -1, star_light = -1, disc = -1, glow = -1;
    ModelId sparkle2 = -1; // game 2's common.gma model 38
    float party_spread = 0.5f; // how far out confetti starts: the party ball's radius less a paper's
    ModelId papers[5] = {-1, -1, -1, -1, -1};
    ModelId flares[7] = {-1, -1, -1, -1, -1, -1, -1};
};

// a fixed pool: the list is reserved this big at load and never grows past it
static constexpr std::size_t max_effects = 600;

struct Effects {
    EffectModels models;
    std::uint32_t seed = 1;
    std::vector<Effect> list;
};

// `common` is the models of game 1's init/common.gma
void load_effects(Effects& effects, const std::map<std::string, ModelId>& common, const Disc& disc2,
                  Renderer& renderer);
// none when the pool is full
Effect* add_effect(Effects& effects, EffectKind kind, Vec3 pos, Vec3 vel);
// after every world step
void step_effects(Effects& effects, const StageView& view, const Stage& stage, const World& last,
                  const World& world);
// a sparkle that drifts down to the floor (game 2's twinkles on its stages). decomp: effect_levitate_init
void add_twinkle(Effects& effects, const StageView& view, const Stage& stage, const World& world, Vec3 pos);
// a goal's party ball opens; `vel` the ball's that opened it
void add_party_burst(Effects& effects, Vec3 pos, Vec3 vel);
// who looks, and the camera at the last step and this one: a spark streaks as far as it moved on
// the screen in a step
struct EffectViewer {
    int player = -1;
    bool moved = false;
    Mtx step_from, step_to;
    float aspect = 4.0f / 3; // its view's width over height
};
void draw_effects(const Effects& effects, float part, Scene& scene, const EffectViewer& viewer);
// `base` is where level ground is
void draw_lens_flare(const EffectModels& models, const StageView& view, const Mtx& base,
                     Scene& scene);
