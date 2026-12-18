#pragma once
// Everything the game is doing right now.
#include "audio/audio.hpp"
#include "audio/bowling_sounds.hpp"
#include "audio/billiards_sounds.hpp"
#include "audio/target_sounds.hpp"
#include "audio/golf_sounds.hpp"
#include "audio/party2_sounds.hpp"
#include "audio/invade_sounds.hpp"
#include "cli.hpp"
#include "frame_pace.hpp"
#include "input/devices.hpp"
#include "input/party_bot.hpp"
#include "input/script_input.hpp"
#include "net/session.hpp"
#include "replays.hpp"
#include "render/renderer.hpp"
#include "screens/menus.hpp"
#include "screens/pages.hpp"
#include "screens/rush_hud.hpp"
#include "screens/race_menu.hpp"
#include "screens/stage_hud.hpp"
#include "screens/stage_preview.hpp"
#include "screens/story_board.hpp"
#include "screens/fade.hpp"
#include "screens/now_loading.hpp"
#include "view/cutscene.hpp"
#include "view/rumble.hpp"

#include <cstdio>
#include "screens/theme.hpp"
#include "screens/bowling_hud.hpp"
#include "screens/cursor.hpp"
#include "screens/fight_hud.hpp"
#include "screens/baseball_hud.hpp"
#include "screens/tennis_hud.hpp"
#include "screens/mouse_gauge.hpp"
#include "screens/target_hud.hpp"
#include "records.hpp"
#include "screens/party_ranking1_screen.hpp"
#include "story_save.hpp"
#include "settings.hpp"
#include "stage/game_data.hpp"
#include "view/view.hpp"
#include "watch.hpp"
#include "world/world.hpp"

inline constexpr double step_seconds = 1.0 / 60.0;
// more backlog than this in one frame is dropped, never played as slow motion
inline constexpr int max_steps_per_frame = 8;

// this machine going to invade someone (invade.cpp)
struct Invading {
    bool on = false;
    bool asking = false;  // the room list for a game to invade
    bool arrived = false; // in the world as the invader
    std::uint64_t joined_ms = 0; // in the party since, waiting to be let in
};

struct State {
    Options options;
    Audio audio;
    Settings settings;
    GameData data;
    World world;
    World seen;    // the world as the view and sound get it: its cues are the ones not played yet
    Inputs inputs; // the pads of this machine, by seat
    InputDevices devices;
    Script script; // --script's lines, when there is one
    PartyBot party_bot; // --host-bot's play in Golf, Target and Billiards

    // the party
    Session session;
    RoomBrowser browser;
    std::array<std::vector<Command>, net_max_seats> commands; // by seat, to go with the next steps
    Records records; // the party games' records kept here
    Ranking1Shown ranking1_shown; // game 1's party ranking's table on show
    StorySave story_save; // Story's progress kept here (story_save.cpp)
    std::array<int, net_max_seats> join_waits = {};           // steps till a seat asks again
    std::array<bool, net_max_seats> joining = {};             // a join sent: the party settles its ball colour
    Invading invading;
    Watch watch; // following others, and friends' views in the corners

    // the screen
    View view;
    Renderer renderer;
    Pictures pictures;
    std::array<StageHud, net_max_seats> huds; // by seat
    std::array<RushHud, net_max_seats> rush_huds;
    RushShow rush_show;
    FightHud fight_hud;
    TennisHud tennis_hud;
    BaseballHud baseball_hud;
    TargetSounds target_sounds;
    GolfSounds golf_sounds;
    BowlingSounds bowling_sounds;
    InvadeSounds invade_sounds;
    BilliardsSounds billiards_sounds;
    Party2Sounds party2_sounds; // game 2's own party games
    int fall_replay_sound = -1; // play_fall_replay_sounds
    Rumble rumble;
    std::vector<RumbleAsk> rumble_asks;
    std::FILE* rumble_log = nullptr; // OPENMKB_RUMBLE_LOG: a capture writes the asks here, never to a pad
    Frame frame;
    UiInput ui;
    MouseCursor cursor;
    Pages pages;
    MouseShow mouse_show;
    MenuMotion menu_motion;
    Backdrop backdrop; // the menus'
    RaceTrackPictures race_pictures;
    StoryBoard story_board; // game 2's Story's stages, in 3D
    StagePreview stage_preview; // All stages' stage under the cursor
    Cutscene cutscene;      // Story's scenes, played here
    int theatre_scene = -1; // the theatre's game 2 scene playing (page_theatre.cpp), a StoryScene
    int theatre_wait = 0;   // the theatre asked the World for game 1's: 1 asked, 2 playing; then the page again
    NowLoading now_loading; // game 2's NOW LOADING over Story's scene fades
    ScreenFade fade;        // the whole window to a colour and back
    Replays replays;

    SDL_Window* window = nullptr;
    bool running = true;
    std::uint16_t menu_keys = 0; // Return and Esc as buttons, for the next step
    bool retry_soon = false; // the pause menu's Retry: a quick retry on the next step
    bool script_held = false; // the last frame had a step to run and ran none: --script waits too
    bool let_go = false;     // a page closed: the buttons down now count again once they are up
    bool music_paused = false;   // the music at half for the pause menu
    int pause_music_left = 0;    // frames of its 10-frame slide left (pause_menu.c g_fade_track_volume(50, 10))
    std::array<std::uint16_t, net_max_seats> let_go_held{}; // those buttons, by seat; the sticks count
    bool focused = true;     // the window has the keyboard
    bool fullscreen = false; // borderless
    int pixel_width = 0, pixel_height = 0; // the window's, read every frame
    double accumulator = 0; // wall time not stepped yet, seconds
    FramePace pace;
    int frames = 0;         // drawn
    std::vector<std::int16_t> movie_sound; // --movie's, stereo, mixed a step at a time
};

// main.cpp
void set_fullscreen(State& state, bool fullscreen);
// settings.cpp: what the renderer and the mixer go by
void settings_apply(State& state);
