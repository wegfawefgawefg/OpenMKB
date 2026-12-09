// The pause menu's View stage: this machine's pads, keys and mouse turn the camera round the stage.
// decomp: pause_menu_handle_view_stage_save_replay, view_create_text_sprites; decomp2: fn_2_1F66C
#include "input/stick.hpp"
#include "screens/prompts.hpp"
#include "state.hpp"

#include <algorithm>
#include <cstdlib>

static int push_of(int x, int y) {
    return std::abs(x) + std::abs(y);
}

// what the pads at this machine say, the one pushed furthest, and the mouse since the last step
static OverviewControls overview_controls(State& state, float mouse_x, float mouse_y) {
    OverviewControls controls;
    for (int seat = 0; seat < local_players; ++seat) {
        const PadInput& pad = state.inputs.pads[static_cast<std::size_t>(seat)];
        if (push_of(pad.stick_x, pad.stick_y) > push_of(controls.stick_x, controls.stick_y)) {
            controls.stick_x = pad.stick_x;
            controls.stick_y = pad.stick_y;
        }
        std::int8_t c_x = 0, c_y = 0;
        stick_to_pad(state.devices.looks[static_cast<std::size_t>(seat)].right, c_x, c_y);
        if (push_of(c_x, c_y) > push_of(controls.c_x, controls.c_y)) {
            controls.c_x = c_x;
            controls.c_y = c_y;
        }
    }
    const float per_pixel = state.settings.look_sensitivity * 65536.0f / 360;
    controls.mouse_side = -mouse_x * per_pixel;
    controls.mouse_up = (state.settings.look_invert ? mouse_y : -mouse_y) * per_pixel;
    return controls;
}

void run_overview(State& state, float seconds) {
    Overview& overview = state.view.overview;
    if (!page_up(state, Page::overview)) {
        overview.on = false;
        overview.mouse_x = overview.mouse_y = 0;
        return;
    }
    // online the party may leave the stage meanwhile: back to the pause menu
    if (state.world.screen != Screen::stage) {
        overview.on = false;
        close_page(state);
        return;
    }
    // the original's 60 steps a second; the frames blend them
    overview.seconds += seconds;
    int steps = 0;
    while (overview.seconds >= step_seconds && steps < max_steps_per_frame) {
        step_overview(overview, state.view, state.data, overview_controls(state, overview.mouse_x, overview.mouse_y));
        overview.mouse_x = overview.mouse_y = 0;
        overview.seconds -= step_seconds;
        steps += 1;
    }
    if (steps == max_steps_per_frame) {
        overview.seconds = 0;
    }
}

float overview_part(const State& state) {
    return static_cast<float>(std::clamp(state.view.overview.seconds / step_seconds, 0.0, 1.0));
}

void overview_page(State& state, Ui& ui) {
    // A, B or Start: back to the pause menu
    if (ui.in.accept || ui.in.back || ui.in.start) {
        audio_play(ui.audio, sound_pause);
        state.view.overview.on = false;
        close_page(state);
        return;
    }
    // the title at the top left, the stick's and the C stick's help along the bottom
    Canvas& canvas = ui.canvas;
    const Canvas kept = canvas;
    // each grows with the UI size no further than the screen is wide
    static constexpr float room = 592;
    const auto fit = [&](float width) { return std::min(state.settings.ui_scale, room / std::max(width, 1.0f)); };
    const char* title = "Stage Overview";
    const char* help = state.seen.started_game == Game::two
                           ? "{move} Rotate   {look} Pan camera   {back} Back"
                           : "{move} Rotate/Zoom   {look} Pan camera   {back} Back";
    const bool two = state.seen.started_game == Game::two;
    const Colour white = {1, 1, 1, 1};
    canvas.zoom_about = Zoom::corners;
    canvas.zoom = fit(text_width(Font::text, title));
    canvas.anchor = -1;
    draw_words(canvas, title, 24, 24, Align::left_top, white);
    canvas.zoom = fit(prompt_words_width(canvas, canvas.seat, help, 1));
    canvas.group_x = two ? 616 : 24;
    canvas.group_y = two ? 456 : 435;
    if (two) {
        canvas.anchor = 1;
        draw_prompt_words(canvas, canvas.seat, help, 616, 456, Align::right_bottom, white, 1, room);
    } else {
        draw_prompt_words(canvas, canvas.seat, help, 24, 435, Align::left_bottom, white, 1, room);
    }
    canvas.zoom = kept.zoom;
    canvas.zoom_about = kept.zoom_about;
    canvas.anchor = kept.anchor;
    canvas.group_x = kept.group_x;
    canvas.group_y = kept.group_y;
}
