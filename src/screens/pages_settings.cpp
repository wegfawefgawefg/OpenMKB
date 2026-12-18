// The settings. Everything takes effect at once and is saved when its page closes.
#include "state.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

void settings_apply(State& state) {
    const Settings& settings = state.settings;
    RenderOptions options = state.renderer.options;
    options.vsync = settings.vsync;
    options.msaa = settings.msaa;
    options.render_scale = settings.render_scale;
    options.box43 = settings.aspect_43;
    renderer_set_options(state.renderer, options);
    // by Bus
    audio_set_volumes(state.audio, settings.volume,
                      {settings.effects, settings.voices, settings.effects, settings.music});
    audio_set_mono(state.audio, settings.mono);
}

static void leave(State& state, Ui& ui) {
    if (ui_back(ui)) {
        settings_save(state.settings);
        back_page(state);
    }
    ui_end(ui);
}

static std::string percent(float value) {
    return std::to_string(static_cast<int>(std::lround(value * 100))) + "%";
}

// the next of `choices` (rising) from `now` the way `step` says; a number of its own from the settings file
// stays till stepped off, and goes to the next one the way it was pushed
static int step_choice(const int* choices, int count, int now, int step) {
    int at = 0;
    while (at < count && choices[at] < now) {
        at += 1;
    }
    const bool between = at == count || choices[at] != now;
    at = between && step < 0 ? at - 1 : between ? at : at + step;
    return choices[(at + count) % count];
}

// a line under the rows about the picked one
static void about(const Ui& ui, std::string& note, const char* text) {
    if (ui_picked(ui)) {
        note = text;
    }
}

static constexpr float note_room = 28;

void settings_page(State& state, Ui& ui) {
    ui.icons = true;
    ui_begin(ui, "Settings", 7);
    if (ui_row(ui, "Video", true, Icon::video)) {
        open_page(state, Page::video);
    }
    if (ui_row(ui, "Camera", true, Icon::find)) {
        open_page(state, Page::camera);
    }
    if (ui_row(ui, "Sound", true, Icon::sound)) {
        open_page(state, Page::sound);
    }
    if (ui_row(ui, "Controls", true, Icon::controls)) {
        open_page(state, Page::controls);
    }
    if (ui_row(ui, "Views", true, Icon::players)) {
        open_page(state, Page::views);
    }
    if (ui_row(ui, "Enhancements", true, Icon::enhancements)) {
        open_page(state, Page::enhancements);
    }
    if (ui_row(ui, "Back", true, Icon::menu)) {
        settings_save(state.settings);
        back_page(state);
    }
    leave(state, ui);
}

void video_page(State& state, Ui& ui) {
    Settings& settings = state.settings;
    ui.note = note_room;
    ui_begin(ui, "Video", 8, 480);
    std::string note;
    bool fullscreen = state.fullscreen;
    if (ui_toggle(ui, "Fullscreen", fullscreen)) {
        set_fullscreen(state, fullscreen);
    }
    about(ui, note, "The whole screen, or a window");
    // the 3D's pixels: a part of the window's, or the GameCube's own (render_scale_gamecube)
    bool changed = false;
    const std::string resolution =
        settings.render_scale == render_scale_gamecube ? "Original (GameCube)" : std::to_string(settings.render_scale) + "%";
    if (const int step = ui_value(ui, "Resolution", resolution)) {
        static constexpr int scales[8] = {render_scale_gamecube, 50, 75, 100, 125, 150, 175, 200};
        settings.render_scale = step_choice(scales, 8, settings.render_scale, step);
        changed = true;
    }
    about(ui, note, settings.render_scale == render_scale_gamecube
                        ? "The 3D drawn at the GameCube's 640x448, then scaled up"
                        : "The 3D drawn at this much of the window's resolution");
    // the picture as the original's, in the 4:3 box with bars, or over the whole window
    if (ui_value(ui, "Aspect", settings.aspect_43 ? "4:3" : "Wide") != 0) {
        settings.aspect_43 = !settings.aspect_43;
        changed = true;
    }
    about(ui, note, settings.aspect_43 ? "The original's 4:3 picture, with bars at the sides" : "The picture fills the window");
    changed |= ui_toggle(ui, "V-sync", settings.vsync);
    const std::string cap = settings.frame_cap == 0 ? "Off" : std::to_string(settings.frame_cap);
    if (const int step = ui_value(ui, "Frame cap", cap)) {
        static constexpr int caps[7] = {0, 60, 120, 144, 165, 240, 360};
        settings.frame_cap = step_choice(caps, 7, settings.frame_cap, step);
    }
    about(ui, note, "Frames a second at most");
    const char* const edges = settings.msaa == 1 ? "Off" : settings.msaa == 2 ? "2x" : settings.msaa == 4 ? "4x" : "8x";
    if (const int step = ui_value(ui, "Smooth edges", edges)) {
        static constexpr int choices[4] = {1, 2, 4, 8};
        settings.msaa = step_choice(choices, 4, settings.msaa, step);
        changed = true;
    }
    // the menus would move under the mouse that drags it: it takes when let go
    float& size = state.pages.ui_scale;
    size = ui.list.drag == ui.row ? size : settings.ui_scale;
    ui_slider(ui, "UI size", size, 0.5f, 2, 0.05f, percent(size));
    if (ui.list.drag != ui.row - 1) {
        settings.ui_scale = size;
    }
    about(ui, note, "The size of the menus and the HUD");
    // on a wide window, how far out the HUD's corner pieces go: 0 in the 4:3 box, 100 the sides
    auto hud_width = static_cast<float>(settings.hud_width);
    if (ui_slider(ui, "HUD width", hud_width, 0, 100, 10, std::to_string(settings.hud_width) + "%")) {
        settings.hud_width = static_cast<int>(std::lround(hud_width));
    }
    about(ui, note, "On a wide window, how far out the HUD's corners go");
    ui_toggle(ui, "Show FPS", settings.show_fps);
    about(ui, note, "The frame rate in a corner");
    if (changed) {
        settings_apply(state);
    }
    ui_note(ui, note);
    leave(state, ui);
}

void camera_page(State& state, Ui& ui) {
    Settings& settings = state.settings;
    ui.note = note_room;
    ui_begin(ui, "Camera", 5, 480);
    std::string note;
    auto fov = static_cast<float>(settings.fov);
    if (ui_slider(ui, "Field of view", fov, 92, 130, 2, std::to_string(settings.fov))) {
        settings.fov = static_cast<int>(fov);
    }
    about(ui, note, "Degrees across a wide view, 92 the original's");
    auto distance = static_cast<float>(settings.camera_distance);
    if (ui_slider(ui, "Camera distance", distance, 100, 300, 10, std::to_string(settings.camera_distance) + "%")) {
        settings.camera_distance = static_cast<int>(distance);
    }
    about(ui, note, "How far behind the ball, 100% the original's");
    char text[32];
    std::snprintf(text, sizeof text, "%.2f", static_cast<double>(settings.look_sensitivity));
    ui_slider(ui, "Camera speed", settings.look_sensitivity, 0.02f, 0.4f, 0.02f, text);
    about(ui, note, "How fast the mouse turns the camera");
    ui_toggle(ui, "Invert camera", settings.look_invert);
    about(ui, note, "Up turns the camera down");
    ui_toggle(ui, "Right stick camera", settings.right_stick_camera);
    about(ui, note, "A controller's right stick turns the camera");
    ui_note(ui, note);
    leave(state, ui);
}

void views_page(State& state, Ui& ui) {
    Settings& settings = state.settings;
    ui.note = note_room;
    ui_begin(ui, "Views", 3, 480);
    std::string note;
    // small live views of the others, in the corners
    const char* const friends = settings.friends_views == 0 ? "Off" : settings.friends_views == 1 ? "1" : "3";
    if (const int step = ui_value(ui, "Friends' views", friends)) {
        static constexpr int choices[3] = {0, 1, 3};
        settings.friends_views = step_choice(choices, 3, settings.friends_views, step);
    }
    about(ui, note, "Small live views of friends' games in the corners");
    // decomp2: the options' SEPARATE (three) and the wide screen's two side by side
    if (ui_value(ui, "Two views", settings.split_two == 1 ? "Side by side" : "Stacked") != 0) {
        settings.split_two = 1 - settings.split_two;
    }
    about(ui, note, "Two players on this machine: the screen split across or down");
    static constexpr const char* threes[4] = {"1st wide", "2nd wide", "3rd wide", "Quarters"};
    if (const int step = ui_value(ui, "Three views", threes[std::clamp(settings.split_three, 0, 3)])) {
        settings.split_three = (std::clamp(settings.split_three, 0, 3) + step + 4) % 4;
    }
    about(ui, note, "Three players on this machine: one view wide, or four quarters");
    ui_note(ui, note);
    leave(state, ui);
}

void sound_page(State& state, Ui& ui) {
    Settings& settings = state.settings;
    ui_begin(ui, "Sound", 6, 480);
    bool changed = ui_slider(ui, "Volume", settings.volume, 0, 1, 0.05f, percent(settings.volume));
    changed |= ui_slider(ui, "Music", settings.music, 0, 1, 0.05f, percent(settings.music));
    changed |= ui_slider(ui, "Effects", settings.effects, 0, 1, 0.05f, percent(settings.effects));
    changed |= ui_slider(ui, "Voices", settings.voices, 0, 1, 0.05f, percent(settings.voices));
    const int speakers = ui_value(ui, "Speakers", settings.mono ? "Mono" : "Stereo");
    if (speakers != 0) {
        settings.mono = !settings.mono;
    }
    if (changed || speakers != 0) {
        settings_apply(state);
    }
    leave(state, ui);
}

void controls_page(State& state, Ui& ui) {
    Settings& settings = state.settings;
    ui.note = note_room;
    ui_begin(ui, "Controls", 8, 480);
    std::string note;
    if (ui_row(ui, "Stick")) {
        open_page(state, Page::stick);
    }
    about(ui, note, "Dead zone, full tilt and curve");
    if (ui_row(ui, "Controller buttons")) {
        open_page(state, Page::pad_buttons);
    }
    about(ui, note, "The buttons for play and the free camera");
    if (ui_row(ui, "Keys")) {
        open_page(state, Page::keys);
    }
    about(ui, note, "The keys for play and the free camera");
    static const char* const modes[] = {"Off", "Tilt", "Bowling ball", "Camera", "Flick"};
    static const char* const mode_notes[] = {
        "The mouse doesn't roll the ball", "The mouse is a stick that stays where it's left",
        "Every swipe pushes the ball", "The mouse turns the camera, the keys roll the ball",
        "Drag and let go: the ball is pushed that way"};
    const int mode = static_cast<int>(settings.mouse_mode);
    if (const int by = ui_value(ui, "Mouse", modes[mode]); by != 0) {
        settings.mouse_mode = static_cast<MouseMode>((mode + by + 5) % 5);
        state.devices.mouse = {0, 0};
        state.devices.mouse_steers = false;
    }
    about(ui, note, mode_notes[static_cast<int>(settings.mouse_mode)]);
    float speed = settings.mouse_sensitivity * 250;
    if (ui_slider(ui, "Mouse speed", speed, 0.1f, 4, 0.1f, percent(speed))) {
        settings.mouse_sensitivity = speed / 250;
    }
    about(ui, note, "How far the mouse tilts or pushes");
    if (ui_value(ui, "Mouse cursor", settings.system_cursor ? "System" : "Game") != 0) {
        settings.system_cursor = !settings.system_cursor;
    }
    about(ui, note, "The game's pointer in the menus, or the system's");
    ui_toggle(ui, "Rumble", settings.rumble);
    ui_toggle(ui, "Nintendo: A accepts", settings.nintendo_accept_right);
    about(ui, note, "On a Nintendo controller, A (the right button) takes");
    char text[32];
    std::snprintf(text, sizeof text, "%.2f s", static_cast<double>(settings.key_ramp_seconds));
    ui_slider(ui, "Key tilt time", settings.key_ramp_seconds, 0, 0.5f, 0.02f, text);
    about(ui, note, "How long a held key takes to tilt all the way");
    ui_slider(ui, "Walk key tilt", settings.key_walk_tilt, 0.1f, 0.9f, 0.1f, percent(settings.key_walk_tilt));
    about(ui, note, "How far the stage tilts while the walk key is held");
    ui_note(ui, note);
    leave(state, ui);
}

// the stick as it is, and as the game gets it
static void draw_stick(State& state, Canvas& canvas, float x, float y, float radius) {
    const StickShape& shape = state.settings.stick;
    const auto disc = [&](float at_x, float at_y, float r, Colour colour) {
        Look look;
        look.x = at_x;
        look.y = at_y;
        look.align = Align::centre;
        look.scale_x = look.scale_y = r / 26; // the picture is 52 across
        look.colour = colour;
        draw_bitmap(canvas, bmp_how_bar_circle, look);
    };
    draw_wood(canvas, x - radius - 24, y - radius - 24, radius * 2 + 48, radius * 2 + 48);
    disc(x, y, radius, rgb(20, 20, 0, 0.75f));
    disc(x, y, radius * (1 - shape.outer_dead), rgb(120, 110, 40, 0.5f));
    if (shape.inner_dead > 0) {
        disc(x, y, radius * shape.inner_dead, rgb(20, 20, 0, 0.8f));
    }
    if (shape.gate) {
        // the notches
        for (int i = 0; i < 8; ++i) {
            const float angle = static_cast<float>(i) * 0.7853982f;
            disc(x + std::cos(angle) * radius, y + std::sin(angle) * radius, 5, ui_bright);
        }
    }
    const std::array<Stick, 2> sticks = input_stick_now(state.devices, state.settings);
    disc(x + sticks[0].x * radius, y - sticks[0].y * radius, 11, rgb(255, 255, 255, 0.45f));
    disc(x + sticks[1].x * radius, y - sticks[1].y * radius, 7, rgb(255, 60, 40));
}

void stick_page(State& state, Ui& ui) {
    StickShape& stick = state.settings.stick;
    ui_begin(ui, "Stick", 6, 450, 235);
    ui_slider(ui, "Dead zone", stick.inner_dead, 0, 0.5f, 0.02f, percent(stick.inner_dead));
    float full = 1 - stick.outer_dead;
    if (ui_slider(ui, "Full at", full, 0.6f, 1, 0.02f, percent(full))) {
        stick.outer_dead = 1 - full;
    }
    char text[32];
    std::snprintf(text, sizeof text, "%.1f", static_cast<double>(stick.curve));
    ui_slider(ui, "Curve", stick.curve, 0.5f, 3, 0.1f, text);
    if (ui_row(ui, "Center (let go first)")) {
        input_recentre_pads(state.devices, state.settings);
    }
    if (ui_row(ui, "Reset")) {
        const StickShape now = stick;
        stick = {};
        stick.gate = now.gate;
        stick.gate_start = now.gate_start;
        stick.gate_notch = now.gate_notch;
        stick.gate_pull = now.gate_pull;
    }
    draw_stick(state, ui.canvas, 550, 276, 56);
    leave(state, ui);
}

void enhancements_page(State& state, Ui& ui) {
    Settings& settings = state.settings;
    StickShape& stick = settings.stick;
    ui_begin(ui, "Enhancements", 8, 450, 235);
    char text[32];
    static const char* const retries[] = {"Off", "Fast", "Instant"};
    const int retry = static_cast<int>(settings.quick_retry);
    if (const int by = ui_value(ui, "Quick retry", retries[retry]); by != 0) {
        settings.quick_retry = static_cast<QuickRetry>((retry + by + 3) % 3);
    }
    static const char* const falls[] = {"Original", "Fast", "Instant"};
    const int fall = static_cast<int>(settings.fall_out);
    if (const int by = ui_value(ui, "Fall out alone", falls[fall]); by != 0) {
        settings.fall_out = static_cast<FallOut>((fall + by + 3) % 3);
    }
    // leading, everyone's: nobody waits on a scene the leader skipped
    ui_toggle(ui, "Cutscenes", settings.cutscenes);
    ui_toggle(ui, "8-way gate", stick.gate);
    if (stick.gate) {
        ui_slider(ui, "Gate starts", stick.gate_start, 0.5f, 0.95f, 0.05f, percent(stick.gate_start));
        std::snprintf(text, sizeof text, "%.0f deg", static_cast<double>(stick.gate_notch));
        ui_slider(ui, "Notch width", stick.gate_notch, 2, 22, 2, text);
        ui_slider(ui, "Pull", stick.gate_pull, 0.1f, 1, 0.1f, percent(stick.gate_pull));
    }
    draw_stick(state, ui.canvas, 550, 276, 56);
    leave(state, ui);
}

static const char* const button_words[bound_count] = {"A", "B", "X", "Y", "Z", "L", "R", "Start", "Quick retry"};
static const char* const free_words[free_bind_count] = {"Free camera",    "Free cam up", "Free cam down", "Free cam fast",
                                                        "Free cam reset", "Hide HUD",    "Hold the scene"};

// the button's or key's picture; a pad's as the first pad has it, Nintendo layout and all
static std::string binding_name(const Settings& settings, PadKind kind, int number, bool pad) {
    if (number < 0) {
        return "-";
    }
    if (pad) {
        return "{pad:" + std::to_string(pad_button_to_store(settings, kind, number)) + "}";
    }
    return "{key:" + std::to_string(number) + "}";
}

void bindings_page(State& state, Ui& ui, bool pad) {
    static const char* const ways[4] = {"Up", "Down", "Left", "Right"};
    Bindings& bind = state.settings.bindings;
    const PadKind kind = first_pad_kind(state.devices);
    // what each row sets; a new one swaps only within its group (play, or the free camera, which has the
    // play keys to itself while it's on)
    struct BindRow {
        std::string label;
        int* bound;
        int group;
    };
    std::vector<BindRow> rows;
    if (!pad) {
        for (int i = 0; i < 4; ++i) {
            rows.push_back({ways[i], &bind.key_stick_wasd[static_cast<std::size_t>(i)], 0});
        }
        rows.push_back({"Walk", &bind.key_walk, 0});
    }
    for (int i = 0; i < bound_count; ++i) {
        rows.push_back({button_words[i], pad ? &bind.pad_button[static_cast<std::size_t>(i)]
                                             : &bind.key[static_cast<std::size_t>(i)], 0});
    }
    for (int i = 0; i < free_bind_count; ++i) {
        rows.push_back({free_words[i], pad ? &bind.free_pad[static_cast<std::size_t>(i)]
                                           : &bind.free_key[static_cast<std::size_t>(i)], 1});
    }

    // the new one
    bool& waiting = state.pages.rebinding;
    const int at = ui.list.cursor;
    const int pressed = pad ? ui.in.pad_button : ui.in.key;
    int& held = state.pages.just_bound;
    if (held != 0) {
        const bool* keys = SDL_GetKeyboardState(nullptr);
        const bool still = pad ? std::any_of(std::begin(ui.in.held), std::end(ui.in.held), [](unsigned b) { return b != 0; })
                               : keys[held];
        held = still ? held : 0;
    }
    const bool was_waiting = waiting || held != 0;
    if (waiting && at < static_cast<int>(rows.size())) {
        if (ui.in.escape) {
            waiting = false;
        } else if (pad ? pressed >= 0 : pressed > 0) {
            // as stored: a Nintendo pad's face buttons swapped back
            const int taken = pad ? pad_button_to_store(state.settings, kind, pressed) : pressed;
            // one that had it already takes this one's old one
            const BindRow& row = rows[static_cast<std::size_t>(at)];
            int& bound = *row.bound;
            for (const BindRow& other : rows) {
                if (other.group == row.group && other.bound != &bound && *other.bound == taken) {
                    *other.bound = bound;
                }
            }
            bound = taken;
            held = pad ? -1 : pressed;
            waiting = false;
            audio_play(ui.audio, sound_accept);
        }
    }

    const UiInput none;
    Ui quiet{ui.canvas, ui.audio, was_waiting ? none : ui.in, ui.list, ui.monkey};
    quiet.value_arrows = false; // Return or a click rebinds; Left and Right do nothing here
    ui_begin(quiet, pad ? "Controller buttons" : "Keys", 9);
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const bool this_one = waiting && static_cast<int>(i) == at;
        const int change = ui_value(quiet, rows[i].label, this_one ? "Press..." : binding_name(state.settings, kind, *rows[i].bound, pad));
        if (change != 0 && quiet.in.accept + quiet.in.clicked > 0) {
            waiting = true;
        }
    }
    if (ui_row(quiet, "Reset")) {
        const Bindings fresh;
        if (pad) {
            bind.pad_button = fresh.pad_button;
            bind.free_pad = fresh.free_pad;
        } else {
            const std::array<int, bound_count> buttons = bind.pad_button;
            const std::array<int, free_bind_count> free_buttons = bind.free_pad;
            bind = fresh;
            bind.pad_button = buttons;
            bind.free_pad = free_buttons;
        }
    }
    if (waiting) {
        ui_end(quiet);
        return;
    }
    leave(state, quiet);
}
