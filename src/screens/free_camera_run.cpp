// The free camera at this machine: when it may open, its controls, its prompts (free_camera_run.hpp).
#include "screens/free_camera_run.hpp"

#include "screens/prompts.hpp"
#include "state.hpp"
#include "view/ending_view.hpp"
#include "world/commend.hpp"

#include <algorithm>
#include <cmath>
#include <string>

static constexpr float pad_turn_speed = 150; // degrees a second at a full right stick
static constexpr float pad_dead_zone = 0.18f;
static constexpr float prompt_zoom = 0.75f;

bool free_camera_scene(const State& state) {
    return state.theatre_scene >= 0 || state.seen.screen == Screen::cutscene || ending_shown(state.seen);
}

// a ball of this machine's in play, in a party: the free camera would scout for it
static bool ball_in_play_here(const State& state) {
    const World& world = state.world;
    for (int seat = 0; seat < state.session.seats; ++seat) {
        const int slot = session_slot(state.session, seat);
        if (slot < 0 || !plays(world.players[slot])) {
            continue;
        }
        if (commend_shown(world)) {
            continue;
        }
        // a course: through the goal, or the stage over, is done
        if (world.screen == Screen::stage &&
            (world.end != StageEnd::none || world.balls[slot].state == BallState::goal)) {
            continue;
        }
        return true;
    }
    return false;
}

bool free_camera_allowed(const State& state) {
    if (state.theatre_scene >= 0) {
        return true;
    }
    if (state.world.screen == Screen::menu || state.seen.screen == Screen::menu) {
        return false;
    }
    if (free_camera_scene(state) || state.session.role == SessionRole::alone) {
        return true;
    }
    return !ball_in_play_here(state);
}

bool free_camera_holds_world(const State& state) {
    const FreeCamera& free = state.view.free;
    return free.on && state.session.role == SessionRole::alone && (!free.in_scene || free.scene_paused);
}

// a scene this machine may hold: its own, or the world's when alone (game 1's ending)
static bool scene_holdable(const State& state) {
    return state.theatre_scene >= 0 || state.seen.screen == Screen::cutscene ||
           state.session.role == SessionRole::alone;
}

static PadKind pad_kind_of_id(const InputDevices& devices, SDL_JoystickID id) {
    for (const PadDevice& pad : devices.pads) {
        if (pad.id == id) {
            return pad.kind;
        }
    }
    return PadKind::generic;
}

bool free_camera_event(State& state, const SDL_Event& event) {
    FreeCamera& free = state.view.free;
    const Bindings& bind = state.settings.bindings;
    if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat && !state.devices.typing) {
        for (int i = 0; i < free_bind_count; ++i) {
            if (bind.free_key[static_cast<std::size_t>(i)] == static_cast<int>(event.key.scancode)) {
                free.pressed |= 1u << i;
            }
        }
        free.leave_pressed = free.leave_pressed || event.key.scancode == SDL_SCANCODE_ESCAPE;
    } else if (event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
        const PadKind kind = pad_kind_of_id(state.devices, event.gbutton.which);
        const int button = event.gbutton.button;
        for (int i = 0; i < free_bind_count; ++i) {
            if (pad_free_button_for(state.settings, kind, static_cast<FreeBind>(i)) == button) {
                free.pressed |= 1u << i;
            }
        }
        free.leave_pressed = free.leave_pressed || button == pad_button_for(state.settings, kind, bound_b) ||
                             button == pad_button_for(state.settings, kind, bound_start);
    } else if (event.type == SDL_EVENT_MOUSE_MOTION && free.on) {
        free.mouse_x += state.devices.mouse_grabbed ? event.motion.xrel : 0;
        free.mouse_y += state.devices.mouse_grabbed ? event.motion.yrel : 0;
        state.devices.on_keys = true;
        return true;
    }
    return false;
}

void open_free_camera(State& state, bool from_pause) {
    FreeCamera& free = state.view.free;
    if (from_pause) {
        close_page(state);
    }
    free_camera_start(free);
    free.in_scene = free_camera_scene(state);
    free.back_to_pause = from_pause;
    audio_play(state.audio, sound_accept);
}

void close_free_camera(State& state) {
    FreeCamera& free = state.view.free;
    free.on = false;
    free.scene_paused = false;
    free.hud_hidden = false;
    free.mouse_x = free.mouse_y = 0;
    // back where it came from: the pause menu, if it's still there to come back to
    if (free.back_to_pause && state.pages.open.empty() && state.world.screen != Screen::menu && !free.in_scene) {
        open_page(state, Page::pause);
    }
    free.back_to_pause = false;
    audio_play(state.audio, sound_pause);
}

static float dead(float value) {
    const float size = std::abs(value);
    if (size < pad_dead_zone) {
        return 0;
    }
    return std::copysign(std::min((size - pad_dead_zone) / (1 - pad_dead_zone), 1.0f), value);
}

// the keys, the pads and the mouse, this frame
static FreeControls read_controls(State& state, float seconds) {
    FreeCamera& free = state.view.free;
    const Settings& settings = state.settings;
    const Bindings& bind = settings.bindings;
    FreeControls controls;
    if (state.focused && !state.devices.typing) {
        const bool* keys = SDL_GetKeyboardState(nullptr);
        const auto down = [keys](int key) { return key >= 0 && keys[key]; };
        for (const auto& four : {bind.key_stick_wasd, bind.key_stick_arrows}) {
            controls.forward += (down(four[0]) ? 1.0f : 0.0f) - (down(four[1]) ? 1.0f : 0.0f);
            controls.right += (down(four[3]) ? 1.0f : 0.0f) - (down(four[2]) ? 1.0f : 0.0f);
        }
        controls.up += (down(bind.free_key[free_up]) ? 1.0f : 0.0f) - (down(bind.free_key[free_down]) ? 1.0f : 0.0f);
        controls.fast = down(bind.free_key[free_fast]);
    }
    for (const PadDevice& pad : state.devices.pads) {
        if (pad.gamepad == nullptr || !state.focused) {
            continue;
        }
        const auto axis = [&pad](SDL_GamepadAxis which) { return SDL_GetGamepadAxis(pad.gamepad, which) / 32767.0f; };
        const auto held = [&](FreeBind bound) {
            const int button = pad_free_button_for(settings, pad.kind, bound);
            return button >= 0 && SDL_GetGamepadButton(pad.gamepad, static_cast<SDL_GamepadButton>(button));
        };
        controls.right += dead(axis(SDL_GAMEPAD_AXIS_LEFTX));
        controls.forward -= dead(axis(SDL_GAMEPAD_AXIS_LEFTY));
        controls.up += dead(axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER)) - dead(axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER));
        controls.up += (held(free_up) ? 1.0f : 0.0f) - (held(free_down) ? 1.0f : 0.0f);
        controls.fast = controls.fast || held(free_fast);
        const float invert = settings.look_invert ? 1.0f : -1.0f;
        controls.turn_side -= dead(axis(SDL_GAMEPAD_AXIS_RIGHTX)) * pad_turn_speed * seconds;
        controls.turn_up += invert * dead(axis(SDL_GAMEPAD_AXIS_RIGHTY)) * pad_turn_speed * seconds;
    }
    // the mouse: as the look setting turns a camera
    controls.turn_side -= free.mouse_x * settings.look_sensitivity;
    controls.turn_up += (settings.look_invert ? free.mouse_y : -free.mouse_y) * settings.look_sensitivity;
    free.mouse_x = free.mouse_y = 0;
    // a capture's flight
    for (const Options::FreeFly& fly : state.options.free_flies) {
        if (state.frames >= fly.from && state.frames < fly.from + fly.frames) {
            controls.forward += fly.forward;
            controls.right += fly.right;
            controls.up += fly.up;
            controls.fast = controls.fast || std::max({std::abs(fly.forward), std::abs(fly.right), std::abs(fly.up)}) > 1;
            controls.turn_side += fly.turn_side;
            controls.turn_up += fly.turn_up;
        }
    }
    controls.forward = std::clamp(controls.forward, -1.0f, 1.0f);
    controls.right = std::clamp(controls.right, -1.0f, 1.0f);
    controls.up = std::clamp(controls.up, -1.0f, 1.0f);
    return controls;
}

void run_free_camera(State& state, float seconds) {
    FreeCamera& free = state.view.free;
    // a capture's presses
    for (const Options::FreePress& press : state.options.free_presses) {
        if (press.frame == state.frames) {
            free.pressed |= press.bind >= 0 ? 1u << press.bind : 0;
            free.leave_pressed = free.leave_pressed || press.bind < 0;
        }
    }
    const unsigned pressed = free.pressed;
    const bool leave = free.leave_pressed;
    free.pressed = 0;
    free.leave_pressed = false;
    const auto was = [pressed](FreeBind bound) { return (pressed & (1u << bound)) != 0; };
    if (!free.on) {
        free.mouse_x = free.mouse_y = 0;
        // its key, over the game: not over a page (but the theatre's), nor while typing
        const bool free_to_open = state.pages.open.empty() || state.theatre_scene >= 0;
        if (was(free_open) && free_to_open && free_camera_allowed(state)) {
            open_free_camera(state, false);
        }
        return;
    }
    // leave: its key, Escape, B or Start; or what it was opened over is gone (a party's ball back in play,
    // a scene over and play come back)
    if (was(free_open) || leave || !free_camera_allowed(state) || free.in_scene != free_camera_scene(state)) {
        close_free_camera(state);
        return;
    }
    if (was(free_reset)) {
        free_camera_reset(free);
    }
    if (was(free_hide)) {
        free.hud_hidden = !free.hud_hidden;
    }
    if (was(free_hold) && free.in_scene && scene_holdable(state)) {
        free.scene_paused = !free.scene_paused;
    }
    fly_free_camera(free, read_controls(state, seconds), seconds);
}

// a binding's picture for the prompt line, on the seat's device
static std::string bound_words(const State& state, bool keys, PadKind kind, FreeBind bound) {
    if (keys) {
        const int key = state.settings.bindings.free_key[static_cast<std::size_t>(bound)];
        return key >= 0 ? "{key:" + std::to_string(key) + "}" : "";
    }
    const int button = pad_free_button_for(state.settings, kind, bound);
    return button >= 0 ? "{pad:" + std::to_string(button) + "}" : "";
}

void draw_free_camera_prompt(State& state, Canvas& canvas) {
    const FreeCamera& free = state.view.free;
    if (!free.on || free.hud_hidden || canvas.prompts == nullptr) {
        return;
    }
    const bool keys = canvas.prompts->seats[0] == PadKind::keyboard;
    const PadKind kind = canvas.prompts->seats[0];
    std::string line = bound_words(state, keys, kind, free_open) + " Leave   " +
                       bound_words(state, keys, kind, free_reset) + " Reset   " +
                       bound_words(state, keys, kind, free_hide) + " Hide";
    if (free.in_scene && scene_holdable(state)) {
        line += "   " + bound_words(state, keys, kind, free_hold) + (free.scene_paused ? " Play" : " Hold");
    }
    const Canvas kept = canvas;
    static constexpr float room = 592;
    canvas.zoom_about = Zoom::corners;
    canvas.zoom = std::min(state.settings.ui_scale, 1.0f) * prompt_zoom;
    canvas.anchor = -1;
    canvas.group_x = 24;
    canvas.group_y = 456;
    draw_prompt_words(canvas, 0, line, 24, 456, Align::left_bottom, {1, 1, 1, 0.85f}, 1, room);
    canvas.zoom = kept.zoom;
    canvas.zoom_about = kept.zoom_about;
    canvas.anchor = kept.anchor;
    canvas.group_x = kept.group_x;
    canvas.group_y = kept.group_y;
}
