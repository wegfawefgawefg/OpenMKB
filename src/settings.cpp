#include "settings.hpp"

#include "user_folder.hpp"

#include <SDL3/SDL.h>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <gsexp/sexp.hpp>

static std::string settings_path() {
    const std::string folder = user_folder();
    return folder.empty() ? "" : folder + "settings.sexp";
}

static std::string text_of(gsexp::Node node) {
    return std::string(node.text());
}

static float float_of(gsexp::Node node) {
    return static_cast<float>(std::atof(text_of(node).c_str()));
}

static void read_ints(gsexp::Node form, int* out, int count) {
    for (int i = 0; i < count; ++i) {
        const gsexp::Node value = form.child_at(static_cast<std::size_t>(i) + 1);
        if (value.valid()) {
            out[i] = std::atoi(text_of(value).c_str());
        }
    }
}

bool settings_load(Settings& settings) {
    const std::string path = settings_path();
    std::size_t size = 0;
    void* data = path.empty() ? nullptr : SDL_LoadFile(path.c_str(), &size);
    if (!data) {
        return false;
    }
    const gsexp::ParseResult parsed = gsexp::parse_owned(std::string(static_cast<char*>(data), size));
    SDL_free(data);
    if (!parsed.ok) {
        SDL_Log("settings: %s does not parse, defaults used", path.c_str());
        return false;
    }
    for (std::size_t r = 0; r < parsed.root_count(); ++r) {
        const gsexp::Node form = parsed.root(r);
        const std::string name = text_of(form.head());
        const gsexp::Node value = form.second();
        StickShape& stick = settings.stick;
        if (name == "disc1") {
            settings.disc1 = text_of(value);
        } else if (name == "disc2") {
            settings.disc2 = text_of(value);
        } else if (name == "fullscreen") {
            settings.fullscreen = text_of(value) == "true";
        } else if (name == "fov") {
            settings.fov = std::clamp(std::atoi(text_of(value).c_str()), 92, 130);
        } else if (name == "camera-distance") {
            settings.camera_distance = std::clamp(std::atoi(text_of(value).c_str()), 100, 300);
        } else if (name == "friends-views") {
            settings.friends_views = std::atoi(text_of(value).c_str()) >= 3 ? 3 : std::clamp(std::atoi(text_of(value).c_str()), 0, 1);
        } else if (name == "split-two") {
            settings.split_two = std::clamp(std::atoi(text_of(value).c_str()), 0, 1);
        } else if (name == "split-three") {
            settings.split_three = std::clamp(std::atoi(text_of(value).c_str()), 0, 3);
        } else if (name == "inner-dead") {
            stick.inner_dead = float_of(value);
        } else if (name == "outer-dead") {
            stick.outer_dead = float_of(value);
        } else if (name == "curve") {
            stick.curve = float_of(value);
        } else if (name == "gate") {
            stick.gate = text_of(value) == "true";
        } else if (name == "gate-start") {
            stick.gate_start = float_of(value);
        } else if (name == "gate-notch") {
            stick.gate_notch = float_of(value);
        } else if (name == "gate-pull") {
            stick.gate_pull = float_of(value);
        } else if (name == "mouse" || name == "mouse-mode") {
            // "mouse-mode" was saved before Off was the default: its "tilt" was only the old default
            const std::string mode = text_of(value);
            settings.mouse_mode = mode == "look"                           ? MouseMode::look
                                  : mode == "roll"                         ? MouseMode::roll
                                  : mode == "flick"                        ? MouseMode::flick
                                  : mode == "tilt" && name == "mouse"      ? MouseMode::tilt
                                                                           : MouseMode::off;
        } else if (name == "right-stick-camera") {
            settings.right_stick_camera = text_of(value) == "true";
        } else if (name == "cutscenes") {
            settings.cutscenes = text_of(value) != "false";
        } else if (name == "look-sensitivity") {
            settings.look_sensitivity = float_of(value);
        } else if (name == "look-invert") {
            settings.look_invert = text_of(value) == "true";
        } else if (name == "rumble") {
            settings.rumble = text_of(value) != "false";
        } else if (name == "system-cursor") {
            settings.system_cursor = text_of(value) == "true";
        } else if (name == "mouse-sensitivity") {
            settings.mouse_sensitivity = float_of(value);
        } else if (name == "key-ramp-seconds") {
            settings.key_ramp_seconds = float_of(value);
        } else if (name == "key-walk-tilt") {
            settings.key_walk_tilt = float_of(value);
        } else if (name == "nintendo-accept-right") {
            settings.nintendo_accept_right = text_of(value) == "true";
        } else if (name == "hold-retry-seconds") { // the old slider
            settings.quick_retry = float_of(value) <= 0 ? QuickRetry::off : QuickRetry::fast;
        } else if (name == "quick-retry") {
            const std::string retry = text_of(value);
            settings.quick_retry = retry == "off"       ? QuickRetry::off
                                   : retry == "instant" ? QuickRetry::instant
                                                        : QuickRetry::fast;
        } else if (name == "fall-out" || name == "fall-out-picked") {
            // "fall-out" was written before Original was the default: its Fast was the default, not a pick
            const std::string fall = text_of(value);
            settings.fall_out = fall == "instant"                              ? FallOut::instant
                                : fall == "fast" && name == "fall-out-picked" ? FallOut::fast
                                                                               : FallOut::original;
        } else if (name == "send-reports") {
            settings.send_reports = text_of(value) == "true";
        } else if (name == "name") {
            settings.name = text_of(value);
        } else if (name == "monkeys") {
            read_ints(form, settings.monkeys.data(), 4);
        } else if (name == "ball-colors") {
            read_ints(form, settings.ball_colours.data(), 4);
        } else if (name == "gloves") {
            read_ints(form, settings.gloves.data(), 4);
        } else if (name == "ui-scale") {
            settings.ui_scale = std::clamp(float_of(value), 0.5f, 2.0f);
        } else if (name == "look-picked") {
            settings.look_picked = text_of(value) == "true";
        } else if (name == "party-open") {
            settings.party_open = text_of(value) == "true";
        } else if (name == "volume") {
            settings.volume = float_of(value);
        } else if (name == "music") {
            settings.music = float_of(value);
        } else if (name == "effects") {
            settings.effects = float_of(value);
        } else if (name == "voices") {
            settings.voices = float_of(value);
        } else if (name == "mono") {
            settings.mono = text_of(value) == "true";
        } else if (name == "vsync") {
            settings.vsync = text_of(value) == "true";
        } else if (name == "frame-cap") {
            settings.frame_cap = std::clamp(std::atoi(text_of(value).c_str()), 0, 1000);
        } else if (name == "show-fps") {
            settings.show_fps = text_of(value) == "true";
        } else if (name == "hud-width") {
            settings.hud_width = std::clamp(std::atoi(text_of(value).c_str()) / 10 * 10, 0, 100);
        } else if (name == "aspect") {
            settings.aspect_43 = text_of(value) == "4:3";
        } else if (name == "msaa") {
            settings.msaa = std::atoi(text_of(value).c_str());
        } else if (name == "textures") {
            // gone (owner 2026-12-17): the textures are filtered as each one says, as on the GameCube
        } else if (name == "render-scale") {
            settings.render_scale = std::atoi(text_of(value).c_str());
        } else if (name == "pad-buttons") {
            read_ints(form, settings.bindings.pad_button.data(), bound_count);
        } else if (name == "keys") {
            read_ints(form, settings.bindings.key.data(), bound_count);
        } else if (name == "keys-wasd") {
            read_ints(form, settings.bindings.key_stick_wasd.data(), 4);
        } else if (name == "keys-arrows") {
            read_ints(form, settings.bindings.key_stick_arrows.data(), 4);
        } else if (name == "free-keys") {
            read_ints(form, settings.bindings.free_key.data(), free_bind_count);
        } else if (name == "free-pad") {
            read_ints(form, settings.bindings.free_pad.data(), free_bind_count);
        } else if (name == "key-walk") {
            settings.bindings.key_walk = std::atoi(text_of(value).c_str());
        } else if (name == "pad-centre") {
            settings.centres.push_back({text_of(value), float_of(form.child_at(2)), float_of(form.child_at(3))});
        }
    }
    return true;
}

static void write_ints(std::FILE* file, const char* name, const int* values, int count) {
    std::fprintf(file, "(%s", name);
    for (int i = 0; i < count; ++i) {
        std::fprintf(file, " %d", values[i]);
    }
    std::fputs(")\n", file);
}

bool settings_save(const Settings& settings) {
    const std::string path = settings_path();
    std::FILE* file = path.empty() ? nullptr : std::fopen(path.c_str(), "w");
    if (!file) {
        return false;
    }
    const StickShape& stick = settings.stick;
    const Bindings& bind = settings.bindings;
    std::fprintf(file, "(disc1 %s)\n(disc2 %s)\n", gsexp::quote_string(settings.disc1).c_str(),
                 gsexp::quote_string(settings.disc2).c_str());
    std::fprintf(file, "(fullscreen %s)\n", settings.fullscreen ? "true" : "false");
    std::fprintf(file, "(fov %d)\n(camera-distance %d)\n", settings.fov, settings.camera_distance);
    std::fprintf(file, "(friends-views %d)\n", settings.friends_views);
    std::fprintf(file, "(split-two %d)\n(split-three %d)\n", settings.split_two, settings.split_three);
    std::fprintf(file, "(inner-dead %g)\n(outer-dead %g)\n(curve %g)\n", stick.inner_dead, stick.outer_dead,
                 stick.curve);
    std::fprintf(file, "(gate %s)\n(gate-start %g)\n(gate-notch %g)\n(gate-pull %g)\n",
                 stick.gate ? "true" : "false", stick.gate_start, stick.gate_notch, stick.gate_pull);
    const char* const modes[] = {"off", "tilt", "roll", "look", "flick"};
    std::fprintf(file, "(cutscenes %s)\n", settings.cutscenes ? "true" : "false");
    std::fprintf(file, "(mouse %s)\n(right-stick-camera %s)\n(look-sensitivity %g)\n(look-invert %s)\n",
                 modes[static_cast<int>(settings.mouse_mode)], settings.right_stick_camera ? "true" : "false",
                 settings.look_sensitivity, settings.look_invert ? "true" : "false");
    std::fprintf(file, "(system-cursor %s)\n", settings.system_cursor ? "true" : "false");
    std::fprintf(file, "(mouse-sensitivity %g)\n(key-ramp-seconds %g)\n(key-walk-tilt %g)\n",
                 settings.mouse_sensitivity, settings.key_ramp_seconds, settings.key_walk_tilt);
    const char* const retries[] = {"off", "fast", "instant"};
    std::fprintf(file, "(quick-retry %s)\n(send-reports %s)\n", retries[static_cast<int>(settings.quick_retry)],
                 settings.send_reports ? "true" : "false");
    const char* const falls[] = {"original", "fast", "instant"};
    std::fprintf(file, "(fall-out-picked %s)\n", falls[static_cast<int>(settings.fall_out)]);
    std::fprintf(file, "(nintendo-accept-right %s)\n", settings.nintendo_accept_right ? "true" : "false");
    std::fprintf(file, "(rumble %s)\n", settings.rumble ? "true" : "false");
    std::fprintf(file, "(name %s)\n(party-open %s)\n", gsexp::quote_string(settings.name).c_str(),
                 settings.party_open ? "true" : "false");
    write_ints(file, "monkeys", settings.monkeys.data(), 4);
    write_ints(file, "ball-colors", settings.ball_colours.data(), 4);
    write_ints(file, "gloves", settings.gloves.data(), 4);
    std::fprintf(file, "(look-picked %s)\n(ui-scale %g)\n", settings.look_picked ? "true" : "false",
                 static_cast<double>(settings.ui_scale));
    std::fprintf(file, "(volume %g)\n(music %g)\n(effects %g)\n(voices %g)\n(mono %s)\n", settings.volume,
                 settings.music, settings.effects, settings.voices, settings.mono ? "true" : "false");
    std::fprintf(file, "(vsync %s)\n(msaa %d)\n(render-scale %d)\n", settings.vsync ? "true" : "false",
                 settings.msaa, settings.render_scale);
    std::fprintf(file, "(hud-width %d)\n(aspect %s)\n", settings.hud_width, settings.aspect_43 ? "4:3" : "wide");
    std::fprintf(file, "(frame-cap %d)\n(show-fps %s)\n", settings.frame_cap, settings.show_fps ? "true" : "false");
    write_ints(file, "pad-buttons", bind.pad_button.data(), bound_count);
    write_ints(file, "keys", bind.key.data(), bound_count);
    write_ints(file, "keys-wasd", bind.key_stick_wasd.data(), 4);
    write_ints(file, "keys-arrows", bind.key_stick_arrows.data(), 4);
    std::fprintf(file, "(key-walk %d)\n", bind.key_walk);
    write_ints(file, "free-keys", bind.free_key.data(), free_bind_count);
    write_ints(file, "free-pad", bind.free_pad.data(), free_bind_count);
    for (const PadCentre& centre : settings.centres) {
        std::fprintf(file, "(pad-centre %s %g %g)\n", gsexp::quote_string(centre.guid).c_str(), centre.x,
                     centre.y);
    }
    std::fclose(file);
    return true;
}
