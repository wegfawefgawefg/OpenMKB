// The title screen: our name in the discs' bubble letters, rolling in as game 1's title letters do
// and bobbing after, over the two games' logos. decomp: hud.c title_sprite_*
#include "render/sprite_frame.hpp"
#include "screens/cutscene_screen.hpp"
#include "screens/prompts.hpp"
#include "screens/theme.hpp"
#include "audio/stage_sounds.hpp"
#include "screens/stage_hud.hpp"
#include "screens/title_attract.hpp"
#include "state.hpp"

#include <algorithm>
#include <cmath>
#include <string_view>

// the letters game 1's logo has a picture of, SUPER's smaller than MONKEY BALL's
static Bitmap letter_picture(char letter) {
    switch (letter) {
    case 'A':
        return bmp_adv_title_mnk_a;
    case 'B':
        return bmp_adv_title_mnk_b;
    case 'E':
        return bmp_adv_title_mnk_e;
    case 'K':
        return bmp_adv_title_mnk_k;
    case 'L':
        return bmp_adv_title_mnk_l;
    case 'M':
        return bmp_adv_title_mnk_m;
    case 'N':
        return bmp_adv_title_mnk_n;
    case 'O':
        return bmp_adv_title_mnk_o;
    case 'Y':
        return bmp_adv_title_mnk_y;
    case 'S':
        return bmp_adv_title_spr_s;
    case 'U':
        return bmp_adv_title_spr_u;
    case 'P':
        return bmp_adv_title_spr_p;
    case 'R':
        return bmp_adv_title_spr_r;
    default:
        return bmp_com_ascii; // none: the banner font's letter stands in
    }
}

static bool small_letter(Bitmap bitmap) {
    return bitmap >= bmp_adv_title_spr_s && bitmap <= bmp_adv_title_spr_r;
}

struct NamePlace {
    float x, y, scale;
};

// where each letter of the name rests: a row a word, each on an arch as MONKEY is, flatter the
// fewer letters it has
static int place_name(NamePlace* places) {
    static constexpr float gap = 84, arch = 64, widest = 540, row_gap = 92, middle_y = 140, rows_scale = 0.8f;
    static constexpr int monkey_letters = 6;
    const std::string_view name = game_name;
    int rows = 1;
    for (const char c : name) {
        rows += c == ' ';
    }
    int count = 0;
    std::size_t from = 0;
    for (int row = 0; row < rows && count < title_letters; ++row) {
        const std::size_t end = std::min(name.find(' ', from), name.size());
        const int letters = static_cast<int>(std::min<std::size_t>(end - from, title_letters - count));
        const float across = static_cast<float>(std::max(letters - 1, 1)) * gap;
        const float scale = std::min(1.0f, widest / across) * (rows > 1 ? rows_scale : 1.0f);
        const float bend = arch * std::min(1.0f, static_cast<float>(letters - 1) / (monkey_letters - 1));
        const float y = middle_y + (static_cast<float>(row) - static_cast<float>(rows - 1) / 2) * row_gap;
        for (int i = 0; i < letters; ++i) {
            const float t = letters > 1 ? static_cast<float>(i) / static_cast<float>(letters - 1) * 2 - 1 : 0;
            places[count++] = {320 + t * across / 2 * scale, y + bend * scale * (t * t - 0.5f), scale};
        }
        from = end + 1;
    }
    return count;
}

static char name_letter(int index) {
    int at = 0;
    for (const char c : std::string_view(game_name)) {
        if (c != ' ' && at++ == index) {
            return c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c;
        }
    }
    return ' ';
}

static Look letter_look(float x, float y, float scale, float turn) {
    return {.x = x, .y = y, .align = Align::centre, .scale_x = scale, .scale_y = scale, .turn = turn};
}

// one bubble: its shadow, the letter, the ball round it. decomp: title_sprite_draw
static void draw_bubble(Canvas& canvas, char letter, float x, float y, float scale, float turn) {
    static const Colour yellow = rgb(255, 236, 0);
    draw_bitmap(canvas, bmp_adv_title_mnk_kage, letter_look(x, y + 7 * scale, scale, 0));
    const Bitmap picture = letter_picture(letter);
    Look look = letter_look(x, y, scale * (small_letter(picture) ? 88.0f / 72 : 1), turn);
    look.colour = {0, 0, 0, 1};
    look.add = {yellow.r, yellow.g, yellow.b, 0};
    if (picture == bmp_com_ascii) {
        look.scale_x = look.scale_y = 0.9f * scale;
        draw_text(canvas, Font::asc_72x64, std::string_view(&letter, 1), look);
    } else {
        draw_bitmap(canvas, picture, look);
    }
    draw_bitmap(canvas, bmp_adv_title_mnk_gawa, letter_look(x, y, scale, 0));
}

static void draw_name(Canvas& canvas, const Title& title, float landed, float seconds) {
    NamePlace places[title_letters];
    const int count = place_name(places);
    for (int i = 0; i < count; ++i) {
        const TitleLetter& letter = title.letters[i];
        const NamePlace& at = places[i];
        // rolled in, then bobbing
        const float bob = landed * 5 * std::sin(seconds * 2.3f + static_cast<float>(i) * 0.8f);
        const float sway = landed * 4 * std::sin(seconds * 1.7f + static_cast<float>(i) * 1.3f);
        const float pos = letter.last_pos + (letter.pos - letter.last_pos) * title.steps;
        draw_bubble(canvas, name_letter(i), at.x + pos * at.scale, at.y + bob * at.scale, at.scale,
                    pos * 256 * 360 / 65536 + sway);
    }
}

// the two games inside, under the name
static void draw_game_logos(Canvas& canvas, float shown) {
    if (shown <= 0) {
        return;
    }
    const float y = 286 + 30 * (1 - shown);
    draw_bitmap(canvas, bmp_rnk_monkeyball_logo, {.x = 248, .y = y, .align = Align::centre, .scale_x = 0.62f,
                                                  .scale_y = 0.62f, .colour = {1, 1, 1, shown}});
    draw_bitmap(canvas, bmp2_adv_logo, {.x = 396, .y = y, .align = Align::centre, .scale_x = 0.72f,
                                        .scale_y = 0.72f, .colour = {1, 1, 1, shown}});
}

// decomp: hud_show_title_banner
static void drop_title_letters(Title& title) {
    title.landed = title.last_landed = 0;
    for (int i = 0; i < title_letters; ++i) {
        title.letters[i] = {};
        title.letters[i].pos = 640 + static_cast<float>(i * 31 % 20) + static_cast<float>(i) * 12;
        title.letters[i].vel = -10;
        title.letters[i].last_pos = title.letters[i].pos;
    }
}

// `keep_letters`: the banner already came down over the demo
static void start_title(Title& title, bool keep_letters = false) {
    ReplayShelf shelf = std::move(title.attract.shelf); // kept between loops
    const TextureId splash2 = title.attract.splash2;
    const int movie_index = title.attract.movie_index;
    TitleLetter letters[title_letters];
    std::copy(std::begin(title.letters), std::end(title.letters), letters);
    const float landed = title.landed, last_landed = title.last_landed;
    title = {};
    title.attract.shelf = std::move(shelf);
    title.attract.movie_index = movie_index;
    title.attract.splash2 = splash2;
    title.started = true;
    if (!keep_letters) {
        drop_title_letters(title);
        return;
    }
    std::copy(std::begin(letters), std::end(letters), title.letters);
    title.landed = landed;
    title.last_landed = last_landed;
}

// decomp: title_sprite_main
static void step_title(Title& title) {
    bool landed = true;
    title.last_landed = title.landed;
    for (TitleLetter& letter : title.letters) {
        letter.last_pos = letter.pos;
        letter.pos += letter.vel;
        letter.landed = letter.landed || letter.pos <= 0;
        if (!letter.landed) {
            landed = false;
            continue;
        }
        if (std::abs(letter.vel) <= 2 && std::abs(letter.pos) <= 2) {
            letter.vel = letter.pos = 0;
        } else {
            letter.vel = letter.pos < 0 ? 4.0f : -1.0f;
            landed = false;
        }
    }
    if (landed) {
        title.landed += 0.05f * (1 - title.landed);
    }
}

// decomp: gamestart_sprite_main, options_sprite_main
static void draw_choices(State& state, Canvas& canvas, UiList& list) {
    static const char* const words[3] = {"Game Start", "Settings", "Quit"};
    const UiInput& in = state.ui;
    // game 2's title has no such menu (its PRESS START goes straight to the menus): while its stage
    // is behind, game 1's white box turns into game 2's brown wood, words and all
    const float two = std::clamp(state.backdrop.two, 0.0f, 1.0f);
    draw_text_box(canvas, 320, 394, 12, 3, 1 - two);
    if (two > 0.01f) {
        canvas.look2 = true;
        draw_wood(canvas, 152, 334, 336, 120, two);
        canvas.look2 = false;
    }
    const auto mix = [two](Colour one, Colour other) {
        return Colour{one.r + (other.r - one.r) * two, one.g + (other.g - one.g) * two,
                      one.b + (other.b - one.b) * two, one.a + (other.a - one.a) * two};
    };
    const Colour picked_colour = mix(rgb(255, 128, 0), ui_picked2);
    const Colour other_colour = mix(rgb(0, 0, 0, 0.5f), ui_bright);
    const int before = list.cursor;
    list.cursor = (list.cursor + (in.down ? 1 : 0) - (in.up ? 1 : 0) + 3) % 3;
    bool taken = in.accept || in.start;
    for (int i = 0; i < 3; ++i) {
        const float y = 366 + static_cast<float>(i) * 28;
        const bool under_mouse = mouse_in(in, 190, y - 14, 260, 28);
        in.hover = in.hover || under_mouse;
        if (under_mouse && in.mouse_moved) {
            list.cursor = i;
        }
        taken = taken || (under_mouse && in.clicked);
        const bool picked = list.cursor == i;
        Look look;
        look.x = 320;
        look.y = y;
        look.align = Align::centre;
        look.scale_x = look.scale_y = picked ? 1.0f : 0.8f;
        look.colour = picked ? picked_colour : other_colour;
        if (two > 0.01f) {
            // game 2's words have the shadow
            draw_words(canvas, words[i], 320, y, Align::centre, {look.colour.r, look.colour.g, look.colour.b, two},
                       look.scale_x);
            look.colour.a *= 1 - two;
        }
        draw_text(canvas, Font::text, words[i], look);
        if (picked) {
            const float half = text_width(Font::text, words[i]) / 2 + 18;
            for (const float side : {-1.0f, 1.0f}) {
                Look arrow;
                arrow.x = 320 + side * half;
                arrow.y = y;
                arrow.align = Align::centre;
                arrow.turn = side * -90;
                arrow.colour = picked_colour;
                draw_bitmap(canvas, bmp_how_cont_arrow, arrow);
            }
        }
    }
    if (list.cursor != before) {
        audio_play(state.audio, sound_pause_cursor);
    }
    if (!taken) {
        return;
    }
    const int choice = list.cursor;
    // game 1's GAME START asks submode_adv_start_init_func's 2 (decomp: u_play_sound_1(2)); game 2's took
    // its 2 at Start
    audio_play(state.audio, choice == 0 && !state.backdrop.to_two ? sound1(sound_start) : sound_accept);
    if (choice == 0) {
        // decomp2: adv.c submode_adv_start_main: a 32-step fade to black with the music, then the menus
        start_screen_fade(state.fade, FadeKind::out, {0, 0, 0, 1}, 32, true);
        state.pages.title.leaving = true;
    } else {
        open_page(state, choice == 1 ? Page::settings : Page::quit);
    }
}

// Game 1's title sky and game 2's jungle take turns behind it. The sky has the makers' names baked
// along its top and bottom, so it is always cut in past them and the ones that matter are put in the
// corners, for both games. decomp: hud_show_adv_copyright_info
static void draw_title_backdrop(Canvas& canvas, const Backdrop& backdrop, float seconds) {
    static constexpr float without_names = 1.46f;
    const float wide = sprite_frame(canvas.renderer.width, canvas.renderer.height).spread / 320;
    draw_menu_backdrop(canvas, backdrop, seconds, bmp_adv_title_bg, std::max(without_names - wide, 1.0f));
    // they keep to the corners at any UI size
    const Zoom about = canvas.zoom_about;
    canvas.zoom_about = Zoom::corners;
    Look look;
    look.y = 468;
    canvas.anchor = -1;
    look.x = 16;
    look.align = Align::left_bottom;
    draw_bitmap(canvas, bmp_com_str_sega, look);
    canvas.anchor = 1;
    canvas.group_x = 640; // the words and their (c) as one
    canvas.group_y = 480;
    look.x = 624;
    look.align = Align::right_bottom;
    static constexpr std::string_view owners = "AMUSEMENT VISION,LTD. / SEGA,2001,2002";
    draw_words(canvas, std::string(owners), look.x, look.y, Align::right_bottom, {1, 1, 1, 1}, 1, Font::asc_8x16);
    look.x -= text_width(Font::asc_8x16, owners) + 6;
    draw_bitmap(canvas, bmp_com_copyright_02, look);
    canvas.group_x = canvas.group_y = -1;
    canvas.anchor = 0;
    canvas.zoom_about = about;
}

// the light running along PRESS START: each letter's add colour is a sine 64 steps round, each
// letter a step behind the one before and the next word further behind. It never blinks off.
// decomp2: hud.c create_titlescreen_press_start_sprites, sprite_titlescreen_press_start_tick
static Colour press_light(float steps, float behind) {
    const float t = 0.5f * (1 + std::sin((steps + behind) * 3.14159265f / 32));
    return {std::clamp(510 * t - 255, 0.0f, 255.0f) / 255, std::clamp(447 * t - 255, 0.0f, 255.0f) / 255,
            std::clamp(383 * t - 255, 0.0f, 255.0f) / 255, 0};
}

static void draw_press_start(Canvas& canvas, Title& title, float seconds) {
    static constexpr float y = 426, size = 1.4f, gap = 6;
    title.press_steps += std::min(seconds, 0.1f) * 60;
    static constexpr std::string_view press = "PRESS";
    const float word = text_width(Font::asc_20x20, press) + gap;
    float x = 320 - (word + prompt_width(canvas, 0, Action::pause) * size) / 2;
    // PRESS (255, 240, 240), then the seat's own Start in START's place, a word further on
    for (std::size_t i = 0; i < press.size(); ++i) {
        const std::string letter(1, press[i]);
        Look look;
        look.x = x;
        look.y = y;
        look.align = Align::left_centre;
        look.colour = rgb(255, 240, 240);
        look.add = press_light(title.press_steps, -static_cast<float>(i));
        draw_text(canvas, Font::asc_20x20, letter, look);
        x += text_width(Font::asc_20x20, letter);
    }
    draw_prompt(canvas, 0, Action::pause,
                {.x = x + gap, .y = y, .align = Align::left_centre, .scale_y = size,
                 .add = press_light(title.press_steps, -5)});
}

// adv_skip_to_title's sound and song: 0x22 at 20 (u_play_sound_0(0xA022)) and the title's song at once
// (game 2's u_play_music(0x36, 0); game 1's 3 unless its demo's 2 is playing: ours has the one title song)
static void title_skip_sounds(State& state, bool two, bool song) {
    const int id = 0x22;
    audio_play(state.audio, two ? sound2(id) : sound1(id), {.volume = 20});
    if (song) {
        audio_music(state.audio, Game::two, title_track2, 0);
    }
}

// Start over the attract loop: the title's banner comes down over it for 30 steps, PRESS START and the
// rest go, then the title. decomp: adv_skip_to_title(30) (both games)
static void skip_to_title(State& state, Title& title) {
    constexpr int skip_steps = 30;
    TitleAttract& attract = title.attract;
    title_skip_sounds(state, attract.two, attract.part != AttractPart::demo);
    if (attract.press != SpeechPhase::none) {
        attract.press = SpeechPhase::closing;
        attract.press_steps = 0;
    }
    drop_title_letters(title);
    if (attract.part == AttractPart::demo) {
        attract.demo.banner = skip_steps; // its own way to the title (attract_demo.cpp)
        return;
    }
    close_title_attract(attract);
    title.skip = skip_steps;
}

void title_page(State& state, Canvas& canvas, float seconds) {
    Title& title = state.pages.title;
    if (!title.started) {
        start_title(title);
        // decomp2: adv.c submode_adv_title_reinit_func: in from black over 30
        start_screen_fade(state.fade, FadeKind::in, {0, 0, 0, 1}, 30);
        // back from the menus or a game: 0x22 at 20 over the usual (u_play_sound_0(0xA022), both games)
        if (state.pages.attract_soon == AttractPart::none) {
            const int id = 0x22;
            audio_play(state.audio, state.backdrop.to_two ? sound2(id) : sound1(id), {.volume = 20});
        }
        // the boot's logo first
        if (state.pages.attract_soon != AttractPart::none) {
            title.attract.movie_index = std::clamp(state.options.attract - 6, 0, 2); // --attract 6-8
            title.attract.two = state.options.attract >= 6; // 6-9 game 2's movie and demo, 10 its how-to, 11 its replays
            start_title_attract(title.attract, state.pages.attract_soon, state.fade, state.data);
            state.pages.attract_soon = AttractPart::none;
            if (!state.records.loaded) {
                read_records(state.records);
            }
        }
    }
    const UiInput& in = state.ui;
    const bool logo = title.attract.part == AttractPart::logo || title.attract.part == AttractPart::first_logo2;
    if (title.attract.part == AttractPart::logo) {
        audio_music(state.audio, Game::one, no_track, 0.5f); // the logo has none
    } else if (!logo && !attract_world(title.attract) && title.attract.part != AttractPart::movie &&
               title.attract.part != AttractPart::replay) { // the replay's world comes in its first step
        play_theme_music(state.audio, state.backdrop, false, true);
    }
    bool start = in.start || in.accept || in.clicked;
    for (title.steps += std::min(seconds, 0.1f) * 60; title.steps >= 1; title.steps -= 1) {
        // the attract loop, then the title again. decomp: adv.c
        if (title.attract.part != AttractPart::none) {
            // the title's banner comes down over the attract: game 1's demo's end, or Start's
            const bool banner = (title.attract.part == AttractPart::demo && title.attract.demo.banner >= 0) ||
                                title.skip >= 0;
            // Start's banner is down: the title, in from black only if a fade was going.
            // decomp: mode_adv_func's titleSkipTimer, submode_adv_title_init_func
            if (title.skip >= 0 && --title.skip < 0) {
                const bool fading = state.fade.kind != FadeKind::none;
                start_title(title, true);
                state.view.previous = state.view.current = state.seen; // the replay's world goes
                if (fading) {
                    start_screen_fade(state.fade, FadeKind::in, {0, 0, 0, 1}, 30);
                }
                start = false;
                continue;
            }
            // the how-to's minimap and the replay's (attract_howto.cpp, attract_replay.cpp)
            const World* map_world = attract_world(title.attract);
            if (title.attract.part == AttractPart::howto || (title.attract.part == AttractPart::replay && map_world)) {
                const bool two = title.attract.part == AttractPart::howto ? title.attract.howto.game == Game::two
                                                                          : map_world->game == Game::two;
                load_minimap(two ? state.view.minimap : state.view.minimap1, state.data.discs[two ? 1 : 0],
                             state.renderer, !two);
            }
            const bool demo_end = title.attract.part == AttractPart::demo || title.attract.part == AttractPart::demo2 ||
                                  title.attract.part == AttractPart::movie;
            if (!step_title_attract(title.attract, state.fade, state.audio, start && !banner, state.data,
                                    state.view, state.cutscene)) {
                start_title(title, banner);
                // game 2's movie and demo: the title in from black over 30, with adv_skip_to_title(1)'s
                // sound and song. decomp2: submode_adv_movie_return_func
                if (!banner) {
                    start_screen_fade(state.fade, FadeKind::in, {0, 0, 0, 1}, 30);
                    if (demo_end) {
                        title_skip_sounds(state, true, true);
                    }
                }
                start = false;
                continue;
            }
            if (title.attract.part == AttractPart::demo && title.attract.demo.banner >= 0) {
                if (!banner) {
                    drop_title_letters(title);
                    title_skip_sounds(state, false, false); // decomp: adv_skip_to_title(100) at 2602
                }
            }
            if (banner || (title.attract.part == AttractPart::demo && title.attract.demo.banner >= 0)) {
                step_title(title);
            }
            // the music. Game 2's demo's from 270 steps in, out over 60 as it goes. decomp2: fn_1_F7FC,
            // adv_demo_tick_function's g_change_music_volume(-1, 60, 0)
            if (title.attract.part == AttractPart::demo2) {
                const int song = attract_demo2_song(title.attract.demo2);
                audio_music(state.audio, Game::two, song < 0 ? no_track : song, song < 0 ? 1.0f : 0.0f);
                title.attract.demo2.song_up = song >= 0 && audio_music_started(state.audio, Game::two, song);
            } else if (const World* replay = attract_world(title.attract)) {
                // game 1's opening demo's own (decomp: submode_adv_demo_init_func's u_play_music(2, 0)); the
                // how-to's own (game 1's 20 at -10, u_play_music(0xFFF60014, 0); game 2's 7,
                // u_play_music(0xFFF60007, 0), whose mode 0 has no volume); the replay's stage's (game 1's
                // at -10, game 2's at 90: g_handle_world_bgm(90)), kept under the rankings and their
                // replays; none asked once Start's banner is down (the title's).
                // decomp: submode_adv_info_init_func, submode_adv_game_ready_init_func, submode_adv_ranking_main_func
                static constexpr int demo_song = 2, howto_song = 20, howto_song2 = 7;
                const AttractPart part = title.attract.part;
                const bool two = replay->game == Game::two;
                const bool keep = title.skip >= 0 || part == AttractPart::ranking ||
                                  (part == AttractPart::demo && title.attract.demo.banner >= 0);
                const int song = part == AttractPart::demo ? demo_song
                                 : part == AttractPart::howto ? (two ? howto_song2 : howto_song)
                                                              : -1;
                play_stage_sounds(state.audio, *replay, keep ? -1 : stage_background(state.view), song, true);
                if (!keep && part != AttractPart::demo && !(two && part == AttractPart::howto)) {
                    audio_music_duck(state.audio, two ? 0.9f : 245.0f / 255, 0);
                }
                title.attract.demo.song_up = audio_music_started(state.audio, Game::one, demo_song);
                if (part == AttractPart::demo && title.attract.demo.banner >= 0) {
                    play_theme_music(state.audio, state.backdrop, false, true); // ours: the title's song (decomp: the demo's goes on)
                }
            }
            start = false;
            continue;
        }
        step_title(title);
        // decomp: submode_adv_title_main_func: out to black over the last 30 of its 1200
        title.idle += title.leaving ? 0 : 1;
        if (title.idle == 1170) {
            start_screen_fade(state.fade, FadeKind::out, {0, 0, 0, 1}, 30);
        }
        // game 2's loop when the backdrop has turned to it
        if (title_stood(title.idle)) {
            title.attract.two = state.backdrop.to_two;
            start_title_attract(title.attract, AttractPart::howto, state.fade, state.data);
            if (!state.records.loaded) {
                read_records(state.records); // the tables it shows
            }
        }
    }
    // the replay had the view: the party's world again
    if (!attract_world(title.attract) && state.view.current.screen != state.seen.screen) {
        state.view.previous = state.view.current = state.seen;
    }
    if (title.attract.part == AttractPart::logo || title.attract.part == AttractPart::first_logo2) {
        draw_title_attract(canvas, title.attract, state.records, state.view.things, title.steps);
        return; // Start shortens it (attract_logo.cpp)
    }
    if (title.attract.part != AttractPart::none) {
        // Start: the title again, in over 30. decomp: adv_skip_to_title(30)
        if (title.attract.part == AttractPart::movie) {
            draw_cutscene_screen(state.cutscene, canvas); // its lines and its own fades
        } else if (!attract_world(title.attract)) {
            draw_title_backdrop(canvas, state.backdrop, state.pages.seconds);
        }
        const World* shown = attract_world(title.attract);
        draw_title_attract(canvas, title.attract, state.records,
                           shown && shown->game == Game::two ? state.view.things2 : state.view.things, title.steps);
        if (title.attract.part == AttractPart::howto || ((title.attract.part == AttractPart::replay ||
                                                           title.attract.part == AttractPart::ranking) && shown)) {
            // the face on its minimap
            const bool two = title.attract.part == AttractPart::howto ? title.attract.howto.game == Game::two
                                                                      : shown->game == Game::two;
            draw_minimap_face(canvas, StageHud{}, (two ? state.view.minimap : state.view.minimap1).face);
        }
        // game 1's demo's end, or Start's: the banner coming down over it
        if ((title.attract.part == AttractPart::demo && title.attract.demo.banner >= 0) || title.skip >= 0) {
            const float landed = title.last_landed + (title.landed - title.last_landed) * title.steps;
            draw_name(canvas, title, landed, state.pages.seconds);
            draw_game_logos(canvas, landed);
        }
        // game 2's demo: the title's PRESS START (its y is 434; ours stays at 426, where the pad's taller
        // button picture clears the copyright line under it)
        if (title.attract.part == AttractPart::demo2) {
            draw_press_start(canvas, title, seconds);
        }
        const bool pressed = (in.start || in.accept || in.clicked) && title.skip < 0 &&
                             !(title.attract.part == AttractPart::demo && title.attract.demo.banner >= 0);
        if (pressed && leave_title_attract(title.attract, state.fade)) {
            // game 2's movie and demo go out to black first, then the title comes
        } else if (pressed) {
            skip_to_title(state, title);
        }
        return;
    }

    draw_title_backdrop(canvas, state.backdrop, state.pages.seconds);
    // between the last two steps
    const float landed = title.last_landed + (title.landed - title.last_landed) * title.steps;
    draw_name(canvas, title, landed, state.pages.seconds);
    draw_game_logos(canvas, landed);

    // Start, then what to do
    if (title.leaving) {
        // the menus come in from black over 30. decomp2: g_initialize_sel_ngc (start_screen_fade(0x100, 0, 30))
        if (state.fade.kind == FadeKind::hold) {
            close_page(state);
            start_screen_fade(state.fade, FadeKind::in, state.fade.colour, 30);
        }
        return;
    }
    if (title.choosing) {
        if ((in.up || in.down) && title.idle > 900) {
            title.idle = 900; // at least 300 more. decomp: submode_adv_title_main_func
        }
        if (in.back) {
            title.choosing = false;
            audio_play(state.audio, sound_back);
            return;
        }
        draw_choices(state, canvas, state.pages.open.back().list);
        return;
    }
    draw_press_start(canvas, title, seconds);
    if (in.start || in.accept || in.clicked) {
        title.choosing = true;
        // game 1's PRESS START asks 0x162 and opens GAME START / OPTIONS (decomp: submode_adv_title_main_func);
        // game 2's goes on at once with 2 (decomp2: submode_adv_start_init_func)
        audio_play(state.audio, state.backdrop.to_two ? sound2(sound_start) : sound1(0x162));
    } else if (in.escape) {
        open_page(state, Page::quit);
    }
}
