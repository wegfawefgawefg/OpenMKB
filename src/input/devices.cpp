#include "input/devices.hpp"

#include "input/look.hpp"

#include <algorithm>
#include <cmath>

static constexpr std::uint16_t bound_bits[bound_count] = {button_a, button_b, button_x, button_y, button_z,
                                                          button_l, button_r, button_start, button_retry};
static constexpr float take_back = 0.3f;    // a stick pushed past this takes the ball from the mouse
static constexpr float roll_push = 1.5f;    // MouseMode::roll: a swipe, against MouseMode::tilt's
static constexpr float roll_seconds = 0.35f; // and how long its push lasts
static constexpr float trigger_down = 0.5f; // a trigger past this counts as the shoulder button
static constexpr float takes_pixels = 3;    // a mouse moved this far at once takes the ball (a nudge doesn't)
static constexpr float flick_seconds = 0.9f; // MouseMode::flick: how long its push lasts
static constexpr float flick_reach = 2;      // and its drag, against the stick modes' sensitivity
static constexpr float look_rest_seconds = 0.25f; // a turn held this long after the mouse or stick stops
static constexpr float fast_retry_seconds = 0.35f; // QuickRetry::fast: Y held this long

static void pad_add(InputDevices& devices, SDL_JoystickID id) {
    for (const PadDevice& pad : devices.pads) {
        if (pad.id == id) {
            return;
        }
    }
    SDL_Gamepad* gamepad = SDL_OpenGamepad(id);
    if (!gamepad) {
        SDL_Log("input: pad %u won't open: %s", static_cast<unsigned>(id), SDL_GetError());
        return;
    }
    char guid[40];
    SDL_GUIDToString(SDL_GetGamepadGUIDForID(id), guid, sizeof guid);
    const PadKind kind = pad_kind_of(SDL_GetGamepadType(gamepad));
    SDL_Log("input: pad %s (%s), kind %d", SDL_GetGamepadName(gamepad), guid, static_cast<int>(kind));
    std::array<std::uint8_t, 4> faces{};
    for (int b = 0; b < 4; ++b) {
        faces[static_cast<std::size_t>(b)] =
            static_cast<std::uint8_t>(SDL_GetGamepadButtonLabel(gamepad, static_cast<SDL_GamepadButton>(b)));
    }
    devices.pads.push_back({gamepad, id, guid, kind, faces, 0});
}

bool input_start(InputDevices& devices) {
    if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD)) {
        SDL_Log("input: no gamepads: %s", SDL_GetError());
        return false;
    }
    int count = 0;
    SDL_JoystickID* ids = SDL_GetGamepads(&count);
    for (int i = 0; i < count; ++i) {
        pad_add(devices, ids[i]);
    }
    SDL_free(ids);
    return true;
}

void input_stop(InputDevices& devices) {
    for (PadDevice& pad : devices.pads) {
        SDL_CloseGamepad(pad.gamepad);
    }
    devices.pads.clear();
}

void input_event(InputDevices& devices, const SDL_Event& event, const Settings& settings) {
    switch (event.type) {
    case SDL_EVENT_GAMEPAD_ADDED:
        pad_add(devices, event.gdevice.which);
        break;
    case SDL_EVENT_GAMEPAD_REMOVED:
        for (std::size_t i = 0; i < devices.pads.size(); ++i) {
            if (devices.pads[i].id == event.gdevice.which) {
                SDL_CloseGamepad(devices.pads[i].gamepad);
                devices.pads.erase(devices.pads.begin() + static_cast<std::ptrdiff_t>(i));
                SDL_Log("input: a pad left");
                break;
            }
        }
        break;
    case SDL_EVENT_MOUSE_MOTION: {
        if (!devices.mouse_grabbed || settings.mouse_mode == MouseMode::off) {
            break;
        }
        if (settings.mouse_mode == MouseMode::look) {
            devices.on_keys = true;
            look_mouse(devices.looks[0], settings, event.motion.xrel, event.motion.yrel);
            break;
        }
        if (settings.mouse_mode == MouseMode::flick) {
            if (devices.flick_drag) {
                devices.flick.x += event.motion.xrel * settings.mouse_sensitivity * flick_reach;
                devices.flick.y -= event.motion.yrel * settings.mouse_sensitivity * flick_reach;
                const float far = std::sqrt(devices.flick.x * devices.flick.x + devices.flick.y * devices.flick.y);
                if (far > 1.0f) {
                    devices.flick = {devices.flick.x / far, devices.flick.y / far};
                }
            }
            break;
        }
        if (std::abs(event.motion.xrel) + std::abs(event.motion.yrel) >= takes_pixels) {
            devices.mouse_steers = true;
        }
        if (!devices.mouse_steers) {
            break;
        }
        const float push = settings.mouse_mode == MouseMode::roll ? roll_push : 1;
        devices.mouse.x += event.motion.xrel * settings.mouse_sensitivity * push;
        devices.mouse.y -= event.motion.yrel * settings.mouse_sensitivity * push;
        const float length = std::sqrt(devices.mouse.x * devices.mouse.x + devices.mouse.y * devices.mouse.y);
        if (length > 1.0f) {
            devices.mouse.x /= length;
            devices.mouse.y /= length;
        }
        break;
    }
    case SDL_EVENT_KEY_DOWN:
        devices.on_keys = true; // player 1's prompts are the keys' from now on
        break;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        if (!devices.pads.empty() && devices.pads[0].id == event.gbutton.which) {
            devices.on_keys = false;
        }
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        devices.on_keys = true;
        devices.mouse_steers = devices.mouse_grabbed && settings.mouse_mode != MouseMode::look &&
                                settings.mouse_mode != MouseMode::off;
        if (event.button.button == SDL_BUTTON_RIGHT) {
            devices.mouse = {0, 0}; // level
        } else if (event.button.button == SDL_BUTTON_LEFT && devices.mouse_steers &&
                   settings.mouse_mode == MouseMode::flick) {
            devices.flick_drag = true;
            devices.flick = {0, 0};
        }
        break;
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (event.button.button == SDL_BUTTON_LEFT && devices.flick_drag) {
            devices.flick_drag = false;
            devices.mouse = devices.flick;
            devices.flick = {0, 0};
        }
        break;
    default:
        break;
    }
}

void input_set_mouse_grab(InputDevices& devices, SDL_Window* window, bool grab) {
    if (grab == devices.mouse_grabbed) {
        return;
    }
    SDL_SetWindowRelativeMouseMode(window, grab);
    devices.mouse_grabbed = grab;
    if (!grab) {
        devices.mouse = {0, 0};
        devices.flick_drag = false;
        devices.flick = {0, 0};
    }
}

static Stick pad_raw_stick(SDL_Gamepad* gamepad) {
    return {SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_LEFTX) / 32767.0f,
            -SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_LEFTY) / 32767.0f};
}

static Stick pad_look_stick(SDL_Gamepad* gamepad, const Settings& settings) {
    return stick_shape({SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_RIGHTX) / 32767.0f,
                        -SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_RIGHTY) / 32767.0f},
                       settings.stick);
}

static Stick centre_of(const Settings& settings, const std::string& guid) {
    for (const PadCentre& centre : settings.centres) {
        if (centre.guid == guid) {
            return {centre.x, centre.y};
        }
    }
    return {0, 0};
}

void input_recentre_pads(InputDevices& devices, Settings& settings) {
    for (const PadDevice& pad : devices.pads) {
        const Stick rest = pad_raw_stick(pad.gamepad);
        auto found = std::find_if(settings.centres.begin(), settings.centres.end(),
                                  [&](const PadCentre& c) { return c.guid == pad.guid; });
        if (found == settings.centres.end()) {
            settings.centres.push_back({pad.guid, rest.x, rest.y});
        } else {
            found->x = rest.x;
            found->y = rest.y;
        }
        SDL_Log("input: pad %s rests at %.3f %.3f", pad.guid.c_str(), rest.x, rest.y);
    }
}

static float length_of(Stick stick) {
    return std::sqrt(stick.x * stick.x + stick.y * stick.y);
}

// the keyboard's stick moves toward the keys held, no faster than the ramp
static void keys_step(InputDevices& devices, const Settings& settings, float dt) {
    Stick& stick = devices.keys;
    const bool* down = SDL_GetKeyboardState(nullptr);
    const Bindings& bind = settings.bindings;
    Stick target{0, 0};
    for (const auto& keys : {bind.key_stick_wasd, bind.key_stick_arrows}) {
        target.y += (keys[0] >= 0 && down[keys[0]]) - (keys[1] >= 0 && down[keys[1]]);
        target.x += (keys[3] >= 0 && down[keys[3]]) - (keys[2] >= 0 && down[keys[2]]);
    }
    target.x = std::clamp(target.x, -1.0f, 1.0f);
    target.y = std::clamp(target.y, -1.0f, 1.0f);
    devices.keys_pushed = static_cast<std::uint16_t>((target.y > 0 ? button_up : 0) | (target.y < 0 ? button_down : 0) |
                                                     (target.x < 0 ? button_left : 0) |
                                                     (target.x > 0 ? button_right : 0));
    const float length = length_of(target);
    if (length > 1.0f) {
        target = {target.x / length, target.y / length};
    }
    if (bind.key_walk >= 0 && down[bind.key_walk]) {
        target = {target.x * settings.key_walk_tilt, target.y * settings.key_walk_tilt};
    }
    const float step = dt / std::max(settings.key_ramp_seconds, 0.001f);
    stick.x += std::clamp(target.x - stick.x, -step, step);
    stick.y += std::clamp(target.y - stick.y, -step, step);
}

std::array<Stick, 2> input_stick_now(const InputDevices& devices, const Settings& settings) {
    if (devices.pads.empty()) {
        return {devices.keys, devices.keys};
    }
    const Stick rest = centre_of(settings, devices.pads[0].guid);
    const Stick raw = stick_recentre(pad_raw_stick(devices.pads[0].gamepad), rest);
    return {raw, stick_gate(stick_shape(raw, settings.stick), settings.stick)};
}

static std::uint16_t pad_buttons(PadDevice& pad, const Settings& settings, float dt) {
    std::uint16_t held = 0;
    for (int b = 0; b < bound_count; ++b) {
        const int button = pad_button_for(settings, pad.kind, static_cast<BoundButton>(b));
        if (button >= 0 && SDL_GetGamepadButton(pad.gamepad, static_cast<SDL_GamepadButton>(button))) {
            held |= bound_bits[b];
        }
    }
    // the d-pad, for menus
    static constexpr SDL_GamepadButton directions[4] = {SDL_GAMEPAD_BUTTON_DPAD_UP, SDL_GAMEPAD_BUTTON_DPAD_DOWN,
                                                        SDL_GAMEPAD_BUTTON_DPAD_LEFT, SDL_GAMEPAD_BUTTON_DPAD_RIGHT};
    static constexpr std::uint16_t direction_bits[4] = {button_up, button_down, button_left, button_right};
    for (int i = 0; i < 4; ++i) {
        if (SDL_GetGamepadButton(pad.gamepad, directions[i])) {
            held |= direction_bits[i];
        }
    }
    // the triggers are shoulder buttons too
    if (SDL_GetGamepadAxis(pad.gamepad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) > trigger_down * 32767) {
        held |= button_l;
    }
    if (SDL_GetGamepadAxis(pad.gamepad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) > trigger_down * 32767) {
        held |= button_r;
    }
    // Y held a moment, or pressed, is a quick retry
    const int y_button = pad_button_for(settings, pad.kind, bound_y);
    const bool north = y_button >= 0 && SDL_GetGamepadButton(pad.gamepad, static_cast<SDL_GamepadButton>(y_button));
    pad.north_held = north ? pad.north_held + dt : 0;
    const float hold = settings.quick_retry == QuickRetry::instant ? 0 : fast_retry_seconds;
    if (north && settings.quick_retry != QuickRetry::off && pad.north_held >= hold) {
        held |= button_retry;
    }
    return held;
}

static std::uint16_t key_buttons(const Settings& settings) {
    const bool* down = SDL_GetKeyboardState(nullptr);
    std::uint16_t held = 0;
    for (int b = 0; b < bound_count; ++b) {
        const int key = settings.bindings.key[static_cast<std::size_t>(b)];
        if (key >= 0 && down[key] && (bound_bits[b] != button_retry || settings.quick_retry != QuickRetry::off)) {
            held |= bound_bits[b];
        }
    }
    return held;
}

static PadInput to_pad_input(Stick stick, std::uint16_t held) {
    PadInput pad{};
    stick_to_pad(stick, pad.stick_x, pad.stick_y);
    pad.held = held;
    return pad;
}

void input_read(InputDevices& devices, Inputs& inputs, const Settings& settings, bool focused, float dt) {
    keys_step(devices, settings, dt);
    for (int player = 0; player < local_players; ++player) {
        inputs.pads[static_cast<std::size_t>(player)] = {};
    }
    // the pads, in the order plugged in; the unfocused window gets none of it
    for (CameraLook& look : devices.looks) {
        look.right = {};
    }
    Stick sticks[local_players] = {};
    std::uint16_t held[local_players] = {};
    for (std::size_t i = 0; i < devices.pads.size() && i < local_players && focused; ++i) {
        PadDevice& pad = devices.pads[i];
        const Stick rest = centre_of(settings, pad.guid);
        sticks[i] = stick_gate(stick_shape(stick_recentre(pad_raw_stick(pad.gamepad), rest), settings.stick),
                               settings.stick);
        held[i] = pad_buttons(pad, settings, dt);
        devices.looks[i].right = pad_look_stick(pad.gamepad, settings);
        if (settings.right_stick_camera) {
            look_stick(devices.looks[i], settings, devices.looks[i].right, dt);
        }
    }
    if (length_of(sticks[0]) > take_back) {
        devices.on_keys = false;
    } else if (length_of(devices.keys) > take_back) {
        devices.on_keys = true;
    }
    if (settings.mouse_mode == MouseMode::roll || settings.mouse_mode == MouseMode::flick) {
        const float left = std::exp(-dt / (settings.mouse_mode == MouseMode::roll ? roll_seconds : flick_seconds));
        devices.mouse = {devices.mouse.x * left, devices.mouse.y * left};
    }
    // player 1 also has the keyboard and the mouse
    if (focused) {
        if (!devices.typing && length_of(devices.keys) > length_of(sticks[0])) {
            sticks[0] = devices.keys;
        }
        if (length_of(sticks[0]) > take_back) {
            devices.mouse_steers = false;
            devices.mouse = {0, 0};
            devices.flick_drag = false;
        }
        if (devices.mouse_steers) {
            sticks[0] = stick_straight(devices.mouse);
        }
        devices.pad_held = held[0];
        devices.keys_held = devices.typing ? 0 : key_buttons(settings);
        held[0] |= devices.keys_held;
    } else {
        devices.keys_held = devices.pad_held = devices.keys_pushed = 0;
    }
    if (devices.typing) {
        devices.keys_pushed = 0;
    }
    for (int player = 0; player < local_players; ++player) {
        inputs.pads[static_cast<std::size_t>(player)] = to_pad_input(sticks[player], held[player]);
    }
    input_looks(devices, inputs, settings, dt);
}

void input_looks(InputDevices& devices, Inputs& inputs, const Settings& settings, float dt) {
    for (int player = 0; player < local_players; ++player) {
        PadInput& pad = inputs.pads[static_cast<std::size_t>(player)];
        CameraLook& look = devices.looks[static_cast<std::size_t>(player)];
        const bool keys = player == 0 && (devices.on_keys || devices.pads.empty());
        // a pad's right stick is its C stick
        if (static_cast<std::size_t>(player) < devices.pads.size()) {
            stick_to_pad(look.right, pad.c_x, pad.c_y);
        }
        // the camera is turned only while it is being turned; at rest it is the original's again, swinging round
        // behind the ball, and the controls are as with no turning at all
        look.still += dt;
        const bool mouse = keys && settings.mouse_mode == MouseMode::look;
        const bool turns = keys ? mouse : settings.right_stick_camera;
        look.on = turns && look.use == LookUse::camera && look.still < look_rest_seconds;
        look_c_stick(look, settings, mouse, look_rest_seconds, dt, pad);
        look_to_pad(look, pad);
    }
}

void input_rumble(InputDevices& devices, int seat, float strength, int ms) {
    if (seat < 0 || seat >= static_cast<int>(devices.pads.size()) || !devices.pads[static_cast<std::size_t>(seat)].gamepad) {
        return;
    }
    // the GameCube's one motor, on or off: SDL's heavy motor carries it, the light one a little under
    const float s = std::clamp(strength, 0.0f, 1.0f);
    const auto low = static_cast<Uint16>(s * 0xC000);
    const auto high = static_cast<Uint16>(s * 0x6000);
    SDL_RumbleGamepad(devices.pads[static_cast<std::size_t>(seat)].gamepad, low, high, static_cast<Uint32>(std::max(ms, 0)));
}
