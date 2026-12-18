#pragma once
// What the player can set, saved in the user folder as s-expressions (settings.sexp).
#include "input/stick.hpp"
#include "world/inputs.hpp"

#include <SDL3/SDL.h>
#include <array>
#include <string>
#include <vector>

// the buttons a pad or key can give, in this order (the game's Button bits, src/world/inputs.hpp)
enum BoundButton { bound_a, bound_b, bound_x, bound_y, bound_z, bound_l, bound_r, bound_start, bound_retry,
                   bound_count };

// the free camera's own (screens/free_camera_run.cpp): open and leave it, fly up, fly down, fast, back to the
// game's camera, hide the 2D, hold a scene
enum FreeBind { free_open, free_up, free_down, free_fast, free_reset, free_hide, free_hold, free_bind_count };

// SDL_GamepadButton and SDL_Scancode numbers, -1 for none; a bindings page edits these
struct Bindings {
    std::array<int, bound_count> pad_button = {
        SDL_GAMEPAD_BUTTON_SOUTH,         SDL_GAMEPAD_BUTTON_EAST,           SDL_GAMEPAD_BUTTON_WEST,
        SDL_GAMEPAD_BUTTON_NORTH,         SDL_GAMEPAD_BUTTON_BACK,           SDL_GAMEPAD_BUTTON_LEFT_SHOULDER,
        SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, SDL_GAMEPAD_BUTTON_START,         SDL_GAMEPAD_BUTTON_RIGHT_STICK};
    std::array<int, bound_count> key = {SDL_SCANCODE_SPACE, SDL_SCANCODE_E, SDL_SCANCODE_Q,
                                        SDL_SCANCODE_F,     SDL_SCANCODE_V, SDL_SCANCODE_Z,
                                        SDL_SCANCODE_X,     SDL_SCANCODE_RETURN, SDL_SCANCODE_R};
    // keys that push the stick: up, down, left, right, and the one that holds it at half tilt
    std::array<int, 4> key_stick_wasd = {SDL_SCANCODE_W, SDL_SCANCODE_S, SDL_SCANCODE_A,
                                          SDL_SCANCODE_D};
    std::array<int, 4> key_stick_arrows = {SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_LEFT,
                                           SDL_SCANCODE_RIGHT};
    int key_walk = SDL_SCANCODE_LSHIFT;
    // the free camera's: all under the left hand on the keys. A pad's triggers fly up and down too
    std::array<int, free_bind_count> free_key = {SDL_SCANCODE_G, SDL_SCANCODE_SPACE, SDL_SCANCODE_C,
                                                 SDL_SCANCODE_LSHIFT, SDL_SCANCODE_R, SDL_SCANCODE_TAB,
                                                 SDL_SCANCODE_F};
    std::array<int, free_bind_count> free_pad = {
        SDL_GAMEPAD_BUTTON_DPAD_DOWN, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER,
        SDL_GAMEPAD_BUTTON_LEFT_STICK, SDL_GAMEPAD_BUTTON_NORTH,          SDL_GAMEPAD_BUTTON_WEST,
        SDL_GAMEPAD_BUTTON_SOUTH};
};

// where one pad rests (its guid is SDL's)
struct PadCentre {
    std::string guid;
    float x = 0, y = 0;
};

enum class MouseMode {
    off,  // the mouse never steers: keyboard and pad players aren't moved by a nudge
    tilt, // the mouse is a stick that stays where it's left
    roll, // every swipe pushes the ball, like rolling a bowling ball
    look, // the mouse turns the camera while it moves (the original's camera at rest), the keys roll the ball that way
    flick, // press, drag and let go: the ball is pushed the way it was dragged, a push that dies away
};

enum class QuickRetry {
    off,
    fast,    // Y held a moment, or the retry key
    instant, // Y pressed
};

struct Settings {
    std::string disc1, disc2; // the disc images
    bool fullscreen = true; // borderless; F11 changes it
    float ui_scale = 1;        // all the 2D: menus and pages up to 1, HUDs up to 2 (Canvas::zoom)
    int hud_width = 100;       // percent of the way out to a wide window's sides the corner pieces go (Frame::hud_width)
    bool aspect_43 = false;    // the 3D and 2D in the 4:3 box with bars, as the original's picture
    int fov = 92;              // degrees across a 16:9 view, 92 (the original's) to 130
    int camera_distance = 100; // percent of the original's, 100 to 300
    int friends_views = 1;     // small live views of others in the corners: 0, 1 or 3
    int split_two = 0;   // two views: 0 over each other, 1 side by side (game 2's wide screen)
    int split_three = 0; // three views: 0-2 the 1st, 2nd or 3rd seat's wide (game 2's SEPARATE), 3 quarters
    StickShape stick;
    std::vector<PadCentre> centres;
    Bindings bindings;
    MouseMode mouse_mode = MouseMode::off;
    float mouse_sensitivity = 0.004f; // stick units a pixel
    bool right_stick_camera = false;  // a pad's right stick turns the camera
    bool cutscenes = true; // Off skips every scene and ending; leading, the party's rule (World::cutscenes_off)
    float look_sensitivity = 0.1f;    // degrees a pixel
    bool look_invert = false;         // up is down
    bool system_cursor = false;       // the menus' mouse cursor is the system's, not the game's
    float key_ramp_seconds = 0.08f;   // keyboard stick, from rest to full
    float key_walk_tilt = 0.5f;
    QuickRetry quick_retry = QuickRetry::fast;
    FallOut fall_out = FallOut::original; // this machine's players', alone
    bool nintendo_accept_right = false; // a Nintendo pad's A (the right button) accepts, not its bottom one
    bool rumble = true; // the pads shake where the originals' did (view/rumble.hpp)
    std::string name = "Player";                 // in a party
    std::array<int, 4> monkeys = {0, 1, 2, 3};   // by seat at this machine
    std::array<int, 4> ball_colours = {0, 1, 2, 3};
    std::array<int, 4> gloves = {1, 1, 1, 1}; // carry the boxing glove, when everyone picks their own
    bool look_picked = false; // chose them: a party doesn't change them to ones nobody has
    bool party_open = false;                     // a party of ours is in the list for anyone
    float volume = 1, music = 1, effects = 1, voices = 1; // 0 to 1
    bool mono = false;
    bool vsync = true;
    int frame_cap = 0;      // frames a second at most; 0 for none
    bool show_fps = false;  // the frame rate in a corner
    int msaa = 2; // smooth edges: 2x runs well on a Steam Deck
    int render_scale = 100; // percent, or 0 for the GameCube's own 640x448 (render_scale_gamecube)
    bool send_reports = false;  // may crash and bug reports be sent
};

// the file's own values over the defaults; false and the defaults when there is no file
bool settings_load(Settings& settings);
bool settings_save(const Settings& settings);
