#include "input/prompts.hpp"

#include "input/devices.hpp"

#include <cstring>

PadKind pad_kind_of(SDL_GamepadType type) {
    switch (type) {
    case SDL_GAMEPAD_TYPE_XBOX360:
    case SDL_GAMEPAD_TYPE_XBOXONE:
        return PadKind::xbox;
    case SDL_GAMEPAD_TYPE_PS3:
    case SDL_GAMEPAD_TYPE_PS4:
        return PadKind::playstation;
    case SDL_GAMEPAD_TYPE_PS5:
        return PadKind::playstation5;
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO:
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT:
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT:
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR:
        return PadKind::nintendo;
    case SDL_GAMEPAD_TYPE_GAMECUBE:
        return PadKind::gamecube;
    case SDL_GAMEPAD_TYPE_STEAM:
        return PadKind::steam_deck;
    default:
        return PadKind::generic;
    }
}

bool pad_kind_named(const char* name, PadKind& kind) {
    static constexpr const char* names[pad_kinds] = {"keys", "xbox",     "ps4",  "ps5",
                                                     "switch", "gamecube", "deck", "generic"};
    for (int i = 0; i < pad_kinds; ++i) {
        if (std::strcmp(name, names[i]) == 0) {
            kind = static_cast<PadKind>(i);
            return true;
        }
    }
    return false;
}

std::array<std::uint8_t, 4> face_labels_of(PadKind kind) {
    static constexpr SDL_GamepadType types[pad_kinds] = {
        SDL_GAMEPAD_TYPE_UNKNOWN, SDL_GAMEPAD_TYPE_XBOXONE,  SDL_GAMEPAD_TYPE_PS4,   SDL_GAMEPAD_TYPE_PS5,
        SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO, SDL_GAMEPAD_TYPE_GAMECUBE, SDL_GAMEPAD_TYPE_STEAM,
        SDL_GAMEPAD_TYPE_UNKNOWN};
    std::array<std::uint8_t, 4> labels{};
    if (kind == PadKind::keyboard || kind == PadKind::generic) {
        return labels; // where, not what
    }
    for (int b = 0; b < 4; ++b) {
        labels[static_cast<std::size_t>(b)] = static_cast<std::uint8_t>(
            SDL_GetGamepadButtonLabelForType(types[static_cast<int>(kind)], static_cast<SDL_GamepadButton>(b)));
    }
    return labels;
}

PadKind first_pad_kind(const InputDevices& devices) {
    if (devices.forced_kind >= 0 && devices.forced_kind != static_cast<int>(PadKind::keyboard)) {
        return static_cast<PadKind>(devices.forced_kind);
    }
    return devices.pads.empty() ? PadKind::generic : devices.pads[0].kind;
}

void prompt_devices_read(PromptDevices& prompts, const InputDevices& devices, const Settings& settings) {
    prompts.settings = &settings;
    prompts.first_pad = first_pad_kind(devices);
    prompts.first_faces = devices.pads.empty() || devices.forced_kind >= 0 ? face_labels_of(prompts.first_pad)
                                                                            : devices.pads[0].faces;
    for (int seat = 0; seat < 4; ++seat) {
        const auto at = static_cast<std::size_t>(seat);
        if (devices.forced_kind >= 0) {
            prompts.seats[at] = static_cast<PadKind>(devices.forced_kind);
            prompts.faces[at] = face_labels_of(prompts.seats[at]);
        } else if (seat == 0 && (devices.on_keys || devices.pads.empty())) {
            prompts.seats[at] = PadKind::keyboard;
        } else if (at < devices.pads.size()) {
            prompts.seats[at] = devices.pads[at].kind;
            prompts.faces[at] = devices.pads[at].faces;
        } else {
            prompts.seats[at] = PadKind::generic;
            prompts.faces[at] = {};
        }
    }
}

// A on the right, B at the bottom, X at the top, Y on the left: as the face buttons are printed
static int nintendo_swap(int button) {
    switch (button) {
    case SDL_GAMEPAD_BUTTON_SOUTH:
        return SDL_GAMEPAD_BUTTON_EAST;
    case SDL_GAMEPAD_BUTTON_EAST:
        return SDL_GAMEPAD_BUTTON_SOUTH;
    case SDL_GAMEPAD_BUTTON_WEST:
        return SDL_GAMEPAD_BUTTON_NORTH;
    case SDL_GAMEPAD_BUTTON_NORTH:
        return SDL_GAMEPAD_BUTTON_WEST;
    default:
        return button;
    }
}

int pad_button_for(const Settings& settings, PadKind kind, BoundButton bound) {
    const int button = settings.bindings.pad_button[static_cast<std::size_t>(bound)];
    return settings.nintendo_accept_right && kind == PadKind::nintendo ? nintendo_swap(button) : button;
}

int pad_free_button_for(const Settings& settings, PadKind kind, FreeBind bound) {
    const int button = settings.bindings.free_pad[static_cast<std::size_t>(bound)];
    return settings.nintendo_accept_right && kind == PadKind::nintendo ? nintendo_swap(button) : button;
}

int pad_button_to_store(const Settings& settings, PadKind kind, int button) {
    // the swap is its own undoing
    return settings.nintendo_accept_right && kind == PadKind::nintendo ? nintendo_swap(button) : button;
}

static BoundButton bound_for(Action action) {
    switch (action) {
    case Action::accept:
        return bound_a;
    case Action::back:
        return bound_b;
    case Action::pause:
        return bound_start;
    case Action::retry:
        return bound_retry;
    case Action::spin_left:
        return bound_l;
    case Action::spin_right:
        return bound_r;
    case Action::watch:
        return bound_y;
    case Action::move:
    case Action::look:
        break;
    }
    return bound_count;
}

Control action_control(const PromptDevices& prompts, int seat, Action action) {
    if (!prompts.settings) {
        return {};
    }
    const PadKind kind = prompts.seats[static_cast<std::size_t>(seat & 3)];
    const bool keys = kind == PadKind::keyboard;
    if (action == Action::move) {
        return {keys ? ControlKind::key_stick : ControlKind::pad_stick, 0};
    }
    if (action == Action::look) {
        return {keys ? ControlKind::mouse : ControlKind::look_stick, 0};
    }
    const BoundButton bound = bound_for(action);
    const int code = keys ? prompts.settings->bindings.key[static_cast<std::size_t>(bound)]
                          : pad_button_for(*prompts.settings, kind, bound);
    if (code < 0) {
        return {};
    }
    return {keys ? ControlKind::key : ControlKind::pad_button, code};
}
