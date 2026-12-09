#pragma once
// Turning your own camera with the mouse or a pad's right stick. The yaw goes to the world with the
// controls, because the ball is steered by where the camera looks; the pitch is only for this machine.
// Where the original has a camera the C stick turns, the mouse is that C stick; elsewhere it does nothing.
#include "input/devices.hpp"
#include "world/world.hpp"

// what turning does for this player where they are now
LookUse look_use(const World& world, int player);
// the mouse moved by this much
void look_mouse(CameraLook& look, const Settings& settings, float x, float y);
// the right stick is held here
void look_stick(CameraLook& look, const Settings& settings, Stick stick, float dt);
// once a frame: while not turned, the yaw is the one drawn (the world's camera between its last two
// steps) and the pitch eases back, so a turn starts exactly where the camera is
void look_follow(CameraLook& look, const PlayCamera& last, const PlayCamera& now, float part, float dt);
// the mouse's C stick, for a player at the keyboard in mouse look
void look_c_stick(CameraLook& look, const Settings& settings, bool mouse, float rest, float dt, PadInput& pad);
// into the controls
void look_to_pad(const CameraLook& look, PadInput& pad);
