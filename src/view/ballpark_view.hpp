#pragma once
// Monkey Baseball's and Monkey Tennis's views. They have no stage file: their own models (the
// stadium, the court), their own lights, and a camera the world steers for each player.
#include "disc/disc.hpp"
#include "render/frame.hpp"
#include "world/world.hpp"

#include <span>

struct Renderer;
struct View;
struct GameData;
struct ModelSet;
struct Stage;

// baseball_view.cpp: copies of the stadium's sign wall with the pockets' signs for each draw, after the set's own
void add_sign_models(ModelSet& set);

struct BallparkView {
    bool loaded = false;       // or tried to
    ModelId stadium = -1;      // stage/mdl_banana_st.gma's first
    std::vector<std::string> stadium_names; // its models' names, which the stadium's groups draw by
    std::array<float, 7> ramp_seconds = {}; // where each jump board's motion is (baseball_view.cpp)
    std::uint32_t ramp_steps = 0;           // the world.s tick when they last moved
    ModelId signs = -1;        // its sign wall once for each draw (baseball_view.cpp)
    ModelId baseball = -1;     // stage/bball_obj.gma's first: the bat, the glove, the ball
    std::array<ModelId, 3> courts = {-1, -1, -1}; // tennis/mdl_map_c, _g, _h's first
    std::array<int, 3> court_models = {}; // how many each has
    ModelId tennis = -1;       // tennis/mdl_tennis.gma's first: the ball, its shadow, the rackets
    ModelId tags = -1;         // game 2's init/common.gma 1, 3, 5, 7 (1P to 4P) and 9 (COM): over the players
};

void load_ballpark_view(BallparkView& view, const Disc& disc2, Renderer& renderer);
// a scene for each of `players`, as add_view does for a stage
void add_ballpark_views(View& view, GameData& data, Renderer& renderer, std::span<const int> players, float alpha,
                        Frame& frame);
// in baseball_view.cpp and tennis_view.cpp: their things in one scene. `stadium` is the stadium's stage
// (stage 301), `first` the first frame of this game
void draw_baseball(BallparkView& view, const Stage* stadium, const World& world, bool first, Scene& scene);
void draw_tennis(const BallparkView& view, const World& last, const World& world, float part, Scene& scene);
// the draw's wheel in front of the camera (`eye` looking at `at`)
void draw_baseball_wheel(const BallparkView& view, const World& last, const World& world, float part, Vec3 eye,
                         Vec3 at, Scene& scene);
