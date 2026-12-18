#include "screens/theme.hpp"

#include "audio/audio.hpp"
#include "render/renderer.hpp"
#include "render/sprite_frame.hpp"
#include "state.hpp"
#include "view/menu_stage.hpp"
#include "world/course.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>

// the shared look's turns: game 1's, then game 2's, each this long
static constexpr float turn_seconds = 32;
// how stiff the backdrop's spring is: following the cursor most of the way in about 0.6 s, and the
// slow turns in about 2.5 s
static constexpr float slow_stiffness = 1.9f;
// how far game 1's picture rises and grows, swooping away
static constexpr float swoop_rise = 120, swoop_grow = 1.2f;

Theme menu_theme(const World& world) {
    switch (world.menu.page) {
    case MenuPage::first:
    case MenuPage::main:
    case MenuPage::party_games:
        return Theme::both;
    case MenuPage::modes:
    case MenuPage::practice_floors:
        return course_game(static_cast<Course>(world.rush.picked_course)) == Game::two ? Theme::two : Theme::one;
    case MenuPage::story_stages:
        return Theme::two;
    default:
        return world.game == Game::two ? Theme::two : Theme::one;
    }
}

Theme front_theme(const State& state) {
    if (!state.pages.open.empty() && state.pages.open.front().page == Page::title) {
        return Theme::both;
    }
    if (state.seen.screen != Screen::menu) {
        return state.seen.started_game == Game::two ? Theme::two : Theme::one;
    }
    return menu_theme(state.seen);
}

Theme hovered_theme(const State& state) {
    const Menu& menu = state.seen.menu;
    if (!state.pages.open.empty() || state.seen.screen != Screen::menu) {
        return Theme::both;
    }
    if (menu.page == MenuPage::main) {
        return menu.cursor < main_first2 ? Theme::one : Theme::two;
    }
    if (menu.page == MenuPage::party_games) {
        return menu.cursor < party_first2 ? Theme::one : Theme::two;
    }
    return Theme::both;
}

// A critically damped spring, solved exactly: it eases in and out, and a target that changes
// midway is followed on from where it is and how fast it was going
void spring(float& at, float& speed, float target, float stiffness, float seconds) {
    const float off = at - target;
    const float push = speed + stiffness * off;
    const float fall = std::exp(-stiffness * seconds);
    at = target + (off + push * seconds) * fall;
    speed = (speed - stiffness * push * seconds) * fall;
    if (std::abs(at - target) < 0.0005f && std::abs(speed) < 0.005f) {
        at = target;
        speed = 0;
    }
}

void step_backdrop(Backdrop& backdrop, Theme theme, Theme hovered, float seconds) {
    // where to: the cursor's game, the page's, or the other's once a turn is up
    bool to_two = backdrop.to_two;
    backdrop.since += seconds;
    if (hovered != Theme::both) {
        to_two = hovered == Theme::two;
    } else if (theme != Theme::both) {
        to_two = theme == Theme::two;
    } else if (backdrop.since >= turn_seconds) {
        to_two = !backdrop.to_two;
    }
    if (to_two != backdrop.to_two) {
        backdrop.to_two = to_two;
        backdrop.since = 0;
    }
    const bool quick = hovered != Theme::both || theme != Theme::both;
    spring(backdrop.swoop, backdrop.swoop_speed, quick ? 1.0f : 0.0f, quick_stiffness, seconds);
    spring(backdrop.two, backdrop.speed, to_two ? 1.0f : 0.0f, quick ? quick_stiffness : slow_stiffness, seconds);
}

float backdrop_away(const Backdrop& backdrop) {
    return backdrop.swoop * (1 - backdrop.two);
}

void draw_menu_backdrop(Canvas& canvas, const Backdrop& backdrop, float seconds, Bitmap picture, float zoom) {
    const float two = std::clamp(backdrop.two, 0.0f, 1.0f);
    const float alpha = 1 - two;
    if (alpha <= 0) {
        return;
    }
    // over the whole window, drifting a little; swooping, it rises and grows away
    const SpriteFrame frame = sprite_frame(canvas.renderer.width, canvas.renderer.height);
    const float rise = backdrop.swoop * two;
    Look look;
    look.x = 320 + 10 * std::sin(seconds * 0.05f);
    look.y = 240 + 7 * std::sin(seconds * 0.037f) - swoop_rise * rise;
    look.align = Align::centre;
    look.scale_x = look.scale_y =
        (zoom + std::max(frame.spread / 320, frame.y / frame.scale / 240)) * (1 + swoop_grow * rise);
    // swooping, it goes sooner than a fade
    look.colour.a = std::pow(alpha, 1 + 0.8f * backdrop.swoop);
    const float ui_zoom = canvas.zoom;
    canvas.zoom = 1;
    draw_bitmap(canvas, picture, look);
    canvas.zoom = ui_zoom;
}

int party2_chosen(const World& world) {
    const Menu& menu = world.menu;
    if (menu.page == MenuPage::party_games) {
        return menu.accept_steps > 0 && menu.cursor >= party_first2 ? menu.cursor - party_first2 : -1;
    }
    if (world.game != Game::two) {
        return -1;
    }
    switch (menu.page) {
    case MenuPage::race:
        return 0;
    case MenuPage::fight:
        return 1;
    case MenuPage::target:
        return 2;
    case MenuPage::billiards:
        return 3;
    case MenuPage::bowling:
        return 4;
    case MenuPage::golf:
        return 5;
    case MenuPage::boat:
        return 6;
    case MenuPage::shot:
        return 7;
    case MenuPage::dogfight:
        return 8;
    case MenuPage::soccer:
        return 9;
    case MenuPage::baseball:
        return 10;
    case MenuPage::tennis:
        return 11;
    default:
        return -1;
    }
}

// decomp2: sel_ngc_rel_2_sel_ngc.c g_load_stage_for_menu_bg's callers: Main Game's once it is
// picked, a party game's once its row is
int menu_stage_wanted(const World& world) {
    const Menu& menu = world.menu;
    if (const int party = party2_chosen(world); party >= 0) {
        return menu_party_stages[party];
    }
    const bool main_picked = menu.page == MenuPage::first && menu.accept_steps > 0 && menu.cursor == first_main;
    if (main_picked || menu.page == MenuPage::main || menu.page == MenuPage::modes ||
        menu.page == MenuPage::practice_floors) {
        return menu_main_stage;
    }
    return menu_default_stage;
}

// decomp2: menuMusicTracks, each party game's own, by game 2's party list
static constexpr int party_tracks2[12] = {0x3E, 0x0F, 0x2F, 0x43, 0x0A, 0x0B, 0x2E, 0x48, 0x4A, 0x02, 0x2D, 0x3B};
// decomp2: adv.c submode_adv_title_reinit_func (u_play_music(0x36, 0))
// decomp2: g_initialize_sel_ngc: the menus' (5; 0x5A once every party game is bought)
static constexpr int menu_track2 = 5;

void play_theme_music(Audio& audio, const Backdrop& backdrop, bool story, bool title, int party2) {
    const bool two = backdrop.to_two;
    const float fade = backdrop.swoop > 0.5f ? 0.9f : 2.5f;
    if (title) {
        audio_music_cross(audio, Game::two, title_track2, fade);
        return;
    }
    // a party game's own, crossed in over 60 steps from the menus' and back out the same; from one row to
    // another the last one's stops and the new one starts at once at 100.
    // decomp2: menu_party_game_select_tick (g_change_music_volume(track, 60, ...); a row's change:
    // g_something_with_stopping_music_or_sfx, g_SoftStreamStart_with_some_defaults_2)
    const bool on_row = audio.music.game == Game::two &&
                        std::find(std::begin(party_tracks2), std::end(party_tracks2), audio.music.track) !=
                            std::end(party_tracks2);
    if (party2 >= 0 && party2 < 12) {
        if (on_row && audio.music.track != party_tracks2[party2]) {
            audio_music(audio, Game::two, party_tracks2[party2], 0);
        } else {
            audio_music_cross(audio, Game::two, party_tracks2[party2], 1);
        }
        return;
    }
    // Story's board is game 2's whatever the backdrop shows yet, its song in over 60 (from a file or a
    // scene). decomp2: scen_data.c DATASEL_OPEN, dmd_scen_scnplay_return_loading:
    // play_track_and_fade_out_other_tracks(0, 60, 100).
    // Game 2's menus' song rises over 30 on arrival; ours crosses with a swoop as the backdrop does.
    // decomp2: sel_ngc_rel_2_sel_ngc.c play_track_and_fade_out_other_tracks(5, 30, 100)
    const float arrive = story ? 1.0f : two && backdrop.swoop <= 0.5f ? 0.5f : fade;
    audio_music_cross(audio, two || story ? Game::two : Game::one, story ? 0 : two ? menu_track2 : 4,
                      on_row ? 1.0f : arrive);
}
