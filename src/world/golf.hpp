#pragma once
// Monkey Golf: everyone putts on the same hole, all at once or one after the other (World::turns).
// A player's ball is the one of their number in World::balls. decomp: mini_golf.c
#include "math/vec.hpp"
#include "stage/stage.hpp"
#include "world/inputs.hpp"

#include <array>
#include <cstdint>

struct Ball;
struct GameData;
struct Stage;
struct World;

#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic error "-Wpadded"
#endif

inline constexpr int golf_holes = 18;
inline constexpr int golf_par = 3;       // of every hole
inline constexpr int most_strokes = 9;   // then they give up,
inline constexpr int give_up_score = 10; // for this
inline constexpr int golf_fly_over_steps = 450;
inline constexpr int golf_ready_steps = 180; // the turn's start; A cuts it short
inline constexpr int golf_out_steps = 180;
inline constexpr int golf_clubs = 4;
inline constexpr float cup_radius = 0.8f; // a ball that stops this near is in
inline constexpr float ball_gravity2 = 0.01088888f; // game 2's. decomp2: golf_ball_func

// the stages of the holes, in order. decomp: holeStages
inline constexpr std::array<std::uint16_t, golf_holes> golf_stages = {
    0xA7, 0xB1, 0xA4, 0xA2, 0xA5, 0xA3, 0xAC, 0xA8, 0xAF,
    0xA9, 0xB2, 0xAD, 0xB0, 0xAA, 0xA6, 0xAB, 0xAE, 0xA1,
};
// game 2's: its stages 0xA1 to 0xB2 in order. decomp2: holeStages
inline int golf_stage(Game game, int hole) {
    return game == Game::two ? 0xA1 + hole : golf_stages[hole];
}

enum class GolfPhase : std::uint8_t {
    fly_over, // the hole is shown
    play,
    card,    // the hole's scores
    results, // after the last
    under_par, // game 2 alone over 9 holes or match play: hole 18's scene. decomp2: golf states 0x20000, 0x40000
    leaving,   // to white, then the menu
};
inline constexpr int golf_scene_steps = 60; // the white fade, then the scene on hole 18

enum class GolferState : std::uint8_t {
    waiting, // for their turn
    ready,   // START: the turn begins
    aim,
    look,    // round the hole
    wind_up, // the club goes back
    power,   // the gauge runs
    swing,
    roll,
    stopped, // a moment to see where
    out,     // of bounds
    holed,
    gave_up,
    done, // with this hole
};

// where a golfer's camera is. decomp: GOLF_CAM_*
enum class GolfCamera : std::uint8_t { behind, flight, drift, beside, cup, front, still };

// Cue::value of a CueKind::golf
enum class GolfCue : std::uint16_t {
    start,   // of the game
    hole,    // a hole's first turn
    turn,    // somebody's
    club,
    look,
    look_back,
    gauge,   // starts
    back,    // from the gauge
    hit,     // the club meets the ball: Golfer::shot tells how hard
    shout,
    roll,    // it hardly rolls
    at_cup,
    out,
    out_call,
    out_crowd,
    out_tune,
    close, // it stopped by the cup, or further away than it was
    past,
    good,
    holed, // the strokes tell how it went
    holed_voice,
    holed_crowd,
    holed_tune,
    knock, // two balls
    fly_off, // a holed ball goes up and away
    press,   // game 2's gauge: a press
    full,    // a full or perfect press
    nice,    // a perfect shot's flight: its cheer and banner
    match_won, // match play: the hole decided it
    card,
    results,
    count
};

struct Golfer {
    Vec3 lay;          // where the last stroke was played from: an out ball goes back to it
    Vec3 eye;          // of a camera that stands, or which side of the cup it looks from
    float power;       // the gauge, 0 to 1
    float shot;        // how hard it was hit
    float last_speed;
    float rolled;      // since the camera stood
    float look_height; // of the ground looked at
    float start_dist;  // to the cup, where it was hit from
    // game 2's
    float set_power;   // the gauge's first press, 0 before it. decomp2: golfBssD4
    float error;       // the second press: 0 straight, to +-0.2. decomp2: shotError
    float curve_x;     // the stick while the gauge ran: hook or slice. decomp2: aimX
    float curve_y;     // and high or low. decomp2: aimY
    std::uint16_t state_steps;
    std::uint16_t still_steps; // it has hardly moved
    std::uint16_t run_steps;   // it has rolled
    std::uint16_t camera_steps;
    Angle yaw;      // the aim
    Angle look_yaw; // before looking round
    std::array<std::uint8_t, golf_holes> strokes; // 0 for a hole not played
    GolferState state;
    GolfCamera camera;
    std::uint8_t in;      // plays this hole
    std::uint8_t club;    // 0 to 3
    std::uint8_t knocked; // it rolls because another ball hit it
    std::uint8_t near_cup; // has been, this stroke
    std::uint8_t re_teed;  // went out from the tee: plays it again from there
    std::uint8_t lie;      // game 2's: 0 fairway, 1 rough, 2 bunker, 3 green
    std::uint8_t nice;     // game 2's: a perfect full shot, this stroke
    std::uint8_t side;     // game 2's flight camera: which side of the ball it stands
};

struct Golf {
    Vec3 cup;
    Vec3 middle; // of the hole: free looking stays near it
    float radius;
    std::int32_t steps; // of the phase
    GolfPhase phase;
    std::uint8_t hole;       // 0 to 17
    std::uint8_t first_hole; // of the round
    std::uint8_t last_hole;
    std::uint8_t up;     // whose turn it is, or was last
    std::uint8_t turn_a; // how far the green's two turning parts are turned, of 64
    std::uint8_t turn_b;
    std::uint8_t skipped; // A cut the fly-over short
    Game game;            // whose holes and rules
    std::uint8_t match;   // game 2's match play: two players, hole by hole
    std::uint8_t match_over; // the hole it was decided on, or 0xFF
    std::uint8_t scene;      // the under-par scene is up
    // game 1's hole-in-one replay: its pass (1 one view, 2 four), 0 when none. decomp: replayStep
    std::uint8_t replay;
    std::uint8_t replayer;     // whose shot it is
    std::uint8_t replay_blend; // the four views come in and go out over 60. decomp: replayBlend
    std::uint8_t pad;
    std::int32_t wind_angle; // game 2's: where it blows to. decomp2: golf_wind_angle
    float wind_speed;        // in metres a second. decomp2: golf_wind_velocity
    std::array<std::uint8_t, max_players> holes_won; // match play's
    std::array<Golfer, max_players> golfers;
    Vec3 replay_way; // which way the replay's cup view looks from. decomp: cupViewDir
};

#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

// the hole's map, top right: where it is on the 640x480 screen (the view draws the hole into it,
// the HUD its frame and marks)
inline constexpr float golf_map_left = 500;
inline constexpr float golf_map_height = 138;
inline constexpr float golf_map_half_height = golf_map_height / 2;
inline constexpr float golf_map_scale = 60; // screen pixels for golf_map_reach
// how far from the hole's middle 60 pixels of the map reach
inline float golf_map_reach(const Golf& golf) {
    return 10 + golf.radius / 2;
}

// from anywhere: the next step starts the first hole. `holes`: 0 all, 1 the first nine, 2 the last
void start_golf(World& world, int holes);
void step_golf(World& world, GameData& data);

// whom this player watches: themselves while they play, else somebody who does
int watched_golfer(const World& world, int player);
float cup_distance(const World& world, int player);
// how much higher the cup is than the ball
float cup_height(const World& world, int player);
bool golfer_busy(const Golfer& golfer); // swinging, or the ball isn't lying yet
bool golfer_active(const Golfer& golfer); // it's their go, ball lying
// all they needed over these holes, a hole not played counting par
int golf_total(const Golf& golf, const Golfer& golfer, int first, int last);
// best first; how many are in it
int golf_standings(const World& world, std::array<int, max_players>& order);
// a club's furthest: decomp clubPower
float club_power(int club);
// game 2's: decomp2 holePar; game 1's are all 3
int hole_par(const Golf& golf, int hole);
int club_count(const Golf& golf); // game 1's four, game 2's fifteen

// golf2.cpp: game 2's clubs and shots. decomp2: golf2_mode.c, mini_golf_3.c
inline constexpr int golf_clubs2 = 15;
int caddie_club(const World& world, const Stage& stage, int player); // decomp2: golf_pick_club
float shot_speed2(const Golfer& golfer); // at full gauge times the power
void launch_ball2(World& world, const Stage& stage, int player);
// after the stage's collision: air drag, the curve and the wind, or the lie's friction.
// decomp2: golf_ball_kinematics
void move_ball2(World& world, const Stage& stage, int player, bool on_ground);
int lie_of(const World& world, const Stage& stage, Vec3 at); // 0 fairway, 1 rough, 2 bunker, 3 green
const char* club_name2(int club);
float accuracy2(int club, int lie); // how far off the second press may be and still go straight
bool putter2(int club);
// the gauge with its two presses: true once the swing starts. decomp2: golf_main GOLF_STATE_GAUGE
bool step_gauge2(World& world, int player, bool for_them);
void new_wind2(World& world); // decomp2: golf_load_hole_stage
// the full-power shot's path off the ground as aimed, every 4th step, till it lands. decomp2:
// golf_preview_shot, golf_trace_path
inline constexpr int golf_path_points = 64;
int trace_shot2(const World& world, const Stage& stage, int player, std::array<Vec3, golf_path_points>& path);
// match play's tally after a hole; true when the match is decided. decomp2: golf_main 0x800
bool tally_match2(World& world);
// game 2's distances: yards, feet on the green. decomp2: golf_get_hud_distance, golf_get_hud_height
float hud_distance2(const World& world, int player, bool& feet);
float hud_height2(const World& world, int player, bool feet);

void go_to(Golfer& golfer, GolferState state);
int swing_steps(const Golfer& golfer); // from the swing's start to the club meeting the ball
// a holed ball's float over the cup before it flies off. decomp: golf_ball_holed's wait
inline int holed_fly_at(int strokes) {
    return strokes == 1 ? 540 : 240;
}
void add_golf_cue(World& world, GolfCue cue, int player);
void face(Ball& ball, Angle yaw); // the monkey

// golf_turns.cpp: who goes when
void follow_golf_party(World& world, const Stage& stage);
void start_golfers(World& world, const Stage& stage); // on a new hole
void next_golfer(World& world); // after somebody's stroke, with World::turns
bool hole_is_over(const World& world);

// golf_ball.cpp
void turn_greens(World& world, const Stage& stage);
void lay_ball(World& world, const Stage& stage, int player, Vec3 pos);
void hit_ball(World& world, int player);
// true if it touches ground flat enough to stop on
bool roll_golf_ball(World& world, const Stage& stage, int player);
// after rolling it: true once it has come to rest
bool stop_golf_ball(World& world, const Stage& stage, int player, bool flat);
void float_golf_ball(World& world, int player); // over the cup
void fly_golf_ball(World& world, int player, int steps); // up and away, `steps` into it
void knock_golf_balls(World& world);

// golf_camera.cpp
void step_golf_camera(World& world, const Stage& stage, int player);
void step_replay_cameras(World& world, const Stage& stage); // the replay's other three views

// golf_replay.cpp: game 1's hole-in-one replay, played wherever everyone watches the one golfer: alone or
// taking turns (all at once nobody waits, so there is none)
bool golf_replays(const World& world);
void start_golf_replay(World& world, int player);
void step_golf_replay(World& world, const Stage& stage, int player);
bool golf_replay_hides(const World& world, int ball); // the others' balls are put away while it plays
// where a replay view goes in its golfer's screen (x, y, width, height, of 1); 0 the golfer's own camera
std::array<float, 4> golf_replay_rect(const Golf& golf, int view);
