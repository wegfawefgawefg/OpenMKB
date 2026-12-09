#pragma once
// The pause menu's View stage: the camera orbits the stage while it moves on a clock of its own, with
// nobody on it. decomp: view.c (ev_view_init, ev_view_main), decomp2: view.c, the same.
// Only this machine sees it: the world goes on (or, alone, stays paused) under it.
#include "render/frame.hpp"
#include "world/world.hpp"

#include <memory>

struct GameData;
struct Renderer;
struct View;

// where the camera is, as the original keeps it (StageViewInfo)
struct Orbit {
    Vec3 middle = {0, 0, 0}; // of the ball round the stage
    float reach = 0;         // its radius * 1.1313
    float zoom = 0.75f;      // 0.5 to 1 of the reach
    int yaw = 0;             // the turn about the stage
    int look_up = 0;         // the C stick's look, eased toward it
    int look_side = 0;
};

// a step's controls, as the original's pad gives them: the stick -60 to 60, the C stick the same. The
// mouse's turn (65536ths) since the last step goes straight to the look, which stays where it's left
struct OverviewControls {
    int stick_x = 0, stick_y = 0;
    int c_x = 0, c_y = 0;
    float mouse_side = 0, mouse_up = 0;
};

struct Overview {
    bool on = false;
    bool started = false; // the stage was there to start from
    int stage = 0;          // the one it started on: online the party may go on to the next
    Game game = Game::one;
    Orbit before, now;    // the last step's and this one's: frames blend them
    int steps = 0;        // of its own clock
    std::uint32_t tick = 0; // the world's when it began
    std::uint32_t world_tick = 0; // the world's at the last step: when it stays, the background is ours to move
    bool mouse_holds = false; // the mouse moved the look last: the C stick's spring lets it be
    double seconds = 0; // not stepped yet
    float mouse_x = 0, mouse_y = 0; // pixels the mouse moved since the last step
    // the stage on that clock, no balls: the last step's and this one's
    std::unique_ptr<World> last = std::make_unique<World>();
    std::unique_ptr<World> world = std::make_unique<World>();
};

void start_overview(Overview& overview);
// one step of the original's 60 a second
void step_overview(Overview& overview, View& view, GameData& data, const OverviewControls& controls);
// the whole window's one view of it, `part` of the way from the last step to this one
void overview_frame(Overview& overview, View& view, GameData& data, Renderer& renderer, float part, Frame& frame);
