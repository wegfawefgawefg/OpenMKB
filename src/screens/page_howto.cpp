// Game 2's how-to pages as a page: left and right turn them, B (and from the pause menu A and
// Start) closes them. decomp2: sel_ngc_rel_2_sel_ngc.c (X on the party game list), pause_menu.c
// u_pause_menu_load_how_to_play and its close
#include "audio/audio.hpp"
#include "screens/pages.hpp"
#include "screens/ui.hpp"
#include "state.hpp"

#include <algorithm>

// decomp2: the how-to's page turn 0x169; it opens with 0x6E and closes with 0x70
static constexpr int sound_turn = 0x169, sound_open = 0x6E, sound_close = 0x70;

// the mode being played, as the original's pause menu reads it from the menus' cursors
static int howto_mode(const State& state, int game_type) {
    const World& world = state.world;
    switch (game_type) {
    case 3: return std::min(static_cast<int>(world.race_rules.mode), 2);
    case 6: return std::min(static_cast<int>(world.billiards_rules.rule), 3);
    case 10: return std::min(static_cast<int>(world.boat_rules.mode), 2);
    case 12: return std::min(static_cast<int>(world.soccer_rules.mode), 2);
    case 13: return world.dogfight_rules.survival != 0 ? 1 : 0;
    case 16: return world.tennis_rules.tie_break != 0 ? 1 : 0; // the deuce row's words
    case 8: return world.golf_match != 0 ? 1 : 0;
    case 7: // decomp2: lbl_1_bss_1700: Normal, Challenge, Special, Normal 9 pins, Normal Strike
        return world.bowling_challenge != 0 ? 1
               : world.bowling_special != 0 ? 2
               : world.bowling_rule == 1    ? 3
               : world.bowling_rule == 2    ? 4
                                            : 0;
    default: return 0;
    }
}

int howto_game_type(const State& state) {
    const World& world = state.world;
    if (world.game != Game::two && world.screen != Screen::menu) {
        return -1;
    }
    switch (world.screen) {
    case Screen::stage:
        // decomp2: modeCtrl.gameType: Challenge 0, Practice 2, Story 14
        return world.run.practice != 0 ? 2 : world.run.course == Course::story ? 14 : 0;
    case Screen::race: return 3;
    case Screen::fight: return 4;
    case Screen::target: return 5;
    case Screen::billiards: return 6;
    case Screen::bowling: return 7;
    case Screen::golf: return 8;
    case Screen::shot: return 9;
    case Screen::boat: return 10;
    case Screen::soccer: return 12;
    case Screen::dogfight: return 13;
    case Screen::baseball: return 15;
    case Screen::tennis: return 16;
    case Screen::menu:
    case Screen::cutscene: break;
    }
    return -1;
}

void open_howto_page(State& state, int game_type, bool from_menu) {
    open_howto(state.pages.howto, game_type, from_menu, howto_mode(state, game_type));
    audio_play(state.audio, sound2(sound_open));
    open_page(state, Page::howto);
}

void howto_page(State& state, Ui& ui, float seconds) {
    HowTo& howto = state.pages.howto;
    const UiInput& in = ui.in;
    // decomp2: from the menus only B closes them; from the pause menu A, B and Start
    const bool closing = in.back || in.back_button || (!howto.from_menu && (in.accept || in.start));
    if (!howto.open || closing) {
        audio_play(ui.audio, sound2(sound_close));
        howto.open = false;
        // the pause panel drops in again
        state.pages.pause.open = false;
        close_page(state);
        return;
    }
    if (in.left || in.right) {
        howto.queued_turn = in.right ? 1 : -1;
    }
    if (in.clicked) {
        howto.queued_turn = in.mouse_x < 320 ? -1 : 1;
    }
    for (howto.pending = std::min(howto.pending + seconds * 60, 4.0f); howto.pending >= 1; howto.pending -= 1) {
        if (step_howto(howto, howto.queued_turn)) {
            audio_play(ui.audio, sound2(sound_turn));
        }
        howto.queued_turn = 0;
    }
    draw_howto(ui.canvas, howto);
}
