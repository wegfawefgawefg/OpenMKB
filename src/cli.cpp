#include "cli.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string_view>

#include "build_info.hpp"

static void print_help() {
    std::puts("openmkb [options]\n"
              "  --version                   the version, day and commit of this build\n"
              "  --disc1 FILE --disc2 FILE   the disc images\n"
              "  --size WxH                  the window (1280x720)\n"
              "  --game N                    which game the stage is from, 1 or 2 (1)\n"
              "  --stage N                   straight onto a stage\n"
              "  --race N, --race2 N         straight onto a Monkey Race track, game 1's or 2's\n"
              "  --host yes                  open a party, joined by address\n"
              "  --join ADDRESS              into a party\n"
              "  --port N                    the host's port (39200)\n"
              "  --invade ADDRESS            into a party's game as the invader\n"
              "  --bot-invader yes           a bot invader on every stage, soon after it starts\n"
              "  --host-bot N                this machine's first player is a bot who sees N charges in 100\n"
              "  --seed N                    the world's random numbers start here\n"
              "  --movie DIR                 every frame a .png in DIR, and sound.wav mixed step by step\n"
              "  --target, --target2         straight into Monkey Target, game 1's or 2's\n"
              "  --boat-autopilot yes        Monkey Boat's people row themselves, for captures\n"
              "  --shot-unhurt yes           Monkey Shot's hits take no life, for captures\n"
              "  --golf N                    straight onto Monkey Golf's hole N, 1 to 18\n"
              "  --bowling                   straight into Monkey Bowling\n"
              "  --bowling-challenge         straight into its ten patterns\n"
              "  --billiards                 straight into Monkey Billiards\n"
              "  --billiards-together        everyone shooting at once\n"
              "  --boat N                    straight into Monkey Boat on course N (1 to 3)\n"
              "  --shot N                    straight into Monkey Shot on course N (1 to 3)\n"
              "  --baseball, --tennis        straight into Monkey Baseball or Monkey Tennis\n"
              "                              (--tennis --fighters 4: doubles)\n"
              "  --fight, --fight2           straight into Monkey Fight, game 1's or 2's\n"
              "  --fighters N                with the computer making up N (4, 6 or 8)\n"
              "  --dogfight                  straight into Monkey Dogfight\n"
              "  --soccer                    straight into Monkey Soccer\n"
              "  --soccer-mode N             0 a match, 1 the tournament, 2 penalties\n"
              "  --turns                     party games take turns\n"
              "  --spectate SEAT             that seat watches, a second in\n"
              "  --kick PLAYER               as the leader, removes that player five seconds in\n"
              "  --place F,X,Y,Z,YAW,SPEED   at frame F, player 1's ball put at X Y Z heading YAW degrees (0: -z, left\n"
              "                              positive), rolling SPEED a step, the camera behind it\n"
              "  --course NAME               beginner, advanced, expert, NAME-extra, master\n"
              "  --floor N                   the course's floor to start on\n"
              "  --mode NAME                 original, rush or race; survival for Dogfight\n"
              "  --frames N                  quit after N frames, one step a frame\n"
              "  --fps N                     frames as a display of N Hz has them (and the frame meter)\n"
              "  --attract N                 the title starts with the attract loop's part N: 1 replay and rankings, 2 game 1's\n"
              "                              logo, 3 game 2's first logo, 4 game 1's how-to (headless runs skip the boot\n"
              "                              without it), 5 game 1's opening demo, 6-8 game 2's movie, its first, second\n"
              "                              or third part, 9 game 2's opening demo, 10 game 2's how-to,\n"
              "                              11 game 2's replay and rankings\n"
              "  --capture FILE              save the last of those frames as a .png\n"
              "  --shots N,N or N-N          and these frames as FILE_N.png\n"
              "  --multi N --chained yes     multi ball: N monkeys each, as a train\n"
              "  --fall-out NAME             original, fast or instant: the setting\n"
              "  --cutscenes off             the Enhancements row Cutscenes Off\n"
              "  --mouse tilt|look           the mouse mode; --script's first stick is the mouse's\n"
              "  --wheel N                   the mouse wheel turned N notches at frame 90\n"
              "  --mouse-move F,N,DX,DY      with --mouse look: from frame F, N frames, the mouse moved DX DY a frame\n"
              "  --click F,X,Y               at frame F, a left click at X, Y on the 640x480 screen (menus)\n"
              "  --free-press F,WHAT         at frame F the free camera's open|up|down|fast|reset|hide|hold|leave\n"
              "  --free-fly F,N,FW,RT,UP,TURN,PITCH  from frame F for N frames: fly the free camera (past 1: fast;\n"
              "                              turns in degrees a frame, left and up positive)\n"
              "  --script FILE               pads from a file instead of the devices\n"
              "  --pad-type NAME             prompts as on keys, xbox, ps4, ps5, switch, gamecube, deck\n"
              "  --boards                    open the Leaderboards\n"
              "  --split-two N, --split-three N  the Video page's Two views (0-1) and Three views (0-3)\n"
              "  --page NAME                 open a page (monkey, video, pause...) or menu (first, main...)\n"
              "  --ui-scale N                the UI size in percent, 50 to 200\n"
              "  --hud-width N               the HUD width in percent, 0 to 100\n"
              "  --aspect 4:3|wide           the picture in the 4:3 box with bars, or the whole window\n"
              "  --end-at FRAME              the party game ends then, player 1 winning; a game 1 course goes\n"
              "                              to its ending then\n"
              "  --moment NAME,FRAME         a party game pushed to a moment then: hole1-9,\n"
              "                              tenth, knock, last-round, land, fight-end, finish (capture_moments.cpp)\n"
              "  --roll-from N               with --end-at, the staff roll in place of the ending, from N (game 2: -90\n"
              "                              its intro, else its scroll N)\n"
              "  --watch FILE                play a replay (.rpl)");
}

bool parse_cli(int argc, char** argv, Options& options) {
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg = argv[i];
        if (arg == "--help" || arg == "-h") {
            print_help();
            return false;
        }
        if (arg == "--version") {
            std::puts(build_label().c_str());
            return false;
        }
        if (arg == "--soccer-mode" && i + 1 < argc) {
            options.soccer = true;
            options.soccer_mode = std::clamp(std::atoi(argv[++i]), 0, 2);
            continue;
        }
        if (arg == "--soccer") {
            options.soccer = true;
            continue;
        }
        if (arg == "--dogfight") {
            options.dogfight = true;
            continue;
        }
        if (arg == "--fight" || arg == "--fight2") {
            options.fight = true;
            options.game = arg == "--fight2" ? 2 : options.game;
            continue;
        }
        if (arg == "--glyphs") {
            options.glyphs = true;
            continue;
        }
        if (arg == "--boards") {
            options.boards = true;
            continue;
        }
        if (arg == "--target" || arg == "--target2") {
            options.target = true;
            options.game = arg == "--target2" ? 2 : options.game;
            continue;
        }
        if (arg == "--bowling" || arg == "--bowling-challenge" || arg == "--bowling2") {
            options.bowling = arg == "--bowling-challenge" ? 2 : 1;
            options.second = options.second || arg == "--bowling2";
            continue;
        }
        if (arg == "--billiards" || arg == "--billiards-together" || arg == "--billiards2") {
            options.billiards = arg == "--billiards-together" ? 2 : 1;
            options.second = options.second || arg == "--billiards2";
            continue;
        }
        if (arg == "--baseball" || arg == "--tennis") {
            (arg == "--baseball" ? options.baseball : options.tennis) = true;
            continue;
        }
        if (arg == "--turns") {
            options.turns = true;
            continue;
        }
        if (i + 1 >= argc) {
            std::fprintf(stderr, "%s needs a value\n", argv[i]);
            return false;
        }
        const char* value = argv[++i];
        if (arg == "--disc1") {
            options.disc1 = value;
        } else if (arg == "--disc2") {
            options.disc2 = value;
        } else if (arg == "--size") {
            std::sscanf(value, "%dx%d", &options.width, &options.height);
            options.windowed = true;
        } else if (arg == "--page") {
            options.page = value;
        } else if (arg == "--split-two") {
            options.split_two = std::clamp(std::atoi(value), 0, 1);
        } else if (arg == "--split-three") {
            options.split_three = std::clamp(std::atoi(value), 0, 3);
        } else if (arg == "--ui-scale") {
            options.ui_scale = std::atoi(value);
        } else if (arg == "--hud-width") {
            options.hud_width = std::clamp(std::atoi(value), 0, 100);
        } else if (arg == "--aspect") {
            options.aspect_43 = std::string(value) == "4:3" ? 1 : 0;
        } else if (arg == "--name-entry2") {
            options.name_entry2 = std::clamp(std::atoi(value), 0, 2);
        } else if (arg == "--roll-from") {
            options.roll_from = std::clamp(std::atoi(value), -90, 4000);
        } else if (arg == "--score") {
            options.score = std::max(std::atoi(value), 0);
        } else if (arg == "--monkey") {
            options.monkey = std::clamp(std::atoi(value), 1, 4);
        } else if (arg == "--game") {
            options.game = std::atoi(value);
        } else if (arg == "--stage") {
            options.stage = std::atoi(value);
        } else if (arg == "--spectate") {
            options.spectate = std::clamp(std::atoi(value), 1, 4);
        } else if (arg == "--place") {
            Options::Place& place = options.place;
            if (std::sscanf(value, "%d,%f,%f,%f,%f,%f", &place.frame, &place.x, &place.y, &place.z, &place.yaw,
                            &place.speed) != 6) {
                std::fprintf(stderr, "--place wants F,X,Y,Z,YAW,SPEED\n");
                return false;
            }
        } else if (arg == "--kick") {
            options.kick = std::clamp(std::atoi(value), 1, 8);
        } else if (arg == "--moment") {
            Moment moment;
            if (!parse_moment(value, moment)) {
                std::fprintf(stderr, "--moment wants NAME,FRAME\n");
                return false;
            }
            options.moments.push_back(moment);
        } else if (arg == "--end-at") {
            options.end_at = std::max(std::atoi(value), 1);
        } else if (arg == "--fighters") {
            options.fighters = std::atoi(value);
        } else if (arg == "--race" || arg == "--race2") {
            options.race = std::atoi(value);
            options.game = arg == "--race2" ? 2 : options.game;
        } else if (arg == "--shot") {
            options.shot = std::clamp(std::atoi(value), 1, 3);
        } else if (arg == "--boat-autopilot") {
            options.boat_autopilot = std::string_view(value) == "yes";
        } else if (arg == "--shot-unhurt") {
            options.shot_unhurt = std::string_view(value) == "yes";
        } else if (arg == "--boat") {
            options.boat = std::clamp(std::atoi(value), 1, 3);
        } else if (arg == "--bowling-rule") {
            options.bowling_rule = std::clamp(std::atoi(value), 0, 2);
        } else if (arg == "--bowling-special") {
            options.bowling_special = std::clamp(std::atoi(value), 0, 4);
        } else if (arg == "--bowling-frame") {
            options.bowling_frame = std::clamp(std::atoi(value), 1, 10);
        } else if (arg == "--billiards-rule") {
            options.billiards_rule = std::clamp(std::atoi(value), 0, 4);
        } else if (arg == "--golf" || arg == "--golf2") {
            options.golf = std::clamp(std::atoi(value), 1, 18);
            options.second = options.second || arg == "--golf2";
        } else if (arg == "--host") {
            options.host = true;
        } else if (arg == "--join") {
            options.join = value;
        } else if (arg == "--port") {
            options.port = std::atoi(value);
        } else if (arg == "--invade") {
            options.invade = value;
        } else if (arg == "--bot-invader") {
            options.bot_invader = std::string_view(value) == "yes";
        } else if (arg == "--host-bot") {
            options.host_bot = std::atoi(value);
        } else if (arg == "--seed") {
            options.seed = static_cast<std::uint32_t>(std::strtoul(value, nullptr, 10));
        } else if (arg == "--cutscene") {
            options.cutscene = std::clamp(std::atoi(value), 0, 30); // author.c's table (course2.hpp)
        } else if (arg == "--scene") {
            options.scene = std::max(std::atoi(value), 1);
        } else if (arg == "--movie") {
            options.movie = value;
        } else if (arg == "--course") {
            options.course = value;
        } else if (arg == "--floor") {
            options.floor = std::clamp(std::atoi(value), 1, 50);
        } else if (arg == "--mode") {
            const std::string_view mode = value;
            options.mode = mode == "rush" ? 1 : mode == "race" ? 2 : mode == "survival" ? 3 : 0;
        } else if (arg == "--frames") {
            options.frames = std::atoi(value);
        } else if (arg == "--attract") {
            options.attract = std::clamp(std::atoi(value), 0, 11);
        } else if (arg == "--fps") {
            options.fps = std::clamp(std::atoi(value), 1, 1000);
        } else if (arg == "--capture") {
            options.capture = value;
        } else if (arg == "--script") {
            options.script = value;
        } else if (arg == "--pad-type") {
            options.pad_type = value;
        } else if (arg == "--watch") {
            options.watch = value;
        } else if (arg == "--multi") {
            options.multi = std::clamp(std::atoi(value), 1, 12);
        } else if (arg == "--chained") {
            options.chained = std::string_view(value) == "yes";
        } else if (arg == "--mouse") {
            options.mouse = value;
            options.mouse_capture = true;
        } else if (arg == "--wheel") {
            options.wheel = std::atoi(value);
        } else if (arg == "--click") {
            Options::Click click{};
            if (std::sscanf(value, "%d,%f,%f", &click.frame, &click.x, &click.y) != 3) {
                std::fprintf(stderr, "--click wants F,X,Y\n");
                return false;
            }
            options.clicks.push_back(click);
        } else if (arg == "--free-press") {
            static const char* const names[] = {"open", "up", "down", "fast", "reset", "hide", "hold"};
            Options::FreePress press{};
            char what[16] = {};
            if (std::sscanf(value, "%d,%15s", &press.frame, what) != 2) {
                std::fprintf(stderr, "--free-press wants F,WHAT\n");
                return false;
            }
            press.bind = -1;
            for (int i = 0; i < 7; ++i) {
                press.bind = std::string_view(what) == names[i] ? i : press.bind;
            }
            options.free_presses.push_back(press);
        } else if (arg == "--free-fly") {
            Options::FreeFly fly{};
            if (std::sscanf(value, "%d,%d,%f,%f,%f,%f,%f", &fly.from, &fly.frames, &fly.forward, &fly.right, &fly.up,
                            &fly.turn_side, &fly.turn_up) != 7) {
                std::fprintf(stderr, "--free-fly wants F,N,FWD,RIGHT,UP,TURN,PITCH\n");
                return false;
            }
            options.free_flies.push_back(fly);
        } else if (arg == "--mouse-move") {
            Options::MouseMove move{};
            if (std::sscanf(value, "%d,%d,%f,%f", &move.from, &move.frames, &move.x, &move.y) != 4) {
                std::fprintf(stderr, "--mouse-move wants F,N,DX,DY\n");
                return false;
            }
            options.mouse_moves.push_back(move);
        } else if (arg == "--cutscenes") {
            options.cutscenes_off = std::string_view(value) == "off";
        } else if (arg == "--fall-out") {
            const std::string_view fall = value;
            options.fall_out = fall == "original" ? 0 : fall == "instant" ? 2 : 1;
        } else if (arg == "--shots") {
            // N,N or a run of them, N-N
            for (const char* at = value; *at != 0;) {
                char* end = nullptr;
                const int first = static_cast<int>(std::strtol(at, &end, 10));
                const int last = *end == '-' ? static_cast<int>(std::strtol(end + 1, &end, 10)) : first;
                for (int shot = first; shot <= last; ++shot) {
                    options.shots.push_back(shot);
                }
                at = *end == ',' ? end + 1 : end;
                if (*end != ',' && *end != 0) {
                    break;
                }
            }
        } else {
            std::fprintf(stderr, "unknown option %s\n", argv[i - 1]);
            return false;
        }
    }
    return true;
}
