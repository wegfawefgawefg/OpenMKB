#pragma once
// Game 1's built-in replays, under the attract loop's rankings: runs recorded on the disc (its
// recdata folder), the ball and the stage's lean of every frame, played back after READY and GO and
// then again with other cameras while the ranking tables come and go. Playback only: it fills a World
// of its own for the view to draw and never runs step_world. decomp: recplay.c,
// adv.c submode_adv_game_ready_*, submode_adv_game_play_*, submode_adv_ranking_main_func
#include "world/world.hpp"

#include <array>
#include <memory>
#include <string>
#include <vector>

struct Disc;
struct GameData;
struct Stage;
struct View;

// one recorded frame. decomp: ReplayBallFrame, ReplayWorldFrame
struct ReplayFrame {
    Vec3 pos;
    Angles rot;
    std::uint32_t flags; // the ball's
    Angle tilt_x, tilt_z;
};

// decomp: struct Replay
struct BuiltinReplay {
    Game game = Game::one;
    std::uint16_t flags = 0; // REPLAY_FLAG_*
    int stage = 0;
    int difficulty = 0;
    int world = 0;           // game 2's: the header's byte 4 as it is (a story run's world)
    int floor = 0;
    int monkey = 0;
    char player[4] = {};     // game 1's: the header's playerName, the run's initials
    float grade = 0;
    int stage_clock = 0;             // unk30: the stage's clock at the newest frame
    int clock_ahead = 0;             // unk18 - frameCount: the time left's clock at the newest frame
    int clock_at_goal = 0;           // unk1C
    int goal = -1, goal_group = -1;  // goalEntered (in the stage's whole goal list), unk20: its anim group
    std::vector<ReplayFrame> frames; // by time left: [0] is the newest
};

// what the original keeps between loops: s_replays' first seven (game 2's thirteen, the last the
// best), the files, the picks
struct ReplayShelf {
    Game game = Game::one;
    bool read = false;
    std::vector<std::string> files;          // s_builtinReplayFileNames (game 2's /replay/)
    std::vector<std::uint16_t> file_flags;   // game 2's: the name's last four hex digits
    std::vector<int> waited;                 // game 2's: each file's weight, grown while not picked
    int next_monkey = 0;                     // game 2's: s_nextCharacter
    std::array<BuiltinReplay, 13> slots;     // s_replays[0..6] (game 2's [0..12])
    int other = 0, current = 0;              // s_otherReplayIndex, s_currReplayIndex
    bool pending = false;                    // replayIndexPending
    std::uint32_t random = 1;                // rand()
};

// the slots kept: 7, game 2's 13 (REPLAY_SLOT_BEST + 1)
int replay_slots(const ReplayShelf& shelf);

// drift: camera_func_5's (and in place of 7 and 16, not ported yet); chase: camera_func_46's; fixed:
// camera_func_48's and 49's
enum class ReplayCamera : std::uint8_t { ready, follow, goal, drift, chase, fixed };

// camera 48: an eye held still in the goal's anim group, the look chasing the ball (attract_replay_eye.cpp)
struct ReplayEye {
    int group = 0;          // unk10E
    int goal = -1;          // unk110: the eye's space is moved to it and squared with the world
    Vec3 goal_pos;
    Vec3 eye;               // unk114: in that space
    Vec3 look, look_vel;    // unk12C, unk138: in that space while held
    Vec3 look_world_vel;    // lookAtVel: once let go
    Vec3 motion;            // lookAtStart: how the eye's space moved as it started
    bool held = false;      // angleXStart: the eye goes with its space
    int settle = 0;         // angleYStart: steps before its motion is compared
    int fov = 0x2AAA;       // sub28.fov, 0x10000 a turn
};

// game 2's focus blur, for the replays' camera 48. decomp2: rend_efc.c FocusCamera
struct ReplayFocus {
    int fov = 0x2AAA;
    float dist = 1, dist_delta = 0;
    float blur = 0; // pixels of 640
    bool off = true, waiting = true;
};

struct AttractReplay {
    int slot = -1;     // g_recplayInfo.u_replayIndexes[0]
    float time = 0;    // u_timeOffset: steps left of it
    int ready = 0;     // READY's steps left (from 120)
    int play = 0;      // submode_adv_game_play's timer
    int since_ready = -1, since_go = -1; // the banners'
    int hold = 0;      // modeCtrl.unk18: steps before the next replay
    bool playing = false;  // the ball follows the frames (ball state 9)
    bool level = false;    // world state 6: the stage eases flat
    bool goal = false;     // INFO_FLAG_GOAL: the first went in
    ReplayCamera camera = ReplayCamera::ready;
    int fly_steps = 0;     // the ready camera's timerCurr
    Vec3 fly_look_from, fly_look_to;
    float fly_back = 0, fly_up = 0;
    int fly_yaw_from = 0, fly_yaw_to = 0, fly_pitch_from = 0, fly_pitch_to = 0;
    int last_pick = 0;     // replayCamInfo's unk4: camera_func_44's last
    int camera_steps = 0;  // camera->timerCurr
    float chase_time = 0, chase_height = 0, chase_rate = 0; // unk60, unk64, unk80
    Vec3 chase_side;       // lookAtEnd
    ReplayEye eye;
    ReplayFocus focus;
    std::unique_ptr<World> world; // what the view draws
};

// the disc's replays into the shelf, once, and some of a random file over them.
// decomp: recplay_init, recplay_load_builtin_replays
void load_builtin_replays(ReplayShelf& shelf, const Disc& disc);
// game 2's: 4 to 7 files of /replay/ picked by how long each has waited (attract_replay2.cpp).
// decomp2: recplay.c g_something_with_bundled_replays, choose_builtin_replays, load_builtin_replays
void load_builtin_replays2(ReplayShelf& shelf, const Disc& disc);
// shared with it
int next_replay_random(ReplayShelf& shelf);
int new_replay_index(const ReplayShelf& shelf);
void best_replay_to_last(ReplayShelf& shelf);
// READY on one that reached the goal; false if there is none. decomp: submode_adv_game_ready_init_func
bool start_attract_replay(AttractReplay& replay, ReplayShelf& shelf, GameData& data);
// one step, before the view's. `ranking`: the rankings' timer, 0 before they start.
// True when the first replay is done and the rankings begin
bool step_attract_replay(AttractReplay& replay, ReplayShelf& shelf, GameData& data, View& view, int ranking);
// camera 48 of both games' replays, then its own steps (attract_replay_eye.cpp).
// decomp: camera_func_48, camera_func_49
void start_fixed_eye(AttractReplay& replay, ReplayShelf& shelf, const BuiltinReplay& recorded, const Stage& stage,
                     const World& world, PlayCamera& camera, const Ball& ball);
void follow_fixed_eye(ReplayEye& eye, const World& world, PlayCamera& camera, const Ball& ball);
// game 2's focus blur, a step. decomp2: rend_efc_focus_main
void step_replay_focus(ReplayFocus& focus, ReplayShelf& shelf, bool fixed, int fov, const PlayCamera& camera);
