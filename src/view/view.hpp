#pragma once
// This machine's picture of the world. It follows the world and never changes it: smooth poses
// between steps, the monkeys' animation, particles, shaking.
#include "render/frame.hpp"
#include "view/billiards_view.hpp"
#include "view/boat_view.hpp"
#include "view/shot_view.hpp"
#include "view/apes.hpp"
#include "view/ballpark_view.hpp"
#include "view/bowling_view.hpp"
#include "view/commend_view.hpp"
#include "view/effects.hpp"
#include "view/ending_view.hpp"
#include "view/name_entry_view.hpp"
#include "view/name_entry2_view.hpp"
#include "view/dogfight_view.hpp"
#include "view/soccer_camera.hpp"
#include "view/soccer_net.hpp"
#include "view/soccer_overlay.hpp"
#include "view/soccer_replay.hpp"
#include "view/soccer_view.hpp"
#include "view/fight_view.hpp"
#include "view/free_camera.hpp"
#include "view/goal_replay.hpp"
#include "view/menu_stage.hpp"
#include "view/minimap.hpp"
#include "view/monkeys.hpp"
#include "view/overview.hpp"
#include "view/race_view.hpp"
#include "view/stage2_view.hpp"
#include "view/stage_things.hpp"
#include "view/stage_view.hpp"
#include "view/target_view.hpp"
#include "view/load_stage2.hpp"
#include "view/sets_ahead.hpp"
#include "world/world.hpp"

#include <array>
#include <future>
#include <memory>
#include <span>
#include <vector>

struct GameData;
struct Renderer;

// a camera its player turns, fresher than the world's
struct Aim {
    bool on = false;
    int yaw = 0;
    int pitch = 0; // up from the world's
    int orbit = 0; // a watcher's turn about the ball, whatever the camera does
};

// a friend's view, small in a corner of a player's own
struct CornerView {
    int player = 0;
    Aim aim;
    std::array<float, 4> rect{}; // as Scene::rect
};

// the next stage to play, read on its own thread and put up a set a frame beside the one shown
struct StageLoad {
    int stage = -1; // being read or put up, -1 none
    bool two = false;
    std::future<std::unique_ptr<StageFiles>> reading;
    std::future<std::unique_ptr<Stage2Files>> reading2;
    std::unique_ptr<StageFiles> arriving;
    std::unique_ptr<Stage2Files> arriving2;
    StageView building;
    Stage2View building2;
    bool up = false;    // all on the GPU: in place of the last on the next frame, so its first draw has a frame of its own
    bool wait = false;  // captures: read and put up at once, so every run draws the same frames
    bool shown = false; // the last frame drew a stage: it stays up till the next is in
};

struct View {
    std::array<Aim, 4> aims{}; // of each player view_frame is given
    std::vector<CornerView> corners; // drawn after them, without shadows
    int fov = 92;                  // from the settings
    float camera_distance = 100;   // the setting's, eased as the wheel moves it (screens/mouse_gauge.cpp)
    float hud_zoom = 1; // the HUD's UI scale, for 3D that sits in it (golf's map)
    // the attract replays' camera 48: its fov over the original's 60, and game 2's focus blur in pixels
    // of 640 (screens/attract_replay_eye.cpp); view_step puts them back
    float replay_zoom = 1, replay_blur = 0;
    World previous; // the world a step ago, to blend from
    World current;
    GoalReplay goal_replay; // what current shows while the world waits through a replay
    Monkeys monkeys;
    BallApes apes; // game 2's monkeys on game 2's screens
    CommendView commend; // game 2's prize-giving
    EndingView ending;   // game 1's ending
    NameEntryView names; // game 1's name entry
    NameEntry2View names2; // game 2's
    TextureId wormhole_shine = no_texture; // common.gma model 94's picture, in the wormholes' ripples
    StageView stage;
    RaceView race;
    Stage2View stage2; // game 2's
    MenuStage menu_stage;
    Effects effects;
    TargetView target;
    float aspect = 4.0f / 3; // the window's
    int split_two = 0, split_three = 0; // Settings' layouts of two and three views
    ProbeAnswers probes;     // the renderer's depth probes, a frame late
    StageThings things;
    StageThings things2; // game 2's
    BowlingView bowling;
    FightView fight;
    DogfightView dogfight;
    SoccerView soccer;
    SoccerCamera soccer_camera; // what every seat sees soccer through
    SoccerReplay soccer_replay;
    SoccerOverlay soccer_overlay;
    SoccerNet soccer_net;
    BilliardsView billiards;
    BoatView boat;
    ShotView shot;
    BallparkView ballpark; // baseball's and tennis's
    Stage open_air;        // theirs: no stage file
    Overview overview;     // the pause menu's View stage
    FreeCamera free;       // this machine's own eye, flown anywhere
    Minimap minimap;       // game 2's, this machine's
    Minimap minimap1;      // game 1's
    StageLoad load;
    SetsAhead sets_ahead; // a party game's files, read as its stage comes in (party_load.cpp)
};

// once, before the first step: what every stage needs, from the discs
bool view_load(View& view, GameData& data, Renderer& renderer, std::string& error);
// the number of what is around the stage, in its own game's list
int stage_background(const View& view);
// the stage being played has its models here
bool stage_loaded(const View& view);
// after every world step
void view_step(View& view, GameData& data, const World& world);
// builds the frame, `alpha` of the way from the last step to the next, as these players (the ones at
// this machine) see it: a part of the window each
void view_frame(View& view, GameData& data, Renderer& renderer, std::span<const int> players,
                float alpha, Frame& frame);
// where in the window the nth of so many sees the game (Scene::rect)
std::array<float, 4> view_rect(const View& view, int index, int count);
