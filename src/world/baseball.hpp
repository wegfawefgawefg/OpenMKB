#pragma once
// Monkey Baseball: two teams take turns at bat. The pitcher rolls in his ball from the mound, the
// batter swings, and where the ball comes to rest decides the play: a pocket in the outfield fence
// (single, double, triple or out, redrawn by the wheel every half inning), over the fence, a raised
// jump board (home runs), a fielder's catch (out), or a foul. Runners go round by themselves.
// Up to 4 a side: the batters take turns, the fielding side's first pitches and the others run a
// fielder each; the computer runs the rest, and the other side when you're alone.
// decomp2: bb_game.c, bb_judge.c, bb_ball.c, bb_batter.c, bb_fielder.c, bb_score.c, bb_cpu.c
#include "math/vec.hpp"
#include "world/inputs.hpp"

#include <array>
#include <cstdint>

struct World;
struct Ball;

#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic error "-Wpadded"
#endif

inline constexpr int baseball_fielders = 4;
inline constexpr int baseball_most_innings = 12; // extra innings stop here: a draw
inline constexpr int baseball_formations = 8;
inline constexpr int baseball_pockets = 9;
inline constexpr int baseball_ramps = 7;
inline constexpr int baseball_draws = 8;
inline constexpr std::uint8_t baseball_computer = max_players; // as a player: the computer
// World::balls: the pitched ball (the pitcher in it), the batter, the fielders
inline constexpr int baseball_wheel_fields = 10;
inline constexpr int baseball_ball = 0, baseball_batter = 1, baseball_first_fielder = 2;

enum class BaseballPhase : std::uint8_t {
    title,    // the two sides' boards over the stadium till A. decomp2: bb_intro.c bb_title_*
    wheel,    // the batting side stops the wheel: this half inning's pockets
    ready,    // the pitcher aims on the mound
    wind_up,  // the throw: the stick sets speed and drift
    pitch,    // rolling to the plate; the stick bends it, the batter swings
    hit,      // in play: the fielders slide to it
    chase,    // at rest outside every pocket: the nearest fielder runs to it
    call,     // what it came to, on screen
    change,   // three outs
    game_set,
    results,
};

// what a play came to. decomp2: bbJudge.result and the pocket calls
enum class BaseballCall : std::uint8_t { none, strike, ball, foul, out, caught, single, double_, triple, home_run,
                                         walk, strikeout, play_ball };

// Cue::value of a CueKind::baseball: low byte the BaseballCue, above it what it says
enum class BaseballCue : std::uint8_t {
    call,     // high byte: the BaseballCall
    throw_,   // the pitcher lets go
    swing,
    bat_hit,  // high byte: how hard, 0 to 99
    bounce,
    pocket,   // into a pocket
    catch_,
    wheel_stop, // high byte: the draw
    formation,
    runs,     // high byte: how many came in
    game_set, // high byte: the winning side, 2 a draw
    wheel_press, // A stops the arrow
    wheel_cheer, // high byte: 1 the wheel is down, 0 it has gone
};

// the draw's steps. decomp2: bbLotSteps (bb_lot_appear, _spin, _leave, _end), then ours: the fade
enum class BaseballLot : std::uint8_t { appear = 1, spin, leave, rail, fade };

struct BaseballRules {
    std::uint8_t innings; // 0 to 8 for 9 down to 1. decomp2: opt[5]
    std::uint8_t level;   // the computer's: (this + 2) % 5, 0 to 4. decomp2: opt[6]
    std::uint8_t mercy;   // 1: off. 10 runs ahead ends it before the last inning. decomp2: flags & 1
    std::uint8_t pad;
};

struct BaseballSide {
    std::array<std::uint8_t, 4> members; // players, in batting order
    std::array<std::int8_t, baseball_most_innings> inning_runs; // -1 not played
    std::uint8_t count;   // members; 0: the computer plays this side
    std::uint8_t batter;  // the next in the order, counted on
    std::uint8_t runs;
    std::uint8_t hits;
};

// the computer's pad: runs the original's scripts of inputs. decomp2: BbCpuPad
struct BaseballCpuPad {
    std::uint16_t timer;   // steps left of this input
    std::uint16_t buttons;
    std::uint8_t flags;    // the decomp's PAD_NEXT, PAD_RUNNING, PAD_LAST, PAD_NOW
    std::uint8_t script, next, pos;
    std::int8_t x, y;
    std::int8_t walk_x, walk_y; // script 56's one input, set as the batter walks. decomp2: bbCpuStick
};

// one of the computer's players: [0] the batter, [1] the pitcher, [2] the fielders. decomp2: BbCpu
struct BaseballCpu {
    float aim;             // where the ball should meet the bat, sideways
    float tolerance;
    std::uint32_t timer;   // steps in this step
    std::uint32_t swing_timer;
    std::int16_t step_y;   // the walk forward or back while the pitch comes
    std::uint8_t step;     // of the player it plays
    std::uint8_t state;
    std::uint8_t formation; // the one it wants
    std::uint8_t pitch;    // script
    std::uint8_t target;   // the pocket it bats at
    std::uint8_t will_swing;
    std::uint8_t looks;    // how often it has judged this pitch
    std::uint8_t following; // walking sideways after the ball
    std::uint8_t step_kind;
    std::uint8_t step_timer;
};

// a side's pad this step: the stick, buttons newly pressed and L and R held. decomp2: bbInfo.pads
struct BaseballPad {
    std::int8_t x, y;
    std::uint16_t buttons;
};

struct Baseball {
    Vec3 ball_vel;        // the pitched ball's, a step
    Vec3 curve;           // the stick's bend while it rolls
    Vec3 batter_home;     // where the batter stepped in
    Vec3 eye, look_at;    // the one camera everybody sees
    std::array<float, baseball_fielders> fielder_min, fielder_max; // how far each slides
    std::int32_t steps;   // of the phase
    std::int32_t rest_steps; // the ball has been still
    float swing_frame;    // the batter's swing motion's frame (stage/bat_swing.hpp) while swinging
    // the draw's wheel. decomp2: BbWheel, BbWheelArrow, BbLot, bbInfo.lotCamera
    float wheel_y;        // the disc's, arrow's, pictures' and monkey's height from 5 in front of the camera
    float arrow_speed;    // a step, 0x10000 a turn
    float arrow_slowing;  // the speed's fall a step once stopped
    float rail_time;      // the camera's place on its flight over the stadium, 0 to 75
    std::int16_t arrow_turn;
    std::uint8_t arrow_frame; // of its turn, 0 to 19
    std::uint8_t arrow_state; // 0 turning, 1 slowing down, 2 stopped
    std::array<std::int8_t, baseball_wheel_fields> wheel_fields; // what each field round the disc is, 0 to 9
    std::uint8_t stop_field;
    std::uint8_t wheel_draw;  // what the wheel came to; `draw` takes it as the wheel goes
    BaseballLot lot;
    std::uint8_t lot_input;   // 1: A stops the arrow, 2: A hides the result
    std::uint8_t lot_timer;
    std::uint8_t lot_com_timer;
    std::uint8_t title_out; // the title goes: A was pressed
    std::array<std::uint8_t, 3> pad;
    BaseballPhase phase;
    BaseballCall call;
    std::uint8_t inning;  // from 0
    std::uint8_t half;    // 0 the top, 1 the bottom
    std::uint8_t halves;  // played so far
    std::uint8_t first;   // the side that bats first
    std::uint8_t outs, balls, strikes;
    std::uint8_t bases;   // a bit each: first, second, third
    std::uint8_t draw;    // which pockets: the wheel's. decomp2: bb_wheel_result
    std::uint8_t formation;
    std::uint8_t batter;  // a player, or baseball_computer
    std::uint8_t pitcher; // the same
    std::array<std::uint8_t, baseball_fielders> fielder_by; // who runs each: a player, or the pitcher's stick
    std::uint8_t swinging;     // 1 the swing's first step, 2 on through it, 0 not
    std::uint8_t swung;        // this pitch
    std::uint8_t over_plate;   // the pitch touched the plate
    std::uint8_t landed;       // a hit ball has touched the ground
    std::uint8_t holder;       // the fielder that caught it, 0xFF none
    std::uint8_t pocket;       // it went into, 0xFF none
    std::uint8_t chaser;
    std::uint8_t runs_in;      // with the call
    std::uint8_t winner;       // 0, 1, 2 a draw
    std::uint8_t mercy;        // it ended early
    std::uint8_t cpu_chosen;   // the computer's fielders picked a formation this half. decomp2: bbCpuTeam
    std::uint8_t cpu_runs, cpu_last_runs; // the batting side's runs at this pitch and the last
    std::uint8_t formation_wait; // L and R are read every 11 steps. decomp2: BbFielder.timer
    std::array<BaseballSide, 2> sides;
    std::array<BaseballCpu, 3> cpus;
    std::array<BaseballCpuPad, 2> cpu_pads; // the batting side's, the fielding side's
    std::array<BaseballPad, 2> pads;        // the batting side's, the fielding side's
};

#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

// baseball.cpp
void start_baseball(World& world);
struct GameData;
void step_baseball(World& world, GameData& data);
bool baseball_is_sound(const World& world);
int baseball_innings(const World& world); // 1 to 9
int baseball_batting(const Baseball& baseball); // the side at bat
void add_baseball_cue(World& world, BaseballCue cue, int value);
// a party game's ball moved to `pos`, rolled on the ground on its way and its monkey facing `face`
void move_party_ball(Ball& ball, Vec3 pos, Vec3 face);
// what each pocket is in a draw: 1 to 3 bases, 0 out. decomp2: bb_material.c's kinds tables
int baseball_pocket_kind(int draw, int pocket);
bool baseball_ramp_up(int draw, int ramp);
Vec3 baseball_pocket_place(int pocket);
// the title's steps: its boards come in over these, wait at most title_wait, go over title_in again
inline constexpr int baseball_title_in = 32, baseball_title_wait = 400;
// whose ball a player's, or the computer's, is: a seat nobody is in for the computer
int baseball_seat(const World& world, int player);
// what the pitch came to: the count, the bases, the runs, then it's shown
void baseball_rule(World& world, BaseballCall call);
// baseball_lot.cpp: the draw. `stop` the batting side's A, `skip` anyone's
void start_lot(World& world);
void step_lot(World& world, GameData& data, bool stop, bool skip);
// the camera's place and turn, its forward -z: what the wheel hangs in front of. decomp2: bb_camera_lot_main
Mtx baseball_camera_frame(Vec3 eye, Vec3 at);
// the picture model (0 to 7, bb_obj.c's pictures) for what a field is
int baseball_wheel_picture(int field_kind, int inning);
// baseball_play.cpp: the pitch, the swing, the ball in play, the fielders and the computer
void start_pitch(World& world);
void step_pitching(World& world, GameData& data);
// the swing goes on to its end outside the pitch too
void step_bat_swing(World& world, GameData& data);
struct Stage;
void step_in_play(World& world, const Stage* stadium);
void place_fielders(World& world, bool at_once);
// baseball_cpu.cpp: each side's pad, a person's or the computer's. decomp2: bb_batter_pad_read, bb_fielder_pad_read
void read_baseball_pads(World& world);
void note_baseball_runs(World& world); // decomp2: bb_cpu_note_runs, at every pitch
bool baseball_human(int player);
bool baseball_cpu_is_sound(const Baseball& baseball);
// baseball_bat.cpp: the bat swept through the swing's last frame meets the pitch; `normal` is
// the bat's face where. decomp2: bb_bat_check_ball, bb_bat_hit
struct BatSide;
bool bat_meets_ball(const BatSide& side, Vec3 batter, float frame, Vec3 ball, float radius, Vec3& normal);
// the batter's side of the plate: 0 stands at x 1.2
int baseball_bat_side(const Baseball& baseball);
