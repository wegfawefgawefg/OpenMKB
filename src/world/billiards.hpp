#pragma once
// Monkey Billiards: 9-ball on one table. Taking turns, one or two players each a side, or two teams
// of up to four; alone, against the computer. Or all at once: everyone has a cue ball of their own,
// everyone aims together, and the shots go off together. decomp: mini_billiards*.c
#include "math/vec.hpp"
#include "stage/stage.hpp"
#include "world/inputs.hpp"

#include <array>
#include <cstdint>

struct GameData;
struct World;

#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic error "-Wpadded"
#endif

inline constexpr int billiards_stage = 0xB4;
inline constexpr int billiards_stage2 = 0xA0; // game 2's table
inline constexpr int numbered_balls = 9;  // game 1's, and game 2's nine-ball
inline constexpr int most_numbered = 15; // game 2's rotation and eight-ball
// the cue ball, 1 to 15, then a cue ball for each other shooter when all shoot at once
inline constexpr int table_balls = 1 + most_numbered + max_players;
inline constexpr int max_shooters = max_players + 1; // the last is the computer
inline constexpr int computer = max_players;
inline constexpr int most_events = 96; // contacts in one physics frame. decomp: bilEvents
inline constexpr int stroke_steps = 35; // the cue goes back and forward
inline constexpr int together_aim_steps = 60 * 30; // then whoever has aimed shoots

// half a ball in from the rails. decomp: bil_roll_balls, bil_start_turn
inline constexpr float rail_x = 21.181581f;
inline constexpr float rail_z = 10.05942f;
inline constexpr float head_string_x = -11.1209f;

// decomp: struct BilBall
struct TableBall {
    Vec3 pos;
    Vec3 prev_pos;
    Vec3 vel; // a physics frame
    float used_time; // of this frame, 0 to 1
    Quat orient;
    Quat spin; // a frame's turn; none is w 1
    std::int8_t state; // 1 on the table, 0 off, below 0 falling in a pocket (counts up to 0)
    std::uint8_t keep_spin; // the shot's: not eased toward rolling until it touches something
    std::uint8_t pocketed;  // this shot
    std::int8_t last_hit;   // TableHit, -1 none
    std::int8_t last_other;
    std::int8_t touched_by; // the last ball that hit it, -1 none
    std::uint8_t credit;    // all at once: whose shot moved it, shooter + 1
    std::uint8_t pad;
};

// decomp: BIL_HIT_*
enum class TableHit : std::uint8_t { cushion, corner, corner_back, ball, pocket };

struct TableEvent {
    TableHit kind;
    std::int8_t ball;
    std::int8_t other; // cushion, ball or pocket
    std::int8_t touched_by; // the ball's, as it fell
    float time;
    float impact;
    Vec3 pos;       // the ball's where they touched
    Vec3 other_pos; // the other ball's
};

struct TableEvents {
    std::array<TableEvent, most_events> list;
    int count = 0;
};

enum class PoolPhase : std::uint8_t {
    aim,       // the shooters place, aim and shoot
    roll,      // the balls roll
    shot_end,  // a moment to see
    foul,
    rack_won,  // the 9 went down
    rack_end,  // the racks so far
    results,
    lag,        // game 2: both sides' gauges before the first break. decomp2: bilState 9
    lag_shot,   // the strokes. decomp2: 10
    lag_roll,   // decomp2: 11
    lag_result, // who breaks, or lag again. decomp2: 12
    replay,     // game 2: the shot that won the rack again. decomp2: 24
    ladder_intro, // game 2's computer ladder: the next match's players side by side. decomp2: 8
};

// decomp: bilState 12..18
enum class CueState : std::uint8_t {
    waiting,
    place, // ball in hand: behind the head string for the break, anywhere after a foul
    aim,   // behind the cue ball
    top,   // looking down on the table
    power, // the gauge swings; spin
    stroke,
    ready, // all at once: shot, waiting for the others
    call,  // game 2's eight-ball: the pocket for the 8. decomp2: bil_call_pocket
};

struct Shooter {
    float power;      // the gauge, 0 to 1.0222
    float power_step;
    float spin_x, spin_y; // where the tip meets the ball
    float view_dist;
    Angle aim;        // where the cue ball goes
    Angle view_yaw;   // behind the ball, held while view_ofs isn't 0
    std::uint16_t steps; // of the state
    std::uint16_t dpad_steps;
    CueState state;
    CueState before_power; // aim or top
    std::uint8_t in;
    std::uint8_t team;       // 0 or 1
    std::uint8_t power_shot; // the strong curve; Y
    std::uint8_t a_held, y_held;
    std::uint8_t shot;       // all at once: went this time
    std::uint8_t cpu_ready;  // the computer's plan is made
    std::uint8_t cpu_power_shot;
    Angle view_ofs; // the C stick turned it round the ball
    float cpu_power;
    Angle cpu_aim;
    std::int16_t cpu_steps;
    Vec3 cpu_spot; // where it wants its cue ball
    // counted for the results
    std::int16_t points; // all at once: balls in
    std::int16_t racks;  // 9s down
    std::int16_t pocketed;
    std::int16_t fouls;
    std::int16_t shots;
    std::int16_t tricks;
};

// Cue::value of a CueKind::billiards: low byte the BilliardsCue, above it what it says
inline constexpr int pocket_called = 0x40; // a pocket cue's: a clean pot the announcer calls (no trick)
inline constexpr int shot_powered = 4;     // a shot cue's: a power shot
enum class BilliardsCue : std::uint8_t {
    start,
    turn,      // whose: high byte the shooter
    gauge,     // the power gauge comes up
    back,      // out of it
    power_shot,
    top_view,
    shot,      // high byte: 0 soft, 1 middle, 2 hard, with shot_powered; the monkey's grunt with it
    ball_hit,  // high byte: how hard, 0 to 99
    cushion,   // the same
    pocket,    // high byte: which ball, with pocket_called
    nine,      // the 9 went down legally
    trick,     // high byte: 1 combination, 2 cannon, 4 kiss
    foul,      // high byte: 1 the cue ball went down
    scratch,   // a cue ball went down
    rack_won,  // high byte: the team or shooter
    rack_end,
    results,
    call,      // game 2's eight-ball: the pocket is called
    call_move, // another pocket
    lag_won,   // the lag is decided: shooter the winner
    lag_tie,   // the lag is a tie
    ladder_round, // the computer ladder's next match is called: high byte its round, 1 to 4
    count
};

// game 2's rule sets. decomp2: bilRule
// The menu's ladder is the computer ladder: eight-ball, Japan nine-ball, nine-ball, rotation in turn
enum class PoolRule : std::uint8_t { nine, japan_nine, rotation, eight, ladder, count };

struct BilliardsRules {
    std::uint8_t racks;    // to play: 1 + 2 * this. decomp: bilMatchLength
    std::uint8_t level;    // the computer's, 0 to 4. decomp: bilCpuLevel
    std::uint8_t together; // all shoot at once
    PoolRule rule;         // game 2's
};

struct Billiards {
    std::array<TableBall, table_balls> balls;
    std::array<Shooter, max_shooters> shooters;
    std::int32_t steps; // of the phase
    PoolPhase phase;
    std::uint8_t together; // how this shot is played: World's rule, taken at a shot's start
    std::uint8_t up;       // who shoots, taking turns
    std::uint8_t target;   // the ball to hit first. decomp: bilTargetBall
    std::uint8_t first_hit; // decomp: bilFirstHit
    std::uint8_t balls_down; // this shot
    std::uint8_t tricks;  // this shot's: 1 combination, 2 cannon, 4 kiss
    std::uint8_t breaking; // the shot is the break
    std::uint8_t foul_ball_in_hand; // the next shooter places the cue ball anywhere
    std::uint8_t rack_winner; // team, or shooter all at once
    std::uint8_t match_over;
    std::uint8_t turn_changed; // this rack. decomp: bilTurnChanges
    std::uint16_t shot_count;  // this rack
    std::uint16_t racks_played;
    std::array<std::uint8_t, 2> team_racks;
    std::array<std::uint8_t, 2> team_next; // whose go it is next in each team
    std::uint8_t up_team;
    Game game; // whose table and rules
    std::uint8_t numbered; // balls in the rack: 9, or 15
    PoolRule rule;         // of this match; game 1 plays nine-ball
    Vec3 roll_eye; // where the camera watches a shot from
    // game 2's rule sets
    std::array<std::int16_t, 2> team_points; // Japan nine-ball and rotation
    std::int16_t shot_points;  // this shot's
    std::uint8_t solids_team;  // eight-ball: the side on 1-7, 2 while groups are open
    std::uint8_t eight_early;  // eight-ball: the 8 went down before the side's group
    std::int8_t called_pocket; // eight-ball: where the 8 has to go, -1 none. decomp2: bil_5F
    std::uint8_t call_steps;   // the stick held on the called pocket. decomp2: bil_F600
    std::uint8_t ladder;       // the computer ladder's round, 1 to 4; 0 off. decomp2: bilRound
    std::uint8_t cue_kept;     // Japan nine-ball: the rack starts with the cue ball where it lay
    // game 2's replay of the shot that won the rack. decomp2: bilReplay*
    std::uint8_t replay_view;  // 0 the whole shot, 1 from the foot end, 2 from the pocket; replay_done, replay_waiting
    std::uint8_t replay_key;   // rotation: the ball whose points ended the rack, 0 not yet. decomp2: bil_2D
    std::int16_t replay_frame; // steps into the shot
    std::int16_t replay_end;   // the last step kept: the key ball just gone down
    std::int16_t roll_frames;  // the shot's steps so far
    std::array<TableBall, most_numbered + 1> shot_start; // the balls as the shot left the cue
    std::array<TableBall, most_numbered + 1> shot_end;   // and as they stopped
};

#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

// billiards.cpp: the game
void start_billiards(World& world);
void step_billiards(World& world, GameData& data);
bool billiards_is_sound(const Billiards& billiards);
void add_billiards_cue(World& world, BilliardsCue cue, int shooter, int value = 0);
int cue_ball_of(const Billiards& billiards, int shooter); // the table ball
bool is_shooting(const Billiards& billiards, int shooter);
// whom this player watches: the shooter, or themselves all at once
int watched_shooter(const World& world, int player);
int billiards_racks_to_win(const World& world);
// best first: teams taking turns, everyone all at once; how many
int billiards_standings(const World& world, std::array<int, max_shooters>& order);

// billiards_physics.cpp. decomp: bil_physics_step
void table_step(std::array<TableBall, table_balls>& balls, TableEvents& events);
bool table_still(const std::array<TableBall, table_balls>& balls, bool& falling);
Quat no_spin();
// the cue ball's start for a shot at `power` 0 to 1.0222 with spin. decomp: bil_aim
void shoot_cue_ball(TableBall& ball, Angle aim, float power, bool power_shot, float spin_x,
                    float spin_y);
// the guide line: up to two places the cue ball turns, running the shot ahead
int guide_points(const std::array<TableBall, table_balls>& balls, int cue, Angle aim,
                 std::array<Vec3, 2>& points);
// decomp: bilPockets
struct Pocket {
    Vec3 pos;
    float radius;
    float dir_x, dir_z;
};
extern const std::array<Pocket, 6> pockets;
double segment_distance(double x0, double z0, double x1, double z1, double px, double pz);
// game 2: balls pushed out of cushions or off the table put back on it. decomp2: fn_6_11EB0
void keep_on_table(std::array<TableBall, table_balls>& balls, int count);

// billiards_rules2.cpp: game 2's rule sets. decomp2: bil_update, bil_shot_end, bil_rack_over
int key_ball(const Billiards& billiards); // its going down ends the rack: 9, 8, or 15
bool legal_first_hit(const Billiards& billiards); // the first ball the cue ball met
int rule_target(const Billiards& billiards, int team); // the ball to aim at
void rack_balls2(World& world); // the 15-ball triangle
void count_pocket2(World& world, int ball, Vec3 pos); // a numbered ball went down, taking turns
// after a shot taking turns: -1 for nine-ball (game 1's rules), else 0 the turn passes, 1 the side
// keeps the table, 2 a foul, 3 the shooter's side won the rack, 4 the other side did
int end_shot2(World& world);
bool rack_over2(const World& world); // rotation: a side is past 60
bool sides_each(const Billiards& billiards); // Japan nine-ball taking turns: everyone their own side
bool may_call_pocket(const Billiards& billiards); // eight-ball: A calls the 8's pocket first
void start_call(World& world, int shooter); // the pocket most in line with the shot
void step_call(World& world, int shooter, const PadInput& pad, unsigned pressed);
// the CPU ladder: the next round, or false when it's over. decomp2: bil_rack_end
bool next_ladder_round(World& world);
void start_japan(Billiards& billiards); // Japan nine-ball taking turns: 20 points each

// billiards_lag.cpp: game 2's lag for the first break. decomp2: bil_setup_lag, bil_lag
bool lag_first(const Billiards& billiards); // the match starts with a lag
bool in_lag(const Billiards& billiards);
inline constexpr std::uint8_t replay_done = 3;    // rack_won after the replay
inline constexpr std::uint8_t replay_waiting = 4; // shot_end before it
int replay_ball(const Billiards& billiards);      // the ball the replay follows
void start_ladder_intro(World& world);
void step_ladder_intro(World& world, bool a);
int intro_shooter(const Billiards& billiards, int ball); // who is in the ball at the ladder's intro, or -1
int lag_shooter(const Billiards& billiards, int side); // -1 none
int lag_winner(const Billiards& billiards);           // the side, -1 a tie
void start_lag(World& world);
void step_lag(World& world);

// billiards_replay.cpp: game 2's replay. decomp2: mini_billiards_5.c
bool replays_shot(const Billiards& billiards);
void keep_shot_start(Billiards& billiards);
void count_shot_frame(Billiards& billiards);
void start_replay(World& world);
bool step_replay(World& world); // true when it's over

// billiards_turns.cpp: who shoots
void follow_billiards_party(World& world);
void rack_balls(World& world);
void start_shot(World& world); // everyone who shoots this time
void after_shot(World& world);  // rules, then whose go
// a player's pad or the computer's: `pressed` were up a step ago
void step_shooter(World& world, int shooter, const PadInput& pad, unsigned pressed);

// billiards_cpu.cpp. decomp: mini_billiards_7.c
void plan_computer_shot(World& world, int shooter);
// fills its pad for this step
PadInput computer_pad(World& world, int shooter);

// billiards_camera.cpp
void step_billiards_camera(World& world, int player);
