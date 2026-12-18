#pragma once
// Monkey Tennis: singles and doubles as the original, and with more players up to 4 a side on one
// court. Monkeys in balls run with the stick; A drives, B slices, X lobs, pressed early: the swing
// comes by itself as the ball arrives, and the stick aims it. Points, games, sets, deuce and
// advantage, an optional tie-break. The computer fills the sides.
// decomp2: tn_seq.c, tn_match.c, tn_ball.c, tn_act.c, tn_cpu.c, tn_camera.c
#include "math/vec.hpp"
#include "world/inputs.hpp"

#include <array>
#include <cstdint>

struct World;
struct GameData;
struct TennisWalk;

#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic error "-Wpadded"
#endif

inline constexpr int tennis_most = 8; // on court, 4 a side; World::balls 0 to 7
inline constexpr int tennis_side_most = 4;
inline constexpr int tennis_most_sets = 5;
inline constexpr std::uint8_t tennis_computer = max_players;

enum class TennisPhase : std::uint8_t {
    tour,       // the opening walk round the court, the song over it (decomp2: TN_SEQ_INTRO)
    tour_end,   // A cut it short: to black, in again above the court (decomp2: TN_SEQ_INTRO_END)
    intro,      // the camera down from above, PLAY (decomp2: TN_SEQ_MATCH_START)
    serve,      // the server walks the baseline, tosses and hits
    rally,
    point_over, // what it came to
    game_over,  // GAME, SET
    change_ends,
    results,
    leave, // the music stopped, black over 60, then the prize-giving (decomp2: tn_seq_result steps 2-3)
};

// where the camera is. decomp2: TN_CAMERA_*
enum class TennisCamera : std::uint8_t {
    play,     // above the near baseline, after the play
    above,    // straight down on the court
    start,    // from above to play's, over 60
    walk,     // the tour: beside the monkeys walking on
    net,      // the tour: along the net
    free,     // the tour: rising from the net view, the sequence moves it
    to_start, // the tour's end: keyed from where it is to above, over 40
    still,
};

// what a point came to, or what is announced. decomp2: TN_SEQ_* and the HUD kinds
enum class TennisCall : std::uint8_t { none, play, fault, double_fault, out, net, point, service_ace, return_ace,
                                       game, set, match, change_ends, tie_break };

// Cue::value of a CueKind::tennis: low byte the TennisCue, above it what it says
enum class TennisCue : std::uint8_t {
    call,    // high byte: the TennisCall
    hit,     // high byte: the shot, 1 drive, 2 slice, 3 lob, 4 smash, 5 serve
    bounce,
    net,
    toss,
};

// the shots. decomp2: the stroke flags 0x80, 0x100, 0x200, 0x4000, 0x20/0x40
enum TennisShot : std::uint8_t { shot_none, shot_drive, shot_slice, shot_lob, shot_smash, shot_serve };

struct TennisRules {
    std::uint8_t doubles;   // with 3 or fewer: 2 a side, the computer filling. decomp2: tennisSettings[0]
    std::uint8_t court;     // 0 to 2: mdl_map_c, _g, _h. decomp2: tennisSettings[2]
    std::uint8_t games;     // (this + 2) % 5 + 2 games a set, 4 by default. decomp2: tennisSettings[3]
    std::uint8_t sets;      // best of 1, 3, 5 by (this + 1) % 3, 3 by default. decomp2: tennisSettings[4]
    std::uint8_t tie_break; // decomp2: tennisSettings[10]
    std::uint8_t level;     // the computer's: (this + 2) % 5, 0 to 4
    std::uint8_t pad[2];
};

struct TennisPlayer {
    Vec3 aim;      // where the stick is taking the shot, eased toward it
    Vec3 cpu_goal; // the computer's: where it runs to meet the ball
    Vec3 goal;     // the tour: where it walks to (decomp2: TnPlayer.goal)
    std::uint8_t in;
    std::uint8_t team;
    std::uint8_t player;    // who plays it, or tennis_computer
    std::uint8_t shot;      // a TennisShot waiting for the ball, shot_none none
    std::uint8_t power;     // pressed early: the stronger stroke. decomp2: flag 0x10000
    std::uint8_t wait;      // steps the shot has waited
    std::uint8_t cpu_for;   // which stroke the plan is for, strokes + 1
    std::uint8_t swing;     // steps since it swung, 0 none
    std::uint8_t intro;     // the tour's walk: 0 none, 1-2 a metre from the net, 3 to goal (decomp2: act_intro)
    std::uint8_t pose;      // a TennisPose
    std::uint8_t pad[2];
};

// how the tour poses a monkey. decomp2: TN_ACT_INTRO_WALK (0x1A), TN_ACT_INTRO_STAND
enum TennisPose : std::uint8_t { pose_play, pose_walk_on, pose_stand };

struct Tennis {
    Vec3 ball_dir;          // across the court, unit
    Vec3 eye, look_at, up;
    Vec3 from_eye, from_look_at, from_up; // to_start's first keys (decomp2: tn_camera_set_move)
    float fov, from_fov;    // the camera's, degrees up the screen
    float walk_x;           // the walk camera's eye, behind the target (decomp2: walkX)
    float walk_time;        // along the walk-on path, 120 to 710 (decomp2: unk224)
    std::int32_t timer;     // the sequence's, carried on into the next (decomp2: match.timer)
    std::int32_t camera_timer;
    float ball_speed;       // along ball_dir, a step
    float ball_vy;
    float drag, gravity;
    float follow;           // the camera's, 0 to 1 after a cut
    std::int32_t steps;     // of the phase
    TennisPhase phase;
    TennisCall call;
    TennisCamera camera;
    std::uint8_t seq_step;  // decomp2: match.step
    std::uint8_t walk_side; // the walk camera's: 0 the near end's monkeys, 1 the far end's
    std::uint8_t fades;     // counts the screen fades started (main.cpp starts each)
    std::uint8_t fade_out;  // the last one was out (A can't cut the tour short)
    std::uint8_t fade_steps;
    std::uint8_t pad2[2];
    std::uint8_t bounces;   // since the last hit
    std::uint8_t strokes;   // this point, the serve not counted
    std::uint8_t hitter;    // the court player who hit it last
    std::uint8_t hit_team;
    std::uint8_t serving;   // the serve is in flight
    std::uint8_t serves;    // this point, 2 is the second serve
    std::uint8_t server;    // a court player
    std::uint8_t serve_side; // 0 right court, 1 left
    std::uint8_t toss;      // steps since the toss, 0 none
    std::uint8_t toss_shot; // shot_drive fast (A), shot_slice slow (B)
    std::uint8_t hit_at;    // the toss step it goes at, 0 not pressed
    std::uint8_t dead;      // the point is decided
    std::uint8_t slice;     // the ball in flight is a slice
    std::uint8_t ends_swapped;
    std::uint8_t serving_team;
    std::uint8_t tie_breaking;
    std::uint8_t winner;    // the point's, then the match's
    std::uint8_t games_played;
    std::uint8_t points_played; // this game
    std::uint8_t sets_played;
    std::array<std::uint8_t, 2> points, games, sets;
    std::array<std::uint8_t, 2> next_server; // each side's, counted on
    std::array<std::uint8_t, 2> team_count;
    std::array<std::array<std::uint8_t, 2>, tennis_most_sets> set_games;
    std::array<std::array<std::uint8_t, 4>, 2> stats; // return aces, service aces, smashes, double faults
    std::uint8_t count;     // on court
    std::uint8_t pad;
    std::array<TennisPlayer, tennis_most> players;
};

#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

// tennis.cpp: the match, the score, who serves
void start_tennis(World& world);
void step_tennis(World& world, GameData& data);
bool tennis_is_sound(const World& world);
int tennis_games_a_set(const World& world);
int tennis_sets_to_win(const World& world);
float tennis_half_width(const World& world);
int tennis_end(const Tennis& tennis, int team); // 0 near the camera (+x), 1 far
void add_tennis_cue(World& world, TennisCue cue, int value);
// the point is over: `team` won it, with `call` shown
void tennis_point(World& world, int team, TennisCall call);
bool tennis_anyone_pressed(const World& world);
void step_tennis_play_camera(World& world);
// tennis_tour.cpp: the opening tour, its cameras and the match's start. decomp2: tn_seq.c, tn_camera.c
void start_tennis_tour(World& world);
void step_tennis_tour(World& world, const TennisWalk& walk);
void step_tennis_tour_end(World& world);
void step_tennis_match_start(World& world);
// the walking monkeys, after the camera as the original (decomp2: act_intro)
void step_tennis_intro_players(World& world);
void step_tennis_camera(World& world);
// tennis_play.cpp: running, serving, strokes, the ball, the computer
void place_for_point(World& world);
void step_serve(World& world);
void step_rally(World& world);
void step_tennis_players(World& world);
