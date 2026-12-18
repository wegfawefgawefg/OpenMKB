#pragma once
// What an on-screen prompt shows: a game action, as the button, key or stick a seat's own device
// has for it. src/screens/prompts.hpp draws it.
#include "settings.hpp"

#include <SDL3/SDL.h>
#include <array>
#include <cstdint>

struct InputDevices;

// the kinds of device, as far as their buttons' pictures go
enum class PadKind : std::uint8_t {
    keyboard, // and the mouse
    xbox,
    playstation,
    playstation5, // the same, but Create where the PS4 has Share
    nintendo,     // Switch Pro and Joy-Cons: SDL's south is B
    gamecube,     // a GameCube pad on an adapter
    steam_deck,
    generic,
};
inline constexpr int pad_kinds = 8;

// what a prompt is for; each is one of the bindings, or a stick
enum class Action : std::uint8_t {
    accept,
    back,
    pause,
    retry,
    move,       // the stick: roll, aim
    spin_left,  // L
    spin_right, // R
    look,       // the C stick, a pad's right stick, the mouse: turns a camera
    watch,      // Y: Story's board plays its world's scene
};

// what shows an action on one device
enum class ControlKind : std::uint8_t {
    none,       // unbound
    pad_button, // code: an SDL_GamepadButton
    key,        // code: an SDL_Scancode
    pad_stick,  // the left stick
    key_stick,  // the keys that push the stick
    look_stick, // the C stick, or a pad's right stick
    mouse,      // moved
};
struct Control {
    ControlKind kind = ControlKind::none;
    int code = -1;
};

// what each seat at this machine plays with now, and the settings that say which button is which
struct PromptDevices {
    std::array<PadKind, 4> seats = {PadKind::keyboard, PadKind::generic, PadKind::generic, PadKind::generic};
    // what is printed on each seat's south, east, west and north buttons (SDL_GamepadButtonLabel)
    std::array<std::array<std::uint8_t, 4>, 4> faces{};
    // the first pad's, for a pad's buttons shown to a seat on the keys (the controller bindings page)
    PadKind first_pad = PadKind::generic;
    std::array<std::uint8_t, 4> first_faces{};
    const Settings* settings = nullptr;
};

PadKind pad_kind_of(SDL_GamepadType type);
// a pad's kind by name, for captures: keys, xbox, ps4, ps5, switch, gamecube, deck, generic; false if none
bool pad_kind_named(const char* name, PadKind& kind);
// what SDL says such a pad has printed on its south, east, west and north buttons
std::array<std::uint8_t, 4> face_labels_of(PadKind kind);
// the first pad's kind (generic with none)
PadKind first_pad_kind(const InputDevices& devices);
// seat 0 is the keyboard when it was used last or there is no pad
void prompt_devices_read(PromptDevices& prompts, const InputDevices& devices, const Settings& settings);

// the SDL button a binding reads on this kind of pad: "Nintendo layout" swaps the face buttons so
// that A is the right one, as printed
int pad_button_for(const Settings& settings, PadKind kind, BoundButton bound);
// the same for the free camera's
int pad_free_button_for(const Settings& settings, PadKind kind, FreeBind bound);
// what a pressed button is stored as, so that pad_button_for gives it back
int pad_button_to_store(const Settings& settings, PadKind kind, int button);

Control action_control(const PromptDevices& prompts, int seat, Action action);
