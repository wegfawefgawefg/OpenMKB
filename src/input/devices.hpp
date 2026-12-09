#pragma once
// Pads, keyboard and mouse to the PadInput of each player at this machine (src/world/inputs.hpp).
// Players 1 to 4 are the pads in the order they were plugged in; the keyboard and the mouse join
// player 1, whose stick is whichever of the three is pushed furthest.
#include "input/prompts.hpp"
#include "settings.hpp"
#include "world/inputs.hpp"

#include <SDL3/SDL.h>
#include <array>
#include <string>
#include <vector>

inline constexpr int local_players = 4;

struct PadDevice {
    SDL_Gamepad* gamepad = nullptr;
    SDL_JoystickID id = 0;
    std::string guid;
    PadKind kind = PadKind::generic; // for its buttons' pictures, and the Nintendo layout
    std::array<std::uint8_t, 4> faces{}; // SDL_GetGamepadButtonLabel of south, east, west, north
    float north_held = 0; // seconds Y has been down, for the hold-to-retry
};

// what turning the camera does where the player is (look_use)
enum class LookUse : std::uint8_t {
    none,   // nothing: the original has no camera to turn here
    camera, // a course: the camera itself, our own
    c_rate, // the mouse is a C stick pushed as fast as it moves (a camera the C stick turns or walks)
    c_hold, // the mouse pushes a C stick that springs back once it rests (a view the C stick holds aside)
};

// a player turning their own camera (src/input/look.hpp), in 65536ths of a turn
struct CameraLook {
    bool on = false;
    LookUse use = LookUse::none;
    float yaw = 0;
    float pitch = 0;      // up from the usual
    float pitch_vel = 0;  // its ease back, a turn a second
    float still = 1e9f; // seconds since it was last turned: the original's camera leads while it rests
    float moved_x = 0, moved_y = 0; // the mouse since the last read, in pixels
    Stick c{};       // the mouse's C stick (LookUse::c_hold)
    Stick right{};   // the pad's right stick as it is now, camera mode or not (a watcher turns with it)
};

struct InputDevices {
    std::vector<PadDevice> pads;
    Stick keys{};  // the keyboard's stick, ramped
    Stick mouse{}; // the mouse's virtual stick: left where it was pushed
    bool mouse_steers = false; // moving it takes the ball, a pad's stick or the keys take it back
    bool flick_drag = false;   // MouseMode::flick: pressed, being dragged
    Stick flick{};             // and how far, in stick units
    bool mouse_grabbed = false;
    bool typing = false; // the keyboard writes text: it plays nothing
    std::uint16_t keys_held = 0; // player 1's buttons from the keyboard alone: the menus have their own keys
    std::uint16_t pad_held = 0;  // and from the first pad alone
    std::uint16_t keys_pushed = 0; // the stick keys held, as d-pad bits, not ramped: menus step on a tap
    bool on_keys = true; // player 1 last used the keyboard or mouse, not the pad
    int forced_kind = -1; // a capture's pretend pads (a PadKind), for their prompts
    std::array<CameraLook, local_players> looks{};
};

// the gamepad subsystem and the pads already plugged in; never called by a --frames run, so a
// headless run can't make a real controller buzz
bool input_start(InputDevices& devices);
void input_stop(InputDevices& devices);
// hotplug and the mouse; every event goes through here
void input_event(InputDevices& devices, const SDL_Event& event, const Settings& settings);
// the mouse is captured and moves the virtual stick only while playing a stage in a focused window
void input_set_mouse_grab(InputDevices& devices, SDL_Window* window, bool grab);
// each pad's centre becomes where its stick rests now (the sticks must be let go)
void input_recentre_pads(InputDevices& devices, Settings& settings);
// the first pad's stick (or the keys') as it is, and as the settings shape it, for the controls page
std::array<Stick, 2> input_stick_now(const InputDevices& devices, const Settings& settings);
// the next step's controls; dt is the seconds since the last call. Unfocused, the pads read as let go
void input_read(InputDevices& devices, Inputs& inputs, const Settings& settings, bool focused, float dt);
// shake the pad of this machine's seat for ms milliseconds, 0 to stop; strength 0 to 1, as one GameCube motor
void input_rumble(InputDevices& devices, int seat, float strength, int ms);
// the cameras' turns into the controls: done by input_read, and by a capture's script
void input_looks(InputDevices& devices, Inputs& inputs, const Settings& settings, float dt);
