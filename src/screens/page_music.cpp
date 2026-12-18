// The music page (owner, 2026-12-17): both games' songs to listen to, from a plank on the first page.
// This machine's own: it plays them on the music stream as the games do and never touches the World.
// While it is up the menus leave the music to it (main.cpp); once it's gone their song crosses back in.
#include "input/prompts.hpp"
#include "screens/pages.hpp"
#include "screens/prompts.hpp"
#include "screens/ui.hpp"
#include "state.hpp"

#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_scancode.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iterator>
#include <string>

// where a song plays, which is how the list is grouped under each game
enum SongGroup : std::uint8_t { group_menus, group_stages, group_scenes, group_party, group_endings, group_jingles,
                                group_unknown };
static constexpr const char* group_names[] = {"Menus", "Stages", "Story scenes", "Party games", "Endings",
                                              "Jingles", "Where it plays isn't known"};

// a song by its game's own number (audio/music_tracks.cpp). Names say what plays it; the disc's file name where
// nothing is known. `part`: one of a scene's songs, in the order they come
struct Song {
    Game game;
    std::int16_t track;
    SongGroup group;
    const char* name;
    std::uint8_t part;
};

static constexpr int adp2 = music2_adp_first; // game 2's Baseball and Tennis streams
// clang-format off
static constexpr Song songs[] = {
    // game 1's by their even numbers: the opening, then what repeats
    {Game::one, 0, group_menus, "Title", 0}, {Game::one, 2, group_menus, "Attract demo", 0},
    {Game::one, 4, group_menus, "Menus", 0}, {Game::one, 6, group_menus, "Menus, second song", 0},
    {Game::one, 72, group_menus, "Options", 0}, {Game::one, 66, group_menus, "Name entry", 0},
    {Game::one, 62, group_menus, "Results", 0}, {Game::one, 64, group_menus, "Prize giving", 0},
    {Game::one, 40, group_menus, "Continue", 0},
    {Game::one, 20, group_stages, "Jungle", 0}, {Game::one, 22, group_stages, "Water", 0},
    {Game::one, 24, group_stages, "Night", 0}, {Game::one, 26, group_stages, "Sunset", 0},
    {Game::one, 28, group_stages, "Space", 0}, {Game::one, 30, group_stages, "Sand", 0},
    {Game::one, 32, group_stages, "Ice", 0}, {Game::one, 34, group_stages, "Storm", 0},
    {Game::one, 36, group_stages, "Bonus stage", 0}, {Game::one, 38, group_stages, "Master", 0},
    {Game::one, 8, group_party, "Monkey Race: menu", 0}, {Game::one, 44, group_party, "Monkey Race", 0},
    {Game::one, 10, group_party, "Monkey Fight: menu", 0}, {Game::one, 46, group_party, "Monkey Fight", 0},
    {Game::one, 12, group_party, "Monkey Target: menu", 0}, {Game::one, 50, group_party, "Monkey Target", 0},
    {Game::one, 14, group_party, "Monkey Billiards: menu", 0}, {Game::one, 52, group_party, "Monkey Billiards", 0},
    {Game::one, 16, group_party, "Monkey Bowling: menu", 0}, {Game::one, 54, group_party, "Monkey Bowling", 0},
    {Game::one, 18, group_party, "Monkey Golf: menu", 0}, {Game::one, 56, group_party, "Monkey Golf", 0},
    {Game::one, 68, group_endings, "Ending", 0}, {Game::one, 70, group_endings, "Staff roll", 0},
    {Game::one, 42, group_jingles, "Game over", 0},
    {Game::one, 48, group_unknown, "omk", 0}, {Game::one, 58, group_unknown, "omk2", 0},
    {Game::one, 60, group_unknown, "grep", 0},

    // game 2's
    {Game::two, 40, group_menus, "Logo", 0}, {Game::two, 54, group_menus, "Title", 0},
    {Game::two, 95, group_menus, "Attract demo", 0}, {Game::two, 5, group_menus, "Menus", 0},
    {Game::two, 0, group_menus, "Story: world select", 0}, {Game::two, 48, group_menus, "Name entry", 0},
    {Game::two, 49, group_menus, "Prize giving", 0}, {Game::two, 12, group_menus, "Continue", 0},
    // by world (audio/stage_sounds.cpp), named as Story names them
    {Game::two, 7, group_stages, "World 1: Jungle Island", 0}, {Game::two, 1, group_stages, "World 2: Volcanic Magma", 0},
    {Game::two, 4, group_stages, "World 3: Under the Ocean", 0}, {Game::two, 64, group_stages, "World 4: Inside a Whale", 0},
    {Game::two, 61, group_stages, "World 5: Amusement Park", 0}, {Game::two, 6, group_stages, "World 6: Boiling Pot", 0},
    {Game::two, 63, group_stages, "World 7: Bubbly Washing Machine", 0},
    {Game::two, 70, group_stages, "World 8: Clock Tower Factory", 0}, {Game::two, 16, group_stages, "World 9: Space Colony", 0},
    {Game::two, 58, group_stages, "World 10: Dr. Bad-Boon's Base", 0}, {Game::two, 42, group_stages, "Bonus stage", 0},
    {Game::two, 41, group_stages, "Last ten seconds", 0},
    // Story's scenes by chapter (view/cutscene.cpp): SCENE1A the opening, 1B to 10 after each world, LAST
    {Game::two, 51, group_scenes, "Opening", 1}, {Game::two, 52, group_scenes, "Opening", 2},
    {Game::two, 53, group_scenes, "Opening", 3}, {Game::two, 55, group_scenes, "Opening", 4},
    {Game::two, 102, group_scenes, "World 1 cleared", 1}, {Game::two, 103, group_scenes, "World 1 cleared", 2},
    {Game::two, 104, group_scenes, "World 1 cleared", 3},
    {Game::two, 105, group_scenes, "World 2 cleared", 1}, {Game::two, 106, group_scenes, "World 2 cleared", 2},
    {Game::two, 107, group_scenes, "World 2 cleared", 3}, {Game::two, 108, group_scenes, "World 2 cleared", 4},
    {Game::two, 109, group_scenes, "World 2 cleared", 5}, {Game::two, 110, group_scenes, "World 2 cleared", 6},
    {Game::two, 111, group_scenes, "World 2 cleared", 7}, {Game::two, 112, group_scenes, "World 2 cleared", 8},
    {Game::two, 92, group_scenes, "World 3 cleared", 1}, {Game::two, 93, group_scenes, "World 3 cleared", 2},
    {Game::two, 94, group_scenes, "World 3 cleared", 3}, {Game::two, 96, group_scenes, "World 3 cleared", 4},
    {Game::two, 97, group_scenes, "World 3 cleared", 5}, {Game::two, 98, group_scenes, "World 3 cleared", 6},
    {Game::two, 99, group_scenes, "World 3 cleared", 7}, {Game::two, 100, group_scenes, "World 3 cleared", 8},
    {Game::two, 113, group_scenes, "World 4 cleared", 1}, {Game::two, 114, group_scenes, "World 4 cleared", 2},
    {Game::two, 115, group_scenes, "World 4 cleared", 3}, {Game::two, 116, group_scenes, "World 4 cleared", 4},
    {Game::two, 117, group_scenes, "World 4 cleared", 5}, {Game::two, 118, group_scenes, "World 4 cleared", 6},
    {Game::two, 119, group_scenes, "World 4 cleared", 7},
    {Game::two, 123, group_scenes, "World 5 cleared", 1}, {Game::two, 124, group_scenes, "World 5 cleared", 2},
    {Game::two, 125, group_scenes, "World 5 cleared", 3}, {Game::two, 126, group_scenes, "World 5 cleared", 4},
    {Game::two, 127, group_scenes, "World 5 cleared", 5}, {Game::two, 128, group_scenes, "World 5 cleared", 6},
    {Game::two, 129, group_scenes, "World 5 cleared", 7},
    {Game::two, 120, group_scenes, "World 6 cleared", 1}, {Game::two, 121, group_scenes, "World 6 cleared", 2},
    {Game::two, 122, group_scenes, "World 6 cleared", 3},
    {Game::two, 130, group_scenes, "World 7 cleared", 1}, {Game::two, 131, group_scenes, "World 7 cleared", 2},
    {Game::two, 132, group_scenes, "World 7 cleared", 3}, {Game::two, 133, group_scenes, "World 7 cleared", 4},
    {Game::two, 134, group_scenes, "World 7 cleared", 5}, {Game::two, 135, group_scenes, "World 7 cleared", 6},
    {Game::two, 138, group_scenes, "World 8 cleared", 1}, {Game::two, 139, group_scenes, "World 8 cleared", 2},
    {Game::two, 140, group_scenes, "World 9 cleared", 1}, {Game::two, 141, group_scenes, "World 9 cleared", 2},
    {Game::two, 142, group_scenes, "World 10 cleared", 1}, {Game::two, 143, group_scenes, "World 10 cleared", 2},
    {Game::two, 144, group_scenes, "World 10 cleared", 3}, {Game::two, 145, group_scenes, "World 10 cleared", 4},
    {Game::two, 146, group_scenes, "World 10 cleared", 5},
    {Game::two, 136, group_scenes, "Epilogue", 1}, {Game::two, 137, group_scenes, "Epilogue", 2},
    // the party games: each one's menu, then its own
    {Game::two, 62, group_party, "Monkey Race: menu", 0}, {Game::two, 65, group_party, "Monkey Race", 0},
    {Game::two, 69, group_party, "Monkey Race: Advanced", 0}, {Game::two, 73, group_party, "Monkey Race: Expert", 0},
    {Game::two, 15, group_party, "Monkey Fight: menu", 0}, {Game::two, 14, group_party, "Monkey Fight", 0},
    {Game::two, 56, group_party, "Monkey Fight: view", 0},
    {Game::two, 47, group_party, "Monkey Target: menu", 0}, {Game::two, 60, group_party, "Monkey Target", 0},
    {Game::two, 67, group_party, "Monkey Billiards: menu", 0}, {Game::two, 9, group_party, "Monkey Billiards", 0},
    {Game::two, 10, group_party, "Monkey Bowling: menu", 0}, {Game::two, 43, group_party, "Monkey Bowling", 0},
    {Game::two, 11, group_party, "Monkey Golf: menu", 0}, {Game::two, 66, group_party, "Monkey Golf", 0},
    {Game::two, 57, group_party, "Monkey Golf: view", 0},
    {Game::two, 46, group_party, "Monkey Boat: menu", 0}, {Game::two, 8, group_party, "Monkey Boat", 0},
    {Game::two, 71, group_party, "Monkey Boat: Advanced", 0}, {Game::two, 75, group_party, "Monkey Boat: Expert", 0},
    {Game::two, 72, group_party, "Monkey Shot: menu", 0}, {Game::two, 78, group_party, "Monkey Shot", 0},
    {Game::two, 82, group_party, "Monkey Shot: Advanced", 0}, {Game::two, 88, group_party, "Monkey Shot: Expert", 0},
    {Game::two, 83, group_party, "Monkey Shot: boss", 0},
    {Game::two, 74, group_party, "Monkey Dogfight: menu", 0}, {Game::two, 81, group_party, "Monkey Dogfight", 0},
    {Game::two, 2, group_party, "Monkey Soccer: menu", 0}, {Game::two, 3, group_party, "Monkey Soccer", 0},
    {Game::two, 45, group_party, "Monkey Baseball: menu", 0}, {Game::two, adp2 + 5, group_party, "Monkey Baseball: title", 0},
    {Game::two, adp2 + 2, group_party, "Monkey Baseball: day game", 0},
    {Game::two, adp2 + 3, group_party, "Monkey Baseball: night game", 0},
    {Game::two, 59, group_party, "Monkey Tennis: menu", 0}, {Game::two, adp2 + 14, group_party, "Monkey Tennis: title", 0},
    // by court (audio/tennis_sounds.cpp)
    {Game::two, adp2 + 11, group_party, "Monkey Tennis: court 1", 0},
    {Game::two, adp2 + 8, group_party, "Monkey Tennis: court 2", 0},
    {Game::two, adp2 + 9, group_party, "Monkey Tennis: court 3", 0},
    {Game::two, 50, group_endings, "Staff roll", 0}, {Game::two, 91, group_endings, "Ending", 0},
    {Game::two, 101, group_endings, "Ending 4", 0},
    {Game::two, 13, group_jingles, "Game over", 0}, {Game::two, 44, group_jingles, "Time over", 0},
    {Game::two, 35, group_jingles, "Race: win", 0}, {Game::two, 34, group_jingles, "Race: lose", 0},
    {Game::two, 27, group_jingles, "Fight: win", 0},
    {Game::two, 38, group_jingles, "Target: score", 0}, {Game::two, 37, group_jingles, "Target: high score", 0},
    {Game::two, 39, group_jingles, "Target: super score", 0}, {Game::two, 36, group_jingles, "Target: miss", 0},
    {Game::two, 19, group_jingles, "Billiards: going first", 0}, {Game::two, 17, group_jingles, "Billiards: foul", 0},
    {Game::two, 20, group_jingles, "Billiards: win", 0}, {Game::two, 18, group_jingles, "Billiards: lose", 0},
    {Game::two, 22, group_jingles, "Bowling: pins down", 0}, {Game::two, 21, group_jingles, "Bowling: miss", 0},
    {Game::two, 24, group_jingles, "Bowling: spare", 0}, {Game::two, 25, group_jingles, "Bowling: strike", 0},
    {Game::two, 26, group_jingles, "Bowling: turkey", 0}, {Game::two, 23, group_jingles, "Bowling: perfect", 0},
    {Game::two, 31, group_jingles, "Golf: hole in one", 0}, {Game::two, 89, group_jingles, "Golf: eagle", 0},
    {Game::two, 28, group_jingles, "Golf: birdie", 0}, {Game::two, 33, group_jingles, "Golf: par", 0},
    {Game::two, 29, group_jingles, "Golf: bogey", 0}, {Game::two, 32, group_jingles, "Golf: out of bounds", 0},
    {Game::two, 30, group_jingles, "Golf: give up", 0},
    {Game::two, 77, group_jingles, "Boat: win", 0}, {Game::two, 76, group_jingles, "Boat: retire", 0},
    {Game::two, 79, group_jingles, "Shot: clear", 0}, {Game::two, 80, group_jingles, "Shot: lose", 0},
    {Game::two, 84, group_jingles, "Dogfight: win", 0}, {Game::two, 85, group_jingles, "Dogfight: lose", 0},
    {Game::two, 86, group_jingles, "Soccer: goal", 0},
    {Game::two, 68, group_unknown, "grep", 0}, {Game::two, 87, group_unknown, "point", 0},
    {Game::two, 90, group_unknown, "sel clear", 0}, {Game::two, adp2 + 1, group_unknown, "Monkey Baseball: looret", 0},
    {Game::two, adp2 + 7, group_unknown, "Monkey Tennis: main 2", 0},
};
// clang-format on
static constexpr int song_count = static_cast<int>(std::size(songs));

static constexpr int list_rows = 6;
static constexpr float list_width = 384, list_middle = 218;
static constexpr float panel_x = 420, panel_width = 196, panel_inset = 10;
static constexpr float bar_width = 160;
static constexpr double seek_step = 10; // seconds, Left and Right
static constexpr float change_fade = 0.25f, next_fade = 1.5f;

static std::string song_words(const Song& song) {
    return song.part > 0 ? std::string(song.name) + ", part " + std::to_string(song.part) : song.name;
}

static std::string group_words(const Song& song) {
    return std::string(song.game == Game::one ? "SMB1 " : "SMB2 ") + group_names[song.group];
}

static std::string clock_words(double seconds) {
    const int whole = static_cast<int>(std::max(seconds, 0.0));
    char text[16];
    std::snprintf(text, sizeof text, "%d:%02d", whole / 60, whole % 60);
    return text;
}

// the heard song is this one
static bool heard(const MusicPlace& place, int song) {
    return song >= 0 && place.track == songs[song].track && place.game == songs[song].game;
}

// where it is in one play of it: round the part that repeats as often as it has come round
static double one_play(const MusicPlace& place) {
    if (place.once || place.seconds < place.length || place.length - place.loop_at < 1) {
        return std::min(place.seconds, place.length);
    }
    return place.loop_at + std::fmod(place.seconds - place.loop_at, place.length - place.loop_at);
}

static void play_song(Jukebox& box, Audio& audio, int song, double from, float fade) {
    box.song = std::clamp(song, 0, song_count - 1);
    box.playing = true;
    audio_music_from(audio, songs[box.song].game, songs[box.song].track, from, fade);
}

static void stop_song(Jukebox& box, Audio& audio, const MusicPlace& place) {
    box.stopped_at = heard(place, box.song) ? one_play(place) : 0;
    box.playing = false;
    audio_music(audio, place.game, no_track, change_fade);
}

// the one after, by the order
static int next_song(Jukebox& box, int from, int by) {
    if (box.order == order_shuffle && song_count > 1) {
        box.random = box.random * 1664525u + 1013904223u;
        return (std::max(from, 0) + 1 + static_cast<int>((box.random >> 8) % (song_count - 1))) % song_count;
    }
    return ((from < 0 ? 0 : from + by) % song_count + song_count) % song_count;
}

// at the end of one play: again, or the next. One that repeats crosses over as it comes round
static void follow_order(Jukebox& box, Audio& audio, const MusicPlace& place) {
    if (!box.playing || box.song < 0) {
        return;
    }
    const Song& song = songs[box.song];
    const bool ended = audio_music_ended(audio, song.game, song.track);
    const bool round = heard(place, box.song) && !place.once && place.length > 0 && place.seconds >= place.length;
    if (!ended && !round) {
        return;
    }
    if (box.order == order_repeat) {
        if (ended) {
            play_song(box, audio, box.song, 0, 0);
        }
        return; // one that repeats goes round by itself
    }
    play_song(box, audio, next_song(box, box.song, 1), 0, ended ? 0 : next_fade);
}

static void toggle_song(Jukebox& box, Audio& audio, const MusicPlace& place, int picked) {
    if (box.playing) {
        stop_song(box, audio, place);
    } else {
        play_song(box, audio, box.song >= 0 ? box.song : picked, box.song >= 0 ? box.stopped_at : 0, change_fade);
    }
}

static void seek_song(Jukebox& box, Audio& audio, const MusicPlace& place, double to) {
    if (!box.playing || !heard(place, box.song) || place.length <= 0) {
        return;
    }
    play_song(box, audio, box.song, std::clamp(to, 0.0, std::max(place.length - 1, 0.0)), 0.05f);
}

// the line along the bottom, in the seat's own buttons; on the keys the menus' own keys (screens/ui.cpp)
static std::string footer_words(const State& state, const Canvas& canvas) {
    const PadKind kind =
        canvas.prompts ? canvas.prompts->seats[static_cast<std::size_t>(canvas.seat & 3)] : PadKind::keyboard;
    const auto key = [](int code) { return "{key:" + std::to_string(code) + "}"; };
    const auto pad = [](int code) { return code >= 0 ? "{pad:" + std::to_string(code) + "}" : std::string(); };
    if (kind == PadKind::keyboard) {
        return key(SDL_SCANCODE_RETURN) + " Play  " + key(SDL_SCANCODE_F) + " Stop  " + key(SDL_SCANCODE_Q) +
               key(SDL_SCANCODE_E) + " Song  " + key(SDL_SCANCODE_LEFT) + key(SDL_SCANCODE_RIGHT) + " Seek  " +
               key(SDL_SCANCODE_R) + " Order  " + key(SDL_SCANCODE_ESCAPE) + " Back";
    }
    return "{accept} Play  " + pad(pad_button_for(state.settings, kind, bound_x)) + " Stop  {spin_left}{spin_right} Song  " +
           pad(SDL_GAMEPAD_BUTTON_DPAD_LEFT) + pad(SDL_GAMEPAD_BUTTON_DPAD_RIGHT) + " Seek  " +
           pad(pad_button_for(state.settings, kind, bound_y)) + " Order  {back} Back";
}

// game 2's look: a part grows across from nothing over 8 steps, `down` steps after the page came up (as its rows)
static void grow_part(Ui& ui, float down, float x, float y) {
    ui.canvas.squash_x = 1;
    if (!ui.canvas.look2 || ui.steps < 0) {
        return;
    }
    const float f = std::clamp(ui.steps - down, 0.0f, 8.0f);
    ui.canvas.squash_x = std::sin(f / 8 * 3.14159265f / 2);
    ui.canvas.squash_at_x = x;
    ui.canvas.squash_at_y = y;
}

// a wooden button: lit under the mouse, and in game 2's look its light comes and goes while `on`; true if clicked
static bool wood_button(Ui& ui, const std::string& words, float x, float y, float width, float height, float down,
                        bool on) {
    grow_part(ui, down, x + width / 2, y + height / 2);
    const bool under = mouse_in(ui.in, x, y, width, height);
    ui.in.hover = ui.in.hover || under;
    float light = under ? 0.22f : 0;
    if (on && ui.steps >= 0) {
        light = std::max(light, 0.25f * std::abs(std::sin(ui.steps * 0x180 * 3.14159265f / 32768)));
    }
    draw_wood(ui.canvas, x, y, width, height, ui.wood, {light, light * 0.82f, light * 0.18f, 0});
    const Colour colour = on ? (ui.canvas.look2 ? ui_picked2 : ui_bright) : ui_bright;
    draw_words_fit(ui.canvas, words, x + width / 2, y + height / 2, Align::centre, colour, 0.8f, width - 12);
    ui.canvas.squash_x = 1;
    return under && ui.in.clicked;
}

// what is playing, where it is, and the buttons
static void draw_player(State& state, Ui& ui, const MusicPlace& place, float top, float height) {
    Jukebox& box = state.pages.jukebox;
    Audio& audio = state.audio;
    Canvas& canvas = ui.canvas;
    grow_part(ui, 0, panel_x + panel_width / 2, top + height / 2);
    draw_wood(canvas, panel_x, top, panel_width, height, ui.wood);
    canvas.squash_x = 1;
    const float middle = panel_x + panel_width / 2, most = panel_width - 2 * panel_inset;
    const bool known = box.song >= 0;
    const Colour bright = canvas.look2 ? ui_picked2 : ui_bright;
    draw_words_fit(canvas, known ? group_words(songs[box.song]) : "Nothing playing", middle, top + 28, Align::centre,
                   ui_dull, 0.7f, most);
    draw_words_fit(canvas, known ? song_words(songs[box.song]) : "Pick a song", middle, top + 54, Align::centre,
                   bright, 0.9f, most);

    // the time, and a bar to take it anywhere
    const bool here = box.playing && heard(place, box.song);
    const double at = here ? one_play(place) : box.stopped_at;
    const double length = here ? place.length : 0;
    draw_words_fit(canvas, here ? clock_words(at) + " / " + clock_words(length) : box.playing ? "..." : "Stopped",
                   middle, top + 82, Align::centre, ui_bright, 0.8f, most);
    const float bar_x = middle - bar_width / 2, bar_y = top + 108;
    const float part = length > 0 ? static_cast<float>(std::clamp(at / length, 0.0, 1.0)) : 0;
    grow_part(ui, 2, middle, bar_y);
    draw_fill(canvas, bar_x - 2, bar_y - 6, bar_width + 4, 12, rgb(24, 22, 0, 0.9f));
    draw_fill(canvas, bar_x, bar_y - 4, bar_width * part, 8, rgb(236, 206, 64));
    Look knob;
    knob.x = bar_x + bar_width * part;
    knob.y = bar_y;
    knob.align = Align::centre;
    knob.scale_x = knob.scale_y = box.dragging ? 0.42f : 0.36f;
    knob.colour = ui_bright;
    draw_bitmap(canvas, bmp_how_bar_circle, knob);
    canvas.squash_x = 1;
    const bool on_bar = mouse_in(ui.in, bar_x - 8, bar_y - 14, bar_width + 16, 28);
    ui.in.hover = ui.in.hover || (on_bar && here);
    if (on_bar && ui.in.clicked && here) {
        box.dragging = true;
    }
    if (box.dragging && !ui.in.mouse_held) {
        box.dragging = false;
        seek_song(box, audio, place, std::clamp((ui.in.mouse_x - bar_x) / bar_width, 0.0f, 1.0f) * length);
    }

    // previous, play or stop, next; then the order
    const float gap = 6, width = (most - 2 * gap) / 3, y = top + 130;
    if (wood_button(ui, "Previous", panel_x + panel_inset, y, width, 34, 3, false)) {
        audio_play(audio, sound_accept);
        play_song(box, audio, next_song(box, box.song, -1), 0, change_fade);
    }
    if (wood_button(ui, box.playing ? "Stop" : "Play", panel_x + panel_inset + width + gap, y, width, 34, 4,
                    box.playing)) {
        audio_play(audio, sound_accept);
        toggle_song(box, audio, place, ui.list.cursor);
    }
    if (wood_button(ui, "Next", panel_x + panel_inset + 2 * (width + gap), y, width, 34, 5, false)) {
        audio_play(audio, sound_accept);
        play_song(box, audio, next_song(box, box.song, 1), 0, change_fade);
    }
    static constexpr const char* orders[] = {"Play through the list", "Repeat one", "Shuffle"};
    if (wood_button(ui, orders[box.order], panel_x + panel_inset, y + 44, most, 34, 6, false)) {
        audio_play(audio, sound_change);
        box.order = (box.order + 1) % 3;
    }
}

void music_page(State& state, Ui& ui, float seconds) {
    Jukebox& box = state.pages.jukebox;
    Audio& audio = state.audio;
    const UiInput& in = state.ui;
    // in a party the World goes on: its stage brings its own song
    if (state.world.screen != Screen::menu) {
        close_page(state);
        return;
    }
    const MusicPlace place = audio_music_place(audio);
    follow_order(box, audio, place);

    // the list's row of each song, the game's and group's name over each group
    struct Row {
        int song; // -1: a group's name
        std::string words;
    };
    std::vector<Row> rows;
    rows.reserve(song_count + 16);
    for (int i = 0; i < song_count; ++i) {
        if (i == 0 || songs[i].game != songs[i - 1].game || songs[i].group != songs[i - 1].group) {
            rows.push_back({-1, group_words(songs[i])});
        }
        rows.push_back({i, song_words(songs[i])});
    }
    const int cursor_song = rows[static_cast<std::size_t>(std::clamp(ui.list.cursor, 0, static_cast<int>(rows.size()) - 1))].song;

    // the buttons: L and R the songs (not the list's pages), X or F play and stop, Y or R the order, Left and Right
    // wind it on or back
    if (in.tab != 0) {
        audio_play(audio, sound_accept);
        play_song(box, audio, next_song(box, box.song >= 0 ? box.song : cursor_song - (in.tab > 0 ? 1 : -1), in.tab), 0,
                  change_fade);
    }
    if (in.x || in.key == SDL_SCANCODE_F) {
        audio_play(audio, sound_accept);
        toggle_song(box, audio, place, std::max(cursor_song, 0));
    }
    if (in.y || in.key == SDL_SCANCODE_R) {
        audio_play(audio, sound_change);
        box.order = (box.order + 1) % 3;
    }
    if ((in.left || in.right) && box.playing && heard(place, box.song)) {
        audio_play(audio, sound_change);
        seek_song(box, audio, place, one_play(place) + (in.right ? seek_step : -seek_step));
    }

    // the menus' monkeys below, dancing while a song plays
    const float sheet_height = static_cast<float>(list_rows) * 32 + 48;
    draw_menu_monkeys(state, ui.canvas, ui.top + sheet_height, seconds, box.playing, place.meter);

    ui.tabs = true;
    ui.value_arrows = false;
    ui.footer = footer_words(state, ui.canvas);
    ui_begin(ui, "Music", list_rows, list_width, list_middle);
    const int before = ui.list.cursor;
    for (const Row& row : rows) {
        if (row.song < 0) {
            ui_row(ui, row.words, false);
            continue;
        }
        const bool playing = box.playing && row.song == box.song;
        if (ui_row(ui, row.words)) {
            if (playing) {
                stop_song(box, audio, place);
            } else {
                play_song(box, audio, row.song, 0, change_fade);
            }
        }
        // the one playing: a light that beats with it, left of where the cursor's face goes
        const int down = ui.row - 1 - ui.list.first;
        if (row.song == box.song && down >= 0 && down < ui.visible) {
            Look beat;
            beat.x = ui.x + 15;
            beat.y = ui.y + (static_cast<float>(down) + 0.5f) * 32;
            beat.align = Align::centre;
            beat.scale_x = beat.scale_y = playing ? 0.26f + 0.18f * std::min(place.meter * 1.5f, 1.0f) : 0.26f;
            beat.colour = playing ? rgb(255, 220, 90) : ui_dull;
            draw_bitmap(ui.canvas, bmp_how_bar_circle, beat);
        }
    }
    draw_player(state, ui, place, ui.top, sheet_height);
    if (ui_back(ui)) {
        close_page(state);
    }
    ui_end(ui);

    // a group's name isn't a row to stand on: on past it the way the cursor went
    const int count = static_cast<int>(rows.size());
    int& cursor = ui.list.cursor;
    const int way = cursor < before ? -1 : 1;
    while (cursor >= 0 && cursor < count && rows[static_cast<std::size_t>(cursor)].song < 0) {
        cursor += way;
    }
    if (cursor < 0 || cursor >= count) {
        cursor = way < 0 ? 1 : before; // the first row is a group's name: the song under it
    }
    ui.list.first = std::clamp(ui.list.first, std::max(cursor - ui.visible + 1, 0), cursor);
    if (cursor == 1 && way < 0) {
        ui.list.first = 0; // the first group's name in sight
    }
}

bool follow_music_page(State& state) {
    const bool open = std::any_of(state.pages.open.begin(), state.pages.open.end(),
                                  [](const OpenPage& page) { return page.page == Page::music; });
    if (!open) {
        state.pages.jukebox.playing = false;
        state.pages.jukebox.dragging = false;
    }
    return open;
}

bool music_look2(const State& state) {
    const int song = state.pages.jukebox.song;
    return song >= 0 && song < song_count && songs[song].game == Game::two;
}
