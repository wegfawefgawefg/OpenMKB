#pragma once
// Monkey Soccer's camera, the original's own: it frames the play, the replay and the celebration,
// turns at half time and before the match, and looks at the penalties. It only looks, so it is the
// view's, stepped once per world step; every seat at a machine sees through it.
// decomp2: mini_futsal.c part 8 (FutsalCamera, FutsalShot, FutsalPan)
#include "math/vec.hpp"
#include "view/soccer_replay.hpp"

#include <array>
#include <cstdint>

struct World;

// what the half time shot keeps in view: a man, or a place. decomp2: FutsalTarget
struct SoccerTarget {
    int man = -1;
    Vec3 pos = {0, 0, 0};
    float radius = 0;
};

// decomp2: FutsalShot
struct SoccerShot {
    int count = 0;
    int time = 0; // frames left
    Vec3 eye = {0, 0, 0};
    std::array<SoccerTarget, 16> targets{};
};

// a turn from one way to another without moving. decomp2: FutsalPan
struct SoccerPan {
    Vec3 eye = {0, 0, 0};
    int rot_x = 0, rot_y = 0, fov = 0;
    int end_rot_x = 0, end_rot_y = 0, end_fov = 0;
    int wait = 0; // frames before it begins
    int frame = 0, frames = 0;
    int phase = 0; // turns done
};

// decomp2: FutsalCamera, and futsal_camera_play's and futsal_turn_camera's statics
struct SoccerCamera {
    int fov = 0x1C00;   // up and down, 0x10000 a turn
    int fov_x = 0x2555; // across
    int rot_x = 0, rot_y = 0; // where it looks in play (turn)
    float tan_y = 0, tan_x = 0;
    bool cut = true; // jump to the new view
    int angle = 0;   // which of the 13 replay views
    float time = 0;  // how far a replay or celebration is, 0..1
    Vec3 eye = {0, 0, 0}, look_at = {0, 0, -1};
    Vec3 new_eye = {0, 0, 0}, new_look_at = {0, 0, -1};
    Vec3 prev_eye = {0, 0, 0}, prev_look_at = {0, 0, -1};
    SoccerShot shot;
    SoccerPan pan;
    int follow_timer = 30; // frames since what it follows changed
    bool follow_dribbler = false;
    int dribble_time = 0;
    Vec3 follow_at = {0, 0, 0};
    float follow_radius = 0;
    bool turning_x = false, turning_y = false;
    // drawn between the last two steps
    std::array<Vec3, 2> drawn_eye{}, drawn_look_at{};
    std::array<int, 2> drawn_fov{};
    bool drawn_cut = true;
    SoccerStage seen = SoccerStage::none; // the world's state a step ago
    float aspect = 4.0f / 3; // of the views, from the last frame drawn
};

// after every world step, from what is drawn (the replay's men in a replay)
void step_soccer_view_camera(SoccerCamera& camera, const World& world, const SoccerPoses& poses,
                             float replay_time);
// world to camera, `part` of the way from the last step to this one; `fov_y` in degrees
Mtx soccer_camera_matrix(const SoccerCamera& camera, float part, float& fov_y);

// soccer_framing.cpp: how the camera gets things in view
float tan_of(int angle);
void soccer_turn_camera(SoccerCamera& camera, int rot_x, int rot_y, int step, int slack);
void soccer_view_players(const SoccerPoses& poses, Vec3 center, float near, float scale, int team, int skip,
                         Vec3* points, float* radii, int& count);
void soccer_frame_points(SoccerCamera& camera, const Vec3* points, const float* radii, int count, int rot_x,
                         int rot_y);
void soccer_aim_camera(Vec3* points, const float* radii, int count, Vec3& out, float& fov, float aspect,
                       float scale);
void soccer_dirs_from(Vec3 eye, int count, Vec3* points, float* radii);
