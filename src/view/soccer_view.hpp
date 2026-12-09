#pragma once
// Monkey Soccer's own things: the ball, and the men, each an ape in his team's see-through ball.
#include "disc/disc.hpp"
#include "render/frame.hpp"
#include "view/sets_ahead.hpp"
#include "view/ape2.hpp"
#include "view/soccer_replay.hpp"
#include "world/world.hpp"

struct Renderer;

inline constexpr int soccer_kits = 10; // m_fut2.gma's team balls: the four's, twice, then the keepers'

struct SoccerView {
    bool loaded = false; // or tried to
    ModelId first = -1;  // m_fut2.gma's model 0
    ModelId kits = -1;   // the man's ball models in each kit: [kit][near 22, 23, far 28, 29]
    ApeCast cast;
    std::array<Ape, soccer_men> apes;
    std::array<int, soccer_men> ape_chara{}; // what each ape was started as, -1 none
};

// starts reading its files while its stage comes in
void read_soccer_ahead(const SoccerView& view, SetsAhead& ahead, const Disc& disc2);
// its apes, the next one; false when all are up
bool put_up_soccer_ape(SoccerView& view, SetsAhead& ahead, const Disc& disc2, Renderer& renderer);
void load_soccer_view(SoccerView& view, SetsAhead& ahead, const Disc& disc, Renderer& renderer);
// after every world step. decomp2: futsal_ape_thread
void step_soccer_view(SoccerView& view, const World& world, const SoccerPoses& poses);
// the men and ball as `poses` has them (the world's, or the replay's)
void draw_soccer(const SoccerView& view, const World& world, const SoccerPoses& poses, float part, Scene& scene);
