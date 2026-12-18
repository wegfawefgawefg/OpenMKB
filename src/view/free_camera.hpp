#pragma once
// The free camera: this machine's own eye, flown anywhere, through anything, past the stage's edges.
// It never touches the World. It starts where the game's camera was last drawn, and while it's on
// it takes the place of that camera in the view and in the cutscene player (free_camera_take).
// It moves every frame drawn, not on the 60 Hz steps, so it's smooth at any frame rate.
#include "math/vec.hpp"

struct Scene;

// a frame's controls, each -1 to 1; turns in degrees since the last frame
struct FreeControls {
    float forward = 0, right = 0, up = 0;
    bool fast = false;
    float turn_side = 0, turn_up = 0; // degrees: left and up are positive
};

struct FreeCamera {
    bool on = false;
    bool in_scene = false;     // opened over a cutscene, an ending or the theatre: the scene goes on
    bool scene_paused = false; // and is held
    bool hud_hidden = false;   // nothing 2D: for clean pictures
    Vec3 eye = {0, 0, 0};
    float yaw = 0, pitch = 0; // radians: yaw 0 looks down -z, pitch up from level
    float roll = 0;           // radians about where it looks: the game's on entry, eased level
    Vec3 velocity = {0, 0, 0};
    float fov_y = 60;
    // the game's camera last drawn while the free one was off: where it starts, and what reset goes back to
    Mtx game = {};
    float game_fov_y = 60;
    bool seen_game = false;
    float mouse_x = 0, mouse_y = 0; // pixels the mouse moved since the last frame
    unsigned pressed = 0;           // its keys and buttons pressed since the last frame, a bit each (FreeBind)
    bool leave_pressed = false;     // Escape, a pad's B or Start
    bool back_to_pause = false;     // opened from the pause menu: leaving goes back to it
};

// on, at the game's camera
void free_camera_start(FreeCamera& free);
// back to the game's camera, still on
void free_camera_reset(FreeCamera& free);
// a frame's flight
void fly_free_camera(FreeCamera& free, const FreeControls& controls, float seconds);
// where a scene's camera is chosen: off, the game's is kept for later; on, the free one replaces it
void free_camera_take(FreeCamera& free, Scene& scene);
// the world to camera matrix
Mtx free_camera_matrix(const FreeCamera& free);
