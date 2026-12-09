#pragma once
// Monkey Target's own things: the open balls, the items, the wind's arrow.
#include "disc/disc.hpp"
#include "render/frame.hpp"
#include "view/ball.hpp"
#include "view/sets_ahead.hpp"
#include "world/world.hpp"

struct Monkeys;
struct Renderer;
struct Stage;
struct StageView;

struct TargetView {
    bool loaded = false; // or tried to
    ModelId first = -1;  // m_pilot.gma's model 0
    // in the common set
    ModelId banana = -1, bunch = -1, shadow = -1;
    float banana_radius = 1, bunch_radius = 1, spike_radius = 1;
    // game 2's: m_tar2.gma's model 0, and from its common.gma the score x
    bool loaded2 = false;
    ModelId first2 = -1, score2 = -1;
    Ball2Models balls2; // game 2's balls and halves, the monkeys'
};

// starts reading its files while its stage comes in (`two` game 2's too)
void read_target_ahead(const TargetView& view, SetsAhead& ahead, const Disc& disc, const Disc& disc2, bool two);
void load_target_view(TargetView& view, SetsAhead& ahead, const Disc& disc, const Monkeys& monkeys,
                      Renderer& renderer);
void load_target_view2(TargetView& view, SetsAhead& ahead, const Disc& disc, const Monkeys& monkeys,
                       Renderer& renderer);
// as `player` sees it, `part` of the way from the last step to this one; `aspect` is the window's;
// `screens` the views at this machine (Monkeys::screens)
void draw_target(const TargetView& view, const StageView& place, const Stage& stage, const World& last,
                 const World& world, int player, int screens, float part, float aspect, Scene& scene);
// the gliding balls' wings, in the sea's mirror
void draw_target_wings(const TargetView& view, const World& last, const World& world, int player, int screens,
                       float part, Scene& scene);
// this ball is drawn open, in place of the usual shells
bool draws_open(const World& world, int player);
// the ball split into wings, `spread` of full_spread open; Monkey Dogfight's too
void draw_open_ball(const TargetView& view, const Mtx& place, int ball_colour, float spread, float lift,
                    bool crashed, float opacity, Scene& scene);
// game 2's: its own halves of that kind (decomp2: pilot2_draw_wings, dogfight_draw_wings); `full_lift` lifts the halves as if wide open
void draw_open_ball2(const TargetView& view, const Mtx& place, int ball_colour, float spread, float lift,
                     bool full_lift, int kind, float opacity, Scene& scene);
