#pragma once
// The command line.
#include "capture_moments.hpp"

#include <cstdint>
#include <string>
#include <vector>

struct Options {
    std::string disc1, disc2; // the disc images; "" for the ones in the settings
    int width = 1280, height = 720; // --size WxH: a window that big
    bool windowed = false;          // with --size, whatever the settings say
    int race = 0;        // --race N: straight onto a race track, 1 to 6
    int game = 1;        // --game N: which of the two --stage is from
    int stage = 0;       // --stage N: straight onto a stage; 0 the title screen
    std::string course;  // --course NAME: straight into it
    int floor = 1;       // --floor N: of the course
    int mode = 0;        // --mode original|rush|race: how the course is played
    bool target = false; // --target: straight into Monkey Target
    bool boat_autopilot = false; // --boat-autopilot: people's boats row themselves (captures)
    bool shot_unhurt = false; // --shot-unhurt: Monkey Shot's hits take no life (captures)
    int golf = 0;        // --golf N: straight onto Monkey Golf's hole N, 1 to 18
    int bowling = 0;     // --bowling: into Monkey Bowling; 2 for --bowling-challenge
    bool second = false;   // --billiards2, --bowling2, --golf2: game 2's
    int bowling_rule = 0;    // --bowling-rule N: game 2's 9 pins (1)
    int bowling_special = 0; // --bowling-special N: game 2's SPECIAL MODE at level N (1 to 3)
    int bowling_frame = 0;   // --bowling-frame N: player 1 starts at frame N
    int billiards_rule = 0; // --billiards-rule N: game 2's 0 nine-ball .. 3 eight-ball
    int billiards = 0;     // --billiards: into Monkey Billiards; 2 for --billiards-together
    int boat = 0;          // --boat N: into Monkey Boat on course N (1 to 3)
    int shot = 0;          // --shot N: into Monkey Shot on course N (1 to 3)
    bool baseball = false; // --baseball: straight into Monkey Baseball
    bool tennis = false;   // --tennis: straight into Monkey Tennis
    bool fight = false;  // --fight: straight into Monkey Fight
    int fighters = 0;    // --fighters N: the computer makes up 4, 6 or 8
    bool soccer = false;   // --soccer: straight into Monkey Soccer
    int soccer_mode = 0;   // --soccer-mode N: 0 exhibition, 1 tournament, 2 penalties
    bool dogfight = false; // --dogfight: straight into Monkey Dogfight (--fighters N too)
    bool turns = false;  // --turns: party games take turns
    int spectate = 0;    // --spectate SEAT: that seat (from 1) watches, a second in
    std::vector<Moment> moments; // --moment NAME,FRAME (capture_moments.hpp)
    int end_at = 0;      // --end-at FRAME: the party game ends then, won by player 1 (for the prize-giving)
    int kick = 0;        // --kick PLAYER: as the leader, removes that player (from 1) five seconds in
    bool host = false;   // --host yes: open a party by address only
    int port = 0;        // --port N: the host's, instead of the usual
    std::string join;    // --join ADDRESS: into one
    std::string invade;  // --invade ADDRESS: into one's game as the invader
    bool bot_invader = false; // --bot-invader yes: on every stage
    int host_bot = -1;        // --host-bot N: the first player is a bot who sees N charges in 100 coming
    std::uint32_t seed = 1;   // --seed N: of a headless world's random numbers
    int cutscene = -1;   // --cutscene N: Story's scene N (0 the opening .. 11 the last) played
    int scene = 1;       // --scene N: from its scene N
    std::string movie;   // --movie DIR: every frame a .png there, and the sound, mixed a step at a time, as sound.wav
    int frames = 0;      // --frames N: quit after N frames, one step a frame
    int fps = 0;         // --fps N: those frames as a display of N Hz would have them, steps as they fall
    std::string capture; // --capture FILE: the last of those frames as a .png
    std::string script;  // --script FILE: pads from a file instead of the devices
    std::string pad_type; // --pad-type NAME: the prompts of a pretend pad, for captures
    bool glyphs = false;  // --glyphs: every button picture, for a capture
    std::vector<int> shots; // --shots N,N: those frames too, as FILE_N.png
    int multi = 1;          // --multi N: monkeys each in Rush and Race
    bool chained = false;   // --chained yes: as a train
    int fall_out = -1;      // --fall-out original|fast|instant: the setting, for a capture
    bool cutscenes_off = false; // --cutscenes off: the Enhancements row, for a capture
    bool boards = false;    // --boards: the Leaderboards page
    std::string page;       // --page NAME: a page or party menu open, for captures
    int ui_scale = 0;       // --ui-scale N: the UI size in percent, for captures
    int hud_width = -1;     // --hud-width N: the Video page's HUD width, 0 to 100
    int aspect_43 = -1;     // --aspect 4:3 or wide
    int split_two = -1, split_three = -1; // --split-two N, --split-three N: Settings' view layouts
    int attract = -1;       // --attract N: the title starts with the attract loop's part N (1 rankings, 2 logo, 3 game 2's first)
    int name_entry2 = 0;    // --name-entry2 1: with --end-at on a game 2 course, its name entry (2: Story's)
    int roll_from = -1000;  // --roll-from N: with --end-at, the staff roll in place of the ending, from N (-90 to 2900)
    int score = 0;          // --score N: player 1's score when --end-at ends a course, for captures
    int monkey = 0;         // --monkey N: the first seat plays monkey N (1 AiAi .. 4 GonGon), for captures
    std::string watch;      // --watch FILE: a replay played
    std::string mouse;          // --mouse tilt|look: the mouse mode, the script's first stick as the mouse's
    bool mouse_capture = false; // so: the mouse counts as held
    int wheel = 0;              // --wheel N: the wheel turned N notches at frame 90
    struct MouseMove {
        int from, frames;
        float x, y;
    };
    std::vector<MouseMove> mouse_moves; // --mouse-move F,N,DX,DY: from frame F, N frames, DX DY pixels a frame
    struct Click {
        int frame;
        float x, y;
    };
    std::vector<Click> clicks; // --click F,X,Y: at frame F a left click at X, Y on the 640x480 screen
    struct FreePress {
        int frame;
        int bind; // a FreeBind, or -1 to leave
    };
    // --free-press F,WHAT: at frame F the free camera's open, up, down, fast, reset, hide, hold or leave
    std::vector<FreePress> free_presses;
    struct FreeFly {
        int from, frames;
        float forward, right, up, turn_side, turn_up;
    };
    // --free-fly F,N,FWD,RIGHT,UP,TURN,PITCH: from frame F, N frames, the free camera pushed -1 to 1 (past 1:
    // fast), turned degrees a frame (left and up positive)
    std::vector<FreeFly> free_flies;
    struct Place {
        int frame = 0;
        float x, y, z, yaw, speed;
    };
    // --place F,X,Y,Z,YAW,SPEED: at frame F, player 1's ball put at X Y Z, heading YAW degrees (0 along -z, left
    // positive), rolling SPEED units a step that way, the camera behind it (captures)
    Place place;
};

bool parse_cli(int argc, char** argv, Options& options);
