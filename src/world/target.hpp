#pragma once
// Monkey Target: everyone rolls down the ramp, at once or taking turns, opens their ball, flies and
// lands on the same targets. A player's ball is the one of their number in World::balls.
#include "math/vec.hpp"
#include "world/inputs.hpp"

#include <array>
#include <cstdint>

struct GameData;
enum class Game : std::uint8_t;
struct Stage;
struct World;

#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic error "-Wpadded"
#endif

inline constexpr int target_stages = 3;       // one a round, in turn
inline constexpr int first_target_stage = 151;
inline constexpr int first_target_stage2 = 155; // decomp2: pilot2StageIds
inline constexpr int max_target_items = 160;
inline constexpr int wheel_slots = 10;
inline constexpr float full_spread = 20;      // of the wings; 0 is shut

enum class TargetPhase : std::uint8_t {
    start,   // the round's number
    wheel,   // the roulette
    prize,   // what it gave is shown
    turn,    // the round's later heats start here: who goes now
    ask,     // USE ITEM?
    ready,   // READY
    play,    // from GO till everyone who goes is down
    over,    // the points are added up
    results, // after the last round
};

enum class FlierState : std::uint8_t {
    ramp,    // rolling, or falling off it
    fly,     // wings open
    crash,   // came down with them open, or hit a bomb: can't steer any more
    drop,    // wings shut, in the air
    roll,    // has touched down
    landed,  // and stopped; a ball knocked rolls again
    missed,  // stopped after a crash
};

// what a banana brings, one after the other
enum class TargetPower : std::uint8_t { none, no_wind, grip, twice, stop, thrice, count };

enum class WheelState : std::uint8_t { spin, slow, stopped, result, leave };
enum class TargetPrize : std::uint8_t { nothing, guide, spikes, bombs };

// Cue::value of a CueKind::target
enum class TargetCue : std::uint16_t {
    round,
    turn, // whose it is
    wheel_tick,
    wheel_press,
    wheel_result,
    prize,
    power, // an item used
    ready,
    steady, // the monkey's voice, as READY ends
    go,
    open,
    fly,   // the monkey's voice
    shout, // falling
    shut,  // the wings have folded
    touchdown,
    splash,
    bubbles,
    sunk,
    landed,
    crash,
    missed,
    banana,
    bunch,
    bomb,
    spike,
    bump, // two balls
    points,
    results,
    gate,      // game 2's gates start to open
    gate_rise, // the plate under the balls
    gate_open, // they can roll
    course_item, // game 2's score x, grip or stop taken
};

struct Flier {
    float spread;       // of the wings
    float lift;         // this step's; the wings lean with it
    float air_speed;    // forward, against the wind
    float tumble;       // after being hit: radians a step
    float camera_back;  // game 2: how far behind the monkey its flight camera rides (Y pulls it back)
    std::int32_t score; // total
    std::int32_t uncounted;    // points on their way into it
    std::int32_t points;       // where it lies now
    std::uint16_t count_steps; // left for counting them
    std::uint16_t state_steps;
    std::uint16_t slow_steps; // on the ground and hardly moving
    std::uint16_t sea_steps;  // in it
    std::uint16_t sunk_steps; // since FALL OUT
    std::uint16_t done_steps; // since landing, missing or sinking; 0 before
    FlierState state;
    TargetPower held;
    TargetPower power;    // used this round
    std::uint8_t answer;  // to USE ITEM?: 0 none yet, 1 no, 2 yes
    std::uint8_t wants;   // the cursor is on yes
    std::uint8_t in;      // has a ball out: flies, or has come down
    std::uint8_t flies;   // goes in this heat
    std::uint8_t flown;   // has gone this round, or is going
    std::uint8_t opened;  // has opened the ball
    std::uint8_t hit;     // by a bomb or a spike
    std::uint8_t bombed;
    std::uint8_t sunk;
    std::uint8_t stall; // too slow to fly
    std::uint8_t score_items; // game 2's x items taken, up to 4: each multiplies by one more
    std::uint8_t pad[2];
};

// the last three are game 2's: score x, grip and stop, hanging over its islands
enum class TargetItemKind : std::uint8_t { banana, falling_banana, bunch, bomb, spike, score, grip, stop };

struct TargetItem {
    Vec3 pos; // in its anim group
    Vec3 vel;
    TargetItemKind kind;
    std::uint8_t there;
    std::uint8_t group;
    std::uint8_t settled; // has fallen onto something
};

struct Target {
    Vec3 wind; // a step
    float wind_strength;
    std::int32_t steps; // of the phase
    TargetPhase phase;
    std::uint8_t stage;  // 0 to 2
    std::uint8_t round;  // from 1; 0 before the first
    std::uint8_t rounds; // 5, 10 or 15
    std::uint8_t powers_on;
    std::uint8_t wheel_on;
    std::uint8_t item_count;
    TargetPrize prize; // this round's
    std::array<Flier, max_players> fliers;
    std::array<TargetItem, max_target_items> items;

    float wheel_speed; // angle a step
    std::int32_t wheel_steps; // since it stopped
    Angle wheel_angle;
    WheelState wheel;
    std::uint8_t wheel_pick;
    std::uint8_t wheel_wait; // before it ticks again
    std::array<TargetPrize, wheel_slots> wheel_prizes;
    Game game; // whose islands, items and wind
    std::uint16_t gate_steps; // game 2's start gates: since the heat began, up to gate_open_steps + 1
    std::uint8_t pad_end[2];
};

#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

// game 2's start gates: the balls wait on a plate at the ramp's top while the doors slide open and
// it rises to the ramp; then they roll. decomp2: pilot2_update_targets
inline constexpr int gate_open_steps = 240;
Vec3 gate_plate(float steps);      // TAR_ITA's place
float gate_door_slide(float steps); // each of TAR_DOOR_L and _R, sideways from gate_doors
inline constexpr Vec3 gate_doors = {0, 146.3f, 394};

// how many rounds a `length` (World::target_length) is: game 1's 5, 10, 15, game 2's 6, 9, 3
int target_round_count(Game game, int length);

// from anywhere: the next step shows the first round
void start_target(World& world, int rounds);
void step_target(World& world, GameData& data);

bool is_down(const Flier& flier);
int power_times(const Flier& flier); // what it multiplies the points by
// best first; how many are in it
int target_standings(const World& world, std::array<int, max_players>& order);

// target_heats.cpp
// whom this player watches: themselves, or someone in the air while they aren't
int watched_flier(const World& world, int player);
int lone_flier(const World& world); // who goes while the rest of the party watches; -1 for nobody
void start_first_heat(World& world, const Stage& stage);
bool start_next_heat(World& world, const Stage& stage); // false if everyone has flown
bool heat_is_over(const World& world);
// people come, go and change World::turns; true if another heat has to start
bool follow_party(World& world, const Stage& stage);

// target_wheel.cpp
bool anyone_pressed(const World& world, int buttons); // this step
void start_wheel(World& world);
bool step_wheel(World& world); // true when it is over

// target_flight.cpp
void open_wings(World& world, int player);
void step_flier(World& world, const Stage& stage, int player);
void bump_fliers(World& world);

// target_items.cpp
float random_part(World& world); // 0 to 1
void place_bananas(World& world, const Stage& stage);
void place_prize(World& world);
void step_target_items(World& world, const Stage& stage);

// target_camera.cpp
void step_target_camera(World& world, const Stage& stage, int player);

void add_target_cue(World& world, TargetCue cue, int player);
