#pragma once
#include "screens/attract_howto.hpp"
#include "screens/attract_demo.hpp"
#include "screens/ape_show2.hpp"
#include "screens/attract_demo2.hpp"
#include "screens/attract_logo.hpp"
#include "screens/attract_replay.hpp"
#include "screens/howto.hpp"
#include "screens/pause_menu.hpp"
#include "screens/ranking_screen.hpp"
#include "screens/ranking_screen2.hpp"
#include "screens/replay_banner.hpp"
// A player's own pages, on their own screen over whatever the party is doing: the title, the pause
// menu, the party, the monkey, the settings. The last one opened is on top and the only one drawn.
#include "screens/ui.hpp"
#include "view/monkey.hpp"

#include <array>
#include <string>
#include <vector>

struct State;

enum class Page {
    title,
    pause,
    overview, // the pause menu's View stage: no page, the camera round the stage
    party,
    rooms,   // the parties anyone can join
    joining, // on the way into one
    text,    // typing something
    monkey,
    game_options, // the leader's, for what is being played
    settings,
    boards, // the scoreboards
    stages,      // All stages: the courses and Story's worlds of a game
    stage_list,  // a course's or world's stages
    stage_board, // a stage: play it, its runs here and online
    video,
    camera,
    views, // friends' views and split screens
    sound,
    controls,
    stick,
    pad_buttons,
    keys,
    enhancements,
    message, // something happened
    quit,
    members, // who is in the party: pick one
    member,  // what to do about them: watch them in a corner, remove them
    theatre, // any scene of either game, watched alone (page_theatre.cpp)
    music,   // both games' songs to listen to, this machine's own (page_music.cpp)
    howto,   // game 2's how-to pages (page_howto.cpp)
};

enum class TextFor { name, code, address };

struct OpenPage {
    Page page;
    UiList list;
    float shown_at = -100;  // Pages::seconds when it came up, opened or back from one above it
    bool from_left = false; // back from one above it: game 1's pages come in from the other side
    float leaving_at = -1;  // game 2's look: back was pressed, Pages::seconds; it goes 15 steps later
};

// the title's letters coming in
struct TitleLetter {
    float pos = 0, vel = 0; // from where it rests
    float last_pos = 0;     // a step before: drawn between
    bool landed = false;
};
inline constexpr int title_letters = 16;
// the attract loop's parts, in game 1's order after the title. decomp: adv.c's sub modes
// replay: READY, GO and the first built-in replay, which plays on under the rankings
// howto: the tutorial stage played for you (attract_howto.cpp)
// movie: game 2's, a third of its story's first chapter through the cutscene player
// demo2: game 2's opening demo, "I really love bananas!" (attract_demo2.cpp)
enum class AttractPart : std::uint8_t { none, replay, logo, first_logo2, howto, ranking, demo, movie, demo2 };
// the attract loop after the title has stood, and the boot's logo. decomp: adv.c
struct TitleAttract {
    AttractPart part = AttractPart::none;
    bool skipped = false; // Start's banner is coming down: no more tables (titleSkipTimer)
    AvLogo logo, last_logo; // submode_adv_logo_*
    FirstLogo2 first_logo2; // game 2's at boot
    TextureId splash2 = no_texture; // its SEGA picture, kept
    AttractHowto howto;   // attract_howto.cpp
    AttractDemo demo;     // game 1's opening demo, after the rankings (attract_demo.cpp)
    AttractDemo2 demo2;   // game 2's, at boot and after every third movie (attract_demo2.cpp)
    DemoCast2 cast2;      // what it draws with, kept
    SpeechPhase press = SpeechPhase::none; // the PRESS START box (text box 0)
    int press_steps = 0;
    AttractReplay replay; // under the rankings (attract_replay.cpp)
    ReplayShelf shelf;    // the replays kept between loops
    ReplayShelf shelf2;   // game 2's
    int timer = 0; // the rankings': modeCtrl.submodeTimer, from 2520
    RankingScreen ranking, last;
    RankingScreen2 ranking2, last2; // game 2's
    ReplayBanner banner;          // over the replays under the rankings
    float logo_x = 8, last_logo_x = 8; // show_rank_title_logo, pushed off by the bars (game 2's from 16)
    int logo_turn = 0, last_logo_turn = 0;
    bool logo_gone = false; // once the bar is right across
    // game 2's movie: which third plays next (kept between loops), its steps, its fade out begun.
    // decomp2: adv.c movieIndex (3: the demo comes instead), adv_movie_main
    int movie_index = 0;
    bool two = false; // game 2's loop: its how-to, replays, rankings, the AV logo, then its movie or demo
    int movie_steps = 0;
    bool movie_ending = false;
    int movie_leaving = -1; // Start: steps left of its fade out, -1 not
};

struct Title {
    bool started = false;
    TitleLetter letters[title_letters]; // of game_name
    float steps = 0;        // of time not stepped yet
    float landed = 0;       // 0 to 1: the logos under it come up
    float last_landed = 0;
    bool choosing = false;  // Start was pressed
    bool leaving = false;   // Game Start: fading to black, then the menus
    float press_steps = 0;  // PRESS START's colour wave
    int idle = 0;           // steps on the title: at 1200 the attract loop (title_attract.cpp)
    int skip = -1;          // steps left of Start's banner over the attract loop, -1 none
    TitleAttract attract;
};

// Page::music's player
inline constexpr int order_list = 0, order_repeat = 1, order_shuffle = 2;
struct Jukebox {
    int song = -1;         // in the page's list, the one playing or last played; -1 none yet
    bool playing = false;  // asked for, not stopped
    double stopped_at = 0; // where Stop left it, seconds: Play goes on from there
    int order = order_list;
    std::uint32_t random = 0x2545F491u; // shuffle's
    bool dragging = false; // the mouse has the bar
};

struct Pages {
    PauseMotion pause;
    HowTo howto; // its pages, when Page::howto is up
    std::vector<OpenPage> open;
    std::vector<OpenPage> closed; // the mouse's forward button opens them again, the last first
    Title title;
    bool title_soon = false; // B on the first menu: the title once the screen is black
    AttractPart attract_soon = AttractPart::none; // the boot's: the title starts with it
    float seconds = 0; // all the time there has been, for what moves
    // Page::text
    TextFor text_for = TextFor::name;
    std::string text;
    int letter = 0; // of the keyboard
    // Page::message
    std::string message;
    // Page::pad_buttons, keys: waiting for the new one
    bool rebinding = false;
    int just_bound = 0; // a key or pad button just taken, still held: it isn't a press here yet
    // Page::monkey
    int seat = 0;
    MonkeyView preview;
    float preview_steps = 0;
    std::array<MonkeyView, 4> row; // the four standing below the sheet, game 1's character select
    std::array<int, 4> row_cheer{}; // steps left of one's cheer, just picked
    float row_walk = 0, row_steps = 0;
    std::array<ShowApe2, 4> apes2; // game 2's four, in front of its camera 1. decomp2: menu_apes
    std::array<int, 4> jingles{};  // steps left of each one's jingles. decomp2: unk20 of the menu screen
    // Page::rooms
    float asked_at = -100;
    // the party's news along the bottom
    std::string news, news_seen;
    float news_seconds = 0;
    int leader_seen = -1;
    // Page::video
    float ui_scale = 1;
    // Page::member: whom
    int member = 0;
    Jukebox jukebox; // Page::music
};

void open_page(State& state, Page page);
void close_page(State& state);
// back from a page of rows: game 2's look waits 15 steps while they fade, else as close_page
void back_page(State& state);
// another in the top one's place: a tab
void switch_page(State& state, Page page);
// the page closed last, again, as it was left
bool reopen_page(State& state);
bool page_up(const State& state, Page page); // on top
void show_message(State& state, const std::string& message);
void start_typing(State& state, TextFor what, const std::string& text);
// the top page: draws it and does what it says. Every frame
void run_pages(State& state, Canvas& canvas, float seconds);

// who came, who left, who leads, who everyone waits for: a line along the bottom, over everything
void draw_party_news(State& state, Canvas& canvas, float seconds);

// one page each; they are called by run_pages
void title_page(State& state, Canvas& canvas, float seconds);
void party_page(State& state, Ui& ui);
void rooms_page(State& state, Ui& ui);
void joining_page(State& state, Ui& ui);
void game_options_page(State& state, Ui& ui); // page_options.cpp
void text_page(State& state, Ui& ui);
void monkey_page(State& state, Ui& ui, float seconds);
void settings_page(State& state, Ui& ui);
void boards_page(State& state, Ui& ui); // page_boards.cpp
// the All stages pages: the courses and worlds, a course's stages, a stage's board (page_stages.cpp)
void stages_page(State& state, Ui& ui);
void stage_list_page(State& state, Ui& ui);
void stage_board_page(State& state, Ui& ui);
// every frame: the pages come back after a stage played from them
void follow_stage_play(State& state);
void video_page(State& state, Ui& ui);
void camera_page(State& state, Ui& ui);
void views_page(State& state, Ui& ui);
void sound_page(State& state, Ui& ui);
void controls_page(State& state, Ui& ui);
void stick_page(State& state, Ui& ui);
void bindings_page(State& state, Ui& ui, bool pad);
void enhancements_page(State& state, Ui& ui);
void members_page(State& state, Ui& ui); // pages_members.cpp
// page_overview.cpp: View stage. run_overview steps its camera every frame, before the frame is built;
// overview_part is how far that is past its last step
void run_overview(State& state, float seconds);
float overview_part(const State& state);
void overview_page(State& state, Ui& ui);
void member_page(State& state, Ui& ui);
// page_theatre.cpp: the list; a game 2 scene playing from it (true while one is, with its lines drawn);
// back to the list once the World has played game 1's
void theatre_page(State& state, Ui& ui);
// page_music.cpp: the list and the player; true while the page is up, when the menus leave the music to it
void music_page(State& state, Ui& ui, float seconds);
bool follow_music_page(State& state);
// its look is the game's of the song playing, or last played: game 1's till one is
bool music_look2(const State& state);
// page_monkey.cpp: the menus' four monkeys in a row under a sheet, as the Monkey page has them (game 2's over its
// backdrop, game 1's over game 1's); dancing, and
// bobbing with how loud the music is (0-1)
void draw_menu_monkeys(State& state, Canvas& canvas, float sheet_bottom, float seconds, bool dance, float loud);
// game 2's how-to pages for a game type (howto.hpp): from the party game list, or the pause menu
void open_howto_page(State& state, int game_type, bool from_menu);
// the game type the pause menu's How to play shows, -1 for none
int howto_game_type(const State& state);
void howto_page(State& state, Ui& ui, float seconds);
bool run_theatre_scene(State& state, Canvas& canvas);
void follow_theatre(State& state);

// our game's name, as the title spells it in the discs' bubble letters: A-Z, 0-9 and spaces (a
// space starts a new row), up to title_letters
inline constexpr const char* game_name = "OPEN MKB";

