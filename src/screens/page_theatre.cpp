// The theatre (owner, 2026-12-09): any scene either game plays, watched alone. Game 2's scenes are
// played here by the cutscene player, as the attract loop's movie is, without the World; game 1's
// ending and staff roll are the World's, started by CommandKind::theatre (world/theatre.cpp), and the
// page comes back when the World is at the menus again. Back, Start or Escape skips a scene.
#include "party.hpp"
#include "screens/cutscene_screen.hpp"
#include "screens/pages.hpp"
#include "screens/ui.hpp"
#include "state.hpp"
#include "world/course2.hpp"
#include "world/theatre.hpp"

#include <string>

// game 2's: Story's scenes, then the four Challenge endings (this machine's first monkey's); then
// game 1's, by TheatreItem1
static constexpr int theatre_endings2 = 4;
static constexpr int theatre_rows2 = story_scenes + theatre_endings2;
static constexpr int theatre_rows = theatre_rows2 + theatre_items1;
static constexpr Course ending_courses2[theatre_endings2] = {Course::beginner2, Course::advanced2, Course::expert2,
                                                            Course::master2};

static std::string row_name(int row) {
    if (row == story_scene_opening) {
        return "Opening";
    }
    if (row == story_scene_last) {
        return "Epilogue";
    }
    if (row < story_scenes) {
        return "World " + std::to_string(row) + " cleared";
    }
    static const char* const endings[] = {"Beginner ending", "Advanced ending", "Expert ending", "Master ending"};
    if (row < theatre_rows2) {
        return endings[row - story_scenes];
    }
    static const char* const game1[theatre_items1] = {"Beginner ending", "Advanced ending", "Expert ending",
                                                      "Staff roll", "Staff roll"};
    return game1[row - theatre_rows2];
}

void theatre_page(State& state, Ui& ui) {
    ui_begin(ui, "Theatre", 8, 416, 320);
    for (int row = 0; row < theatre_rows; ++row) {
        const bool two = row < theatre_rows2 || row - theatre_rows2 == theatre_staff_roll2;
        const std::string game = two ? "SMB2: " : "SMB1: ";
        if (!ui_row(ui, game + row_name(row))) {
            continue;
        }
        if (row < theatre_rows2) {
            state.theatre_scene = row < story_scenes ? row
                                                     : ending_cutscene(ending_courses2[row - story_scenes],
                                                                       state.settings.monkeys[0]);
            start_screen_fade(state.fade, FadeKind::in, {0, 0, 0, 1}, 30);
            continue;
        }
        // game 1's and game 2's staff roll are the World's: alone only, and the page is back when it's over
        if (state.session.role != SessionRole::alone || state.world.screen != Screen::menu) {
            show_message(state, "The theatre is for playing alone");
            continue;
        }
        send_as_leader(state, {CommandKind::theatre, static_cast<std::uint8_t>(row - theatre_rows2), 0});
        state.theatre_wait = 1;
        state.pages.open.clear();
        break;
    }
    if (ui_back(ui)) {
        close_page(state);
    }
    ui_end(ui);
}

// a game 2 scene playing: its lines over it, and Back, Start or Escape fades it out; then the list
bool run_theatre_scene(State& state, Canvas& canvas) {
    if (state.theatre_scene < 0) {
        return false;
    }
    draw_cutscene_screen(state.cutscene, canvas);
    if (state.ui.back || state.ui.start || state.ui.escape) {
        skip_cutscene(state.cutscene);
    }
    if (state.cutscene.playing == state.theatre_scene && state.cutscene.done) {
        // an ending's list comes back in from white over 60
        const bool white = state.cutscene.white;
        state.theatre_scene = -1;
        state.fade = {};
        state.fade.kind = FadeKind::hold;
        start_screen_fade(state.fade, FadeKind::in, white ? Colour{1, 1, 1, 1} : Colour{0, 0, 0, 1}, white ? 60 : 30);
    }
    return true;
}

// game 1's over: the World is at the menus again, and the theatre comes back
void follow_theatre(State& state) {
    if (state.theatre_wait == 1 && state.world.theatre != 0) {
        state.theatre_wait = 2;
    } else if (state.theatre_wait == 2 && state.world.theatre == 0 && state.world.screen == Screen::menu) {
        state.theatre_wait = 0;
        state.pages.open.clear();
        open_page(state, Page::theatre);
    } else if (state.theatre_wait == 1 && state.world.screen == Screen::menu && state.pages.open.empty() &&
               state.session.role != SessionRole::alone) {
        state.theatre_wait = 0; // a party came meanwhile: it never started
    }
}
