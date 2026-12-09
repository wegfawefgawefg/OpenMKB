#pragma once
// What a Monkey Race has besides its track and balls: what lies and flies about, the marks over
// the racers and the map in the corner.
#include "disc/disc.hpp"
#include "formats/model.hpp"
#include "render/frame.hpp"
#include "view/ball.hpp"
#include "view/stage_view.hpp"
#include "world/world.hpp"

#include <future>
#include <vector>

// its models as read from the discs, before they go up
struct RaceFiles {
    ModelSet set, set2, marks2;
    bool has_set = false, has_set2 = false, has_marks2 = false;
};

struct RaceView {
    ModelId models = -1;       // test/init/m_race's first
    std::vector<float> radius; // of each
    ModelId models2 = -1;      // game 2's init/m_race
    std::vector<float> radius2;
    // game 2's init/common.gma COM markers: one view's, then a split view's
    ModelId com_marks2 = -1;
    float com_mark2_radius[2] = {1, 1};
    Vec3 com_mark2_centre[2] = {};
    bool tried = false;        // to load them
    std::future<RaceFiles> reading; // read on its own thread while the track comes in (read_race_ahead)
};

// starts reading its models while the track is still coming in, so the first frame of the race
// only puts them up
void read_race_ahead(RaceView& view, const Disc& disc, const Disc& disc2);

// the colour a racer's ball and what stands for it have
Colour racer_colour(const World& world, int racer);
// loads its models the first time
void draw_race(RaceView& view, const StageView& stage_view, const BallModels& balls,
               const Disc& disc, const Disc& disc2, Renderer& renderer, const Stage& stage, const World& last,
               const World& world, int player, float part, Scene& scene);
// in a scene of its own over the rest
void draw_race_map(const RaceView& view, const StageView& stage_view, const World& last,
                   const World& world, int player, float part, float aspect, Scene& scene);
// before the start the camera comes back along the track to the racers; false when it doesn't
bool race_fly_by(const Stage& stage, const World& world, int player, float part, Mtx& camera);
// the ball of one that is hit or coming back isn't drawn
bool racer_hidden(const World& world, int racer);
bool racer_without_ball(const World& world, int racer);
