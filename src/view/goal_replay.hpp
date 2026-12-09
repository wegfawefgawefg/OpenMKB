#pragma once
// The replays after a goal and after an original fall-out, as each machine's view shows them. Every
// step of a try the stage's moving parts are kept here; while the World waits (StageEnd::goal_replay,
// the fall-out's 270 steps) the view draws the kept steps again, seen by the replay cameras. View
// only: the World never reads it. decomp: recplay.c (the recording), game.c
// submode_game_goal_replay_*, submode_game_ringout_main_func, camera.c camera_func_5, 7, 16 to 20;
// decomp2: the same in its game.c and camera.c
#include "world/world.hpp"

#include <memory>
#include <vector>

struct GameData;

// what moves as the stage is played: the original keeps the ball and the stage's lean. decomp:
// ReplayBallFrame, ReplayWorldFrame
struct ReplaySlice {
    std::int32_t stage_time;
    std::int32_t clock;
    std::uint16_t bananas_left;
    std::array<std::uint32_t, max_bananas / 32> bananas_taken;
    std::array<Jamabar, max_jamabars> jamabars;
    std::array<GroupPose, max_groups> groups;
    std::array<SwitchState, max_switches> switches;
    std::array<Player, max_players> players;
    std::array<Ball, max_balls> balls;
    std::array<Glove, max_players> gloves;
};

// which of the original's replays plays
enum class ReplayPart : std::uint8_t { none, goal, fall_drift, fall_close };

struct GoalReplay {
    std::vector<ReplaySlice> ring; // the newest steps kept
    int kept = 0;                  // steps kept this try; step k is ring[k % size]
    bool stopped = false;          // decomp: recplay_stop_recording
    std::uint32_t starts = 0;      // the try kept (World::starts)
    std::uint32_t tick = 0;        // the last step kept
    int goal_at = -1;              // the step the first ball went in
    int ball = -1;                 // that ball, or the fallen one
    ReplayPart part = ReplayPart::none;
    int first = 0;                 // the step the part's first frame shows
    int length = 0;                // u_timeOffset as it starts
    int camera_state = 0;          // the original's camera number
    PlayCamera camera{};
    Vec3 look_start;               // camera 20's place in the goal's space (lookAtStart)
    float away = 0;                // camera 20's (unk60)
    std::uint32_t random = 1;      // rand()
    std::unique_ptr<World> shown;  // what the view draws during a replay
};

// a step of the stage seen: kept, and what to draw, `world` itself or the replay. `cut`: the
// view jumps rather than eases from the last step
const World& step_goal_replay_view(GoalReplay& replay, GameData& data, const World& world, bool& cut);
