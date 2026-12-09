#pragma once
// Monkey Soccer's goal net, a cloth the ball pushes out after a goal. One net, drawn at both goals.
// decomp2: mini_futsal.c part 7, futsal_net_init, futsal_net_reset, futsal_net_main (FutsalNet)
#include "disc/disc.hpp"
#include "render/frame.hpp"
#include "view/soccer_replay.hpp"

#include <vector>

struct Renderer;
struct World;

// decomp2: FutsalNetPoint
struct SoccerNetPoint {
    bool fixed = false; // tied to the frame
    int side = 0;       // first 1 back, 2 top, 3 and 4 sides, 0 none; then bits: 1 back, 2 top, 4, 8 sides
    float weight = 0;   // how loose: 0 fixed, 2, 8, 32 ...
    Vec3 pos, prev, vel;
    Vec3 rest;  // where it hangs
    Vec3 model; // where the model has it
};

// decomp2: FutsalNetLink
struct SoccerNetLink {
    int a, b;
    float len;
};

struct SoccerNet {
    bool loaded = false; // or tried to
    ModelId model = -1;  // NET_vtx, each vertex on its point's bone
    std::vector<SoccerNetPoint> points;
    std::vector<SoccerNetLink> links;
    float max_x = 0, max_z = 0, min_z = 0;
    SoccerStage seen = SoccerStage::none;
};

void load_soccer_net(SoccerNet& net, const Disc& disc, Renderer& renderer);
// after every world step, the ball as it is drawn
void step_soccer_net(SoccerNet& net, const World& world, const SoccerPoses& poses);
void draw_soccer_net(const SoccerNet& net, Scene& scene);
