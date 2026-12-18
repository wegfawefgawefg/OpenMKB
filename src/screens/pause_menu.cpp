#include "screens/pause_menu.hpp"

#include "audio/audio.hpp"
#include "screens/fade.hpp"
#include "screens/ui.hpp"
#include "state.hpp"

#include <algorithm>
#include <cmath>

// decomp2: pause_menu.c's sounds: open 0x70, move 0x6F, choose 0x6E (A, B and Start alike)
static constexpr int sound_pause_move2 = 0x6F, sound_pause_choose2 = 0x6E;
// how long a way out takes, and the panel's last part of it going off down to y 608
static constexpr int exit_steps = 60, exit_drop_steps = 40;
static constexpr float exit_drop_y = 608;

static SoundId pause_sound(const Ui& ui, int id) {
    return ui.canvas.look2 ? sound2(id) : sound1(id);
}

// one step. decomp2: hud.c pause_menu_sprite_main (pauseMenuTargetYs), pause_menu.c
static int step_pause(PauseMotion& pause, float row_y) {
    pause.last_y = pause.y;
    pause.last_face_y = pause.face_y;
    pause.face_y += 0.2f * (row_y - pause.face_y);
    if (pause.leaving > 0) {
        pause.leaving -= 1;
        if (pause.leaving < exit_drop_steps) {
            pause.y += 0.075f * (exit_drop_y - pause.y);
        }
        return pause.leaving == 0 ? pause.taken : -1;
    }
    pause.y += 0.075f * (240 - pause.y);
    if (pause.wait > 0) {
        pause.wait -= 1;
        if (pause.wait == 0) {
            return pause.taken;
        }
    }
    return -1;
}

int run_pause_menu(State& state, Ui& ui, const std::vector<PauseRow>& rows, float seconds) {
    PauseMotion& pause = state.pages.pause;
    Canvas& canvas = ui.canvas;
    const int count = static_cast<int>(rows.size());
    // decomp2: pause_menu_sprite_draw: 36 apart, 30 for five rows or more
    const float gap = count >= 5 ? 30 : 36;
    float widest = 0;
    for (const PauseRow& row : rows) {
        widest = std::max(widest, text_width(Font::text, row.label) * 0.9f);
    }
    const float width = std::max(260.0f, widest + 150);
    const float height = gap * static_cast<float>(count) + 40;
    UiList& list = ui.list;
    list.rows = count;
    list.cursor = std::clamp(list.cursor, 0, count - 1);
    const auto row_y = [&](int row, float middle) {
        return middle - gap * static_cast<float>(count - 1) / 2 + gap * static_cast<float>(row);
    };
    if (!pause.open) {
        pause = {};
        pause.open = true;
        pause.face_y = row_y(list.cursor, pause.y);
        pause.last_face_y = pause.face_y;
    }

    // input, while nothing is taken
    const UiInput& in = ui.in;
    if (pause.taken < 0) {
        const int before = list.cursor;
        // round from the last row to the first and back. decomp2: u_handle_pause_menu_navigation
        list.cursor = (list.cursor + (in.down ? 1 : 0) - (in.up ? 1 : 0) + count) % count;
        int take = -1;
        for (int i = 0; i < count; ++i) {
            const float y = row_y(i, pause.y);
            if (mouse_in(in, 320 - width / 2, y - gap / 2, width, gap)) {
                in.hover = in.hover || rows[static_cast<std::size_t>(i)].usable;
                if (in.mouse_moved) {
                    list.cursor = i;
                }
                if (in.clicked) {
                    take = i;
                }
            }
        }
        if (list.cursor != before) {
            audio_play(ui.audio, pause_sound(ui, sound_pause_move2));
        }
        if (in.accept && take < 0) {
            take = list.cursor;
        }
        if (in.start || in.back) {
            take = 0;
        }
        if (take >= 0 && rows[static_cast<std::size_t>(take)].usable) {
            // decomp2: u_handle_pause_menu_navigation: it flashes and acts 2 steps on
            audio_play(ui.audio, pause_sound(ui, sound_pause_choose2));
            pause.taken = take;
            list.cursor = take;
            const PauseExit exit = rows[static_cast<std::size_t>(take)].exit;
            if (exit == PauseExit::none) {
                pause.wait = 2;
            } else {
                // decomp2: pause_menu.c exit: the mask to black (or white) over 60 with the music; Story's
                // Stage select brings the board's song in at once instead, the floor's out over 60
                // (u_activate_pause_menu_item's play_track_and_fade_out_other_tracks(0, 60, 100))
                const bool board_song = exit == PauseExit::white && state.world.run.course == Course::story;
                pause.leaving = exit_steps;
                start_screen_fade(state.fade, FadeKind::out, exit == PauseExit::white ? Colour{1, 1, 1, 1}
                                                                                       : Colour{0, 0, 0, 1},
                                  exit_steps, !board_song);
                if (board_song) {
                    audio_music_cross(ui.audio, Game::two, 0, 1.0f); // a paused world plays no stage sounds
                }
            }
        }
    }
    int acted = -1;
    for (pause.pending = std::min(pause.pending + seconds * 60, 4.0f); pause.pending >= 1;
         pause.pending -= 1) {
        const int done = step_pause(pause, row_y(list.cursor, pause.y));
        acted = done >= 0 ? done : acted;
    }

    // the panel, its rows, the face. decomp2: hud.c pause_menu_sprite_draw
    const float middle = pause.last_y + (pause.y - pause.last_y) * pause.pending;
    draw_wood(canvas, 320 - width / 2, middle - height / 2, width, height);
    const float face_x = 320 - widest / 2 - 40;
    for (int i = 0; i < count; ++i) {
        const PauseRow& row = rows[static_cast<std::size_t>(i)];
        const bool picked = list.cursor == i;
        Colour colour = !row.usable ? ui_gone : picked ? rgb(255, 255, 0) : rgb(128, 128, 0);
        if (i == pause.taken && (canvas.tick >> 2 & 1) != 0) {
            colour = rgb(255, 255, 255);
        }
        draw_words_fit(canvas, row.label, 320, row_y(i, middle), Align::centre, colour, 0.9f, widest);
    }
    Look face;
    face.x = face_x;
    face.y = pause.last_face_y + (pause.face_y - pause.last_face_y) * pause.pending;
    face.align = Align::centre;
    face.scale_x = 0.5f;
    face.scale_y = 0.325f;
    draw_bitmap(canvas, monkey_face(ui.monkey), face);
    if (acted >= 0) {
        pause.open = false;
    }
    return acted;
}
