#pragma once
// Every ball in the world with the monkey inside it.
#include "view/ball.hpp"
#include "view/monkey_models.hpp"
#include "world/world.hpp"

#include <map>
#include <string>

struct Monkeys {
    MotionSet motions;
    MonkeyModels models;
    BallModels balls;
    Ball2Models balls2;
    std::map<std::string, ModelId> common; // every model of init/common.gma, by name
    ModelId golf = -1; // init/m_golf.gma's first: the club, the flags
    ModelId golf2 = -1; // game 2's, loaded when its golf starts; -2 none
    ModelId bowl = -1; // init/m_bowl.gma's second: the little ball in a bowler's hand
    ModelId bat = -1;  // Monkey Baseball's, held by the batter (ballpark_view.cpp)
    std::array<ModelId, 4> rackets = {-1, -1, -1, -1}; // Monkey Tennis's, by monkey
    // the players with a view at this machine, set before drawing (decomp2: modeCtrl.unk30, which
    // picks game 2's ball kinds by how many share the screen)
    int screens = 1;
    std::array<MonkeyView, max_balls> views; // by World::balls
    std::array<std::uint8_t, max_balls> apes{}; // game 2's ape is drawn in it instead (apes.cpp)
    std::array<BallState, max_balls> last_states = {};
    // the attract demo's (screens/attract_demo.cpp): 0, or a pose motion from 1, with no ball round it
    std::array<std::uint8_t, max_balls> demo_poses = {};
    // and its looks: each one looks at its point in place of what is offered while demo_looks is set,
    // and its head is turned by x then y about the chest while demo_head_turns is (decomp: adv.c
    // adv_ape_thread's lookPoint windows, mot_ape_8008BFDC)
    std::array<std::uint8_t, max_balls> demo_looks = {};
    std::array<Vec3, max_balls> demo_look_points = {};
    std::array<std::uint8_t, max_balls> demo_head_turns = {};
    std::array<std::array<Angle, 2>, max_balls> demo_head_turn = {};
};

// from game 1's disc, once
bool load_monkeys(const Disc& disc, Renderer& renderer, Monkeys& monkeys, std::string& error);
// after every world step
void step_monkeys(Monkeys& monkeys, const World& world, const Stage& stage);
// a ball's turn and place, `part` of the way from the last step to this one
Mtx ball_place(const Ball& last, const Ball& ball, float part);
// as `player` sees it
float ball_opacity(const World& world, int player, int index);
// `part` of the way from the last step to this one, as `player` sees them: those on top of their
// own ball fade
void draw_monkeys(const Monkeys& monkeys, const World& last, const World& world, int player,
                  float part, Scene& scene);
