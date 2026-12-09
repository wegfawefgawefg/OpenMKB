#pragma once
// All stages' preview: the stage under the cursor, either game's, its moving parts moving, turning
// slowly in a box beside the list. Read off the frame and uploaded a set a frame, so the menus never
// wait; the last one shows till the next is in.
#include "screens/draw.hpp"
#include "stage/stage.hpp"
#include "view/load_stage2.hpp"
#include "view/stage_view.hpp"
#include "world/world.hpp"

#include <future>
#include <memory>

struct GameData;

// what the reading thread brings
struct PreviewFiles {
    Game game = Game::one;
    int stage = -1;
    std::unique_ptr<Stage> layout;
    std::unique_ptr<StageFiles> one;  // game 1's models
    std::unique_ptr<Stage2Files> two; // game 2's
};

struct StagePreview {
    // being read, then going up a set a frame
    std::future<PreviewFiles> reading;
    Game reading_game = Game::one;
    int reading_stage = -1;
    PreviewFiles arriving;
    StageView building;
    Stage2View building2;
    // the one shown, and its groups as they move in play
    Game game = Game::one;
    int stage = -1;
    std::unique_ptr<Stage> layout;
    StageView view;
    Stage2View view2;
    std::unique_ptr<World> moving, last_moving;
    Vec3 middle = {0, 0, 0}; // a ball round its models
    float radius = 1;
    std::uint32_t tick = 0;  // the canvas's, when it last moved
    std::uint32_t drawn = 0; // the canvas's, when it was last drawn
};

// the stage `stage` of `game` in the box (x, y, width, height of the 640x480 screen, before the UI
// scale) or, till it is in, the last one
void draw_stage_preview(StagePreview& preview, Canvas& canvas, GameData& data, Game game, int stage, float x,
                        float y, float width, float height);
// once nothing has drawn it for a while, its models go
void forget_stage_preview(StagePreview& preview, Renderer& renderer, std::uint32_t tick);
