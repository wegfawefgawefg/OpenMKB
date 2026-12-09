#pragma once
// Monkey Soccer's replay of a goal. The world doesn't keep the last four seconds: the view records
// them from every step it sees, and while the world shows the replay it draws from the recording.
// decomp2: mini_futsal.c futsal_record, futsal_find_goal, futsal_show_replay (FutsalFrame, FutsalReplay)
#include "world/soccer.hpp"

#include <array>
#include <cstdint>

struct World;

inline constexpr int soccer_replay_frames = 240;
inline constexpr float soccer_replay_speed = 0.25f; // world steps per recorded frame: 4

// one man as he is drawn
struct SoccerManPose {
    Vec3 pos;
    Vec3 vel; // a frame's way
    Quat ball_rot;
    SoccerDir face;
    std::int8_t mot_scene, mot_state, mot_sub;
    std::int8_t mirror;
    std::int8_t tackle;
    float mot_frame; // * 4, as SoccerMan::mot_frame
};

// what is drawn this frame: the world's, or the recording's in a replay
struct SoccerPoses {
    bool replay = false;
    Vec3 ball_pos;
    Quat ball_rot;
    std::array<SoccerManPose, soccer_men> men;
};

// a recorded step. decomp2: FutsalFrame
struct SoccerFrame {
    std::uint32_t tick; // the world's
    Vec3 ball_pos;
    Quat ball_rot;
    std::int8_t kicker;
    std::int8_t kick; // the ball was kicked in this step
    std::array<SoccerManPose, soccer_men> men;
};

// decomp2: FutsalGoalKick
struct SoccerGoalKick {
    int frame;      // in SoccerReplay::frames
    int man;
    unsigned flags; // 1 a pass to a team-mate, 2 the scorer's, 4 the goal, 8 after a pass, 0x10 won, 0x20
};

// decomp2: FutsalGoal
struct SoccerGoal {
    int team = 0;
    int scorer = 0;
    int scorer_kick = 0;
    int count = 0;
    std::array<SoccerGoalKick, 8> kicks{};
};

// decomp2: FutsalReplay
struct SoccerReplay {
    std::array<SoccerFrame, soccer_replay_frames> frames{};
    int cur = 0;      // recorded last
    int recorded = 0; // frames that hold something, at most all
    int start = 0, end = 0;
    std::uint32_t shown_from = 0; // the world's tick the replay began at
    bool showing = false;
    SoccerGoal goal;
};

// after every world step: records it, or sets the replay up as it begins
void step_soccer_replay(SoccerReplay& replay, const World& world);
// the men and the ball to draw, `part` of the way from `last` to `world`: in a replay the recording's
SoccerPoses soccer_poses(const SoccerReplay& replay, const World& last, const World& world, float part);
// how far the replay is, 0..1 (FutsalCamera::time)
float soccer_replay_time(const SoccerReplay& replay, const World& world, float part);
