#pragma once
// What hangs in a goal: the tape that tears, the party ball that opens, the time in its sign. They
// are only looked at: none of them moves a ball.
#include "render/frame.hpp"
#include "world/world.hpp"

#include <vector>

struct ModelSet;

// the tape is eight cross-cuts joined up; each strip between two is a model with two bones
inline constexpr int tape_cuts = 8;

struct GoalModels {
    ModelId strips[tape_cuts - 1];
    ModelId small_digits[10];
    ModelId large_digits[10];
    ModelId party_ball;
    ModelId party_ball_halves[2];
    float tape_height; // over the goal's foot
};

struct TapeCut {
    Vec3 pos; // in the goal's space, like the rest
    Vec3 normal;
    Vec3 vel;
};

struct GoalView {
    TapeCut cuts[tape_cuts];
    bool joined[tape_cuts - 1]; // a cut to the next
    float held_y;               // how high the tape's ends are
    float floor_y;
    int torn_steps; // since it was, 0 while it's whole
    // the party ball, in its group's space
    Vec3 hang; // the way it hangs from its hook, one long
    Vec3 swing;
    Vec3 middle;
    float open; // to 1
    float open_speed;
    int open_steps; // 0 while it's shut
};

// before the set is uploaded: adds the tape's strips to it, and says where they are
void add_tape_strips(ModelSet& naomi, const std::string& tape, int out[tape_cuts - 1],
                     float& tape_height);
void start_goals(std::vector<GoalView>& goals, const GoalModels& models, const World& world,
                 const Stage& stage);
void step_goal_views(std::vector<GoalView>& goals, const GoalModels& models, const World& world,
                     const Stage& stage);
// `place` is the goal's group's
void draw_goal(const GoalView& view, const GoalModels& models, const StageGoal& goal,
               const Mtx& place, int clock, Scene& scene);
