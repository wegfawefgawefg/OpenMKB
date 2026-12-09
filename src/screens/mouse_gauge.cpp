#include "screens/mouse_gauge.hpp"

#include "screens/ui.hpp"
#include "state.hpp"

#include <algorithm>
#include <cmath>
#include <string>

static constexpr float gauge_x = 320, gauge_y = 404, gauge_radius = 22; // bottom middle, over the HUD's floor
static constexpr float wheel_step = 10;         // percent a notch
static constexpr float distance_least = 100, distance_most = 300; // the Video page's slider
static constexpr float distance_ease = 10;      // a second: how fast the drawn distance follows
static constexpr float distance_linger = 1.2f;  // seconds the bar stays after the wheel stops

static bool playing_here(const State& state) {
    return state.world.screen != Screen::menu && state.pages.open.empty();
}

void step_mouse_show(State& state, float seconds) {
    MouseShow& show = state.mouse_show;
    Settings& settings = state.settings;
    const bool look = settings.mouse_mode == MouseMode::look && playing_here(state) &&
                      (state.devices.mouse_grabbed || state.options.mouse_capture);
    if (look && state.ui.wheel != 0) {
        const float wanted = static_cast<float>(settings.camera_distance) - state.ui.wheel * wheel_step;
        settings.camera_distance = static_cast<int>(std::lround(std::clamp(wanted, distance_least, distance_most)));
        show.distance_seconds = 0;
        show.distance_unsaved = true;
    }
    show.distance_seconds += seconds;
    // remembered as the slider is, once the wheel has stopped
    if (show.distance_unsaved && show.distance_seconds > distance_linger) {
        settings_save(settings);
        show.distance_unsaved = false;
    }
    const auto target = static_cast<float>(settings.camera_distance);
    show.distance = show.distance <= 0 ? target : show.distance + (target - show.distance) * (1 - std::exp(-seconds * distance_ease));
    if (std::abs(show.distance - target) < 0.05f) {
        show.distance = target;
    }
    state.view.camera_distance = show.distance;
    const float bar_wanted = look && show.distance_seconds < distance_linger ? 1.0f : 0.0f;
    show.distance_shown += std::clamp(bar_wanted - show.distance_shown, -seconds * 4, seconds * 8);

    const bool tilt = settings.mouse_mode == MouseMode::tilt && state.devices.mouse_steers && playing_here(state) &&
                      (state.devices.mouse_grabbed || state.options.mouse_capture);
    show.gauge += std::clamp((tilt ? 1.0f : 0.0f) - show.gauge, -seconds * 3, seconds * 6);
}

static void disc(Canvas& canvas, float x, float y, float radius, Colour colour) {
    Look look;
    look.x = x;
    look.y = y;
    look.align = Align::centre;
    look.scale_x = look.scale_y = radius / 26; // the picture is 52 across
    look.colour = colour;
    draw_bitmap(canvas, bmp_how_bar_circle, look);
}

void draw_mouse_show(State& state, Canvas& canvas, int seat) {
    const MouseShow& show = state.mouse_show;
    if (seat != 0 || (show.gauge <= 0 && show.distance_shown <= 0)) {
        return;
    }
    canvas.group_x = gauge_x;
    canvas.group_y = gauge_y;
    // the tilt gauge: the rim is a full tilt
    if (show.gauge > 0) {
        const float a = show.gauge * 0.8f;
        const Stick stick = state.devices.mouse;
        const float x = gauge_x + stick.x * gauge_radius, y = gauge_y - stick.y * gauge_radius;
        disc(canvas, gauge_x, gauge_y, gauge_radius + 1.5f, rgb(255, 255, 255, a * 0.6f));
        disc(canvas, gauge_x, gauge_y, gauge_radius - 0.5f, rgb(0, 0, 0, a * 0.55f));
        disc(canvas, gauge_x, gauge_y, 2.5f, rgb(255, 255, 255, a * 0.8f));
        disc(canvas, x, y, 6, rgb(0, 0, 0, a * 0.6f));
        disc(canvas, x, y, 4.5f, rgb(255, 230, 60, a));
    }
    // the camera distance, while the wheel turns it
    if (show.distance_shown > 0) {
        const float a = show.distance_shown * 0.75f;
        static constexpr float width = 90, height = 6;
        const float part = (show.distance - distance_least) / (distance_most - distance_least);
        const float left = gauge_x - width / 2, y = gauge_y + 8;
        draw_icon(canvas, Icon::video, left - 14, y, 18, 0, a);
        draw_fill(canvas, left, y - height / 2, width, height, rgb(0, 0, 0, a * 0.6f));
        draw_fill(canvas, left + 1, y - height / 2 + 1, (width - 2) * part, height - 2, rgb(255, 230, 60, a));
        const std::string words = std::to_string(static_cast<int>(std::lround(show.distance))) + "%";
        draw_words(canvas, words, gauge_x, y - 14, Align::centre, {1, 1, 1, a}, 0.6f);
    }
    canvas.group_x = canvas.group_y = -1;
}
