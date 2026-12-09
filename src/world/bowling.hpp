#pragma once
// Monkey Bowling: ten frames, all at once (a lane each) or taking turns. Everyone has their own copy
// of the lane at the same place, and sees one of them. A player's ball is the one of their number in
// World::balls. decomp: mini_bowling*.c
#include "math/vec.hpp"
#include "stage/stage.hpp"
#include "world/inputs.hpp"

#include <array>
#include <cstdint>

struct Ball;
struct GameData;
struct GroupPose;
struct Stage;
struct World;

#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic error "-Wpadded"
#endif

inline constexpr int bowling_stage = 179;
inline constexpr int bowling_stage2 = 0x9F; // game 2's lane
inline constexpr int pin_count = 10;
inline constexpr int bowling_frames = 10;
inline constexpr int strike_frames = 20; // game 2's Strike: one ball a frame
inline constexpr int bowling_rolls = 21; // two a frame and the tenth's third
inline constexpr int bowling_patterns = 10;
inline constexpr float pin_middle = 0.8f; // how high up a pin its pos is
inline constexpr float lane_top = -0.39f;

enum class BowlingPhase : std::uint8_t {
    play,
    card,    // the whole score card
    results, // who won
};

enum class BowlerState : std::uint8_t {
    waiting, // has bowled this frame, or it isn't their turn
    pick,    // the challenge: which pattern
    intro,   // START
    place,   // the stick moves the ball across
    angle,   // the aim swings
    power,   // the gauge beats
    run_up,  // L and R give it spin
    roll,
    replay, // of a strike or a spare
    result, // what it was, and the pinsetter at work
};

// what the bowler's camera does
enum class BowlView : std::uint8_t {
    position, // behind the ball as it is placed
    aim,      // low, down the lane
    run_up,
    follow, // the rolling ball
    fall_out,
    result_cut, // straight to the result view
    result,     // the ball flies back
    replay_1,
    replay_2,
    // game 2's
    gutter, // from under the lane's start, at the ball that fell
    fall,   // high over the lane's side, the whole roll again
    ride,   // on the ball (B in the replay)
};

enum class RollKind : std::uint8_t {
    none, // not rolled yet
    pins,
    strike,
    spare,
    split,
    zero, // of ten
    miss, // of what was left
};

// what happened, for Cue::value: low byte which, high byte how hard (0 to 99) or which one
enum class BowlingCue : std::uint8_t {
    turn,  // the announcer calls them
    start, // START
    ready, // the monkey's voice
    take,
    back,
    tick,
    tock,
    count_down,
    grunt, // high byte: 0 soft to 2 hard
    thrown,
    land,    // the ball, on the lane
    gutter,  // or against a wall
    ball_pin,
    pin_pin,
    pin_lane,
    falling, // off the lane
    fell_out,
    result,
    wide, // the card folds
    pattern,
    card,
    results,
    replay,
    over, // the challenge: high byte 1 all clear, 0 out of balls
    swing, // game 2: the monkey's voice as the run-up swings, high byte 0 soft to 2 hard
    voice, // game 2: the monkey's voice at the result, high byte 0 a strike, 1 a spare, 2 good, 3 poor
};

// a pin is round, so which way its axis points is all of its turn
struct BowlPin {
    Vec3 pos;
    Vec3 vel;
    Vec3 spin; // angle units a step about x, y, z
    Vec3 axis; // up it
    Vec3 prev_pos; // both as they were a step ago, but for the pushes since
    Vec3 prev_axis;
    std::uint8_t state;         // PinState bits; 0 for none there
    std::uint8_t contacts;      // which of its spheres touch the lane
    std::uint8_t prev_contacts; // a step ago
    std::uint8_t pad;
};

enum PinState : std::uint8_t {
    pin_live = 1,
    pin_at_rest = 2,
    pin_hit = 4,    // counts as down
    pin_lifted = 8, // by the pinsetter
    pin_held = 16,  // still standing once the roll is counted
    pin_swept = 32,
};

struct ScoreCard {
    std::int16_t total;
    std::array<std::int16_t, bowling_frames> frame_scores; // all so far; -1 till it's known
    std::array<std::int8_t, bowling_rolls> pins;           // down by each roll
    std::array<RollKind, bowling_rolls> kinds;
    std::uint8_t frame;   // the one to bowl, from 1; 11 when done
    std::uint8_t ball;    // of the frame, from 1
    std::uint8_t strikes; // in a row
    std::uint8_t split;   // the last roll left this one (split_name), 0 for none
    // the challenge's
    std::uint16_t cleared; // a bit for each pattern
    std::uint8_t balls_left;
    std::uint8_t pattern; // the one picked
};

struct Bowler {
    std::array<BowlPin, pin_count> pins;
    ScoreCard card;
    Vec3 replay_pos; // the ball's as it came to the pins
    Vec3 replay_vel;
    float meter, meter_step; // the aim's swing, 0 to 1
    float angle;             // the aim, -1 to 1
    float power;             // 0 to 1
    float spin;              // -1 to 1
    std::int32_t timer;      // steps left of the state
    std::int32_t machine;    // where the pinsetter is in its motion
    std::uint16_t steps;     // of the state
    std::uint16_t standing;  // a bit for each pin
    std::uint16_t replay_pins;
    std::uint16_t door_steps; // left of the doors over the pins being open
    Angle roll, roll_speed;   // the ball's turn about x
    Angle curve;              // and y: pulls it to a side
    Angle replay_roll;
    BowlerState state;
    std::uint8_t in;
    std::uint8_t replays; // to show; 1 once there is something to
    std::uint8_t replay;  // the one being shown
    std::uint8_t reached; // the ball got as far as the pins
    std::uint8_t returning; // it flies back
    std::uint8_t was_up;  // the ball fell below the lane and that was called
    std::uint8_t wide;    // the whole card is out
    BowlView view;
    std::uint8_t lane_kind; // game 2's SPECIAL MODE: the lane's shape this frame
    std::int16_t fov;       // game 2's camera's, the original's angle units; 0 for game 1's
    std::int32_t lane_frame;  // the moving lanes follow it
    std::int32_t replay_lane; // lane_frame as the replay starts
    // game 2 replays the whole roll: the ball as it was thrown, and the pins when it was over
    Vec3 throw_pos;
    Vec3 throw_vel;
    std::int32_t throw_lane;
    Angle throw_roll_speed;
    std::uint16_t throw_pins;
    std::uint16_t end_pins;
    std::uint16_t pad;
};

struct Bowling {
    std::array<Bowler, max_players> bowlers;
    std::int32_t steps; // of the phase
    BowlingPhase phase;
    std::uint8_t turns; // how this frame is being bowled
    std::uint8_t challenge;
    Game game; // whose lane and rules
    std::uint8_t special; // game 2's SPECIAL MODE: 0 off, else its level + 1
    std::uint8_t nine;    // game 2's 9 pins: a pin missing each frame
    std::uint8_t strike;  // game 2's Strike: twenty frames of one ball on a full rack
    std::uint8_t pad;
};

#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

// bowling_turns.cpp
void start_bowling(World& world, bool challenge);
void step_bowling(World& world, GameData& data);
bool bowling_is_sound(const Bowling& bowling);

// whose lane this player sees: their own, or while they wait someone else's
int watched_bowler(const World& world, int player);
int count_bowlers(const World& world);
int bowler_points(const Bowling& bowling, int player);
// best first; how many are in it
int bowling_standings(const World& world, std::array<int, max_players>& order);
// where a group of the stage is when the pinsetter is here in its motion
void pose_pinsetter(const Stage& stage, int machine, int group, GroupPose& pose);
bool is_standing(const BowlPin& pin);

// bowling.cpp
void add_bowling_cue(World& world, BowlingCue cue, int player, int value = 0);
void set_up_roll(World& world, int player);
void knock_down_count(Bowler& bowler); // the standing ones into Bowler::standing
void step_bowlers(World& world, const Stage& stage);

// bowling_camera.cpp
void step_bowling_camera(World& world, int player);

// bowling_ball.cpp
struct LaneContact {
    float depth; // above 0: inside
    Vec3 normal;
    float bounce;
    bool pit, side; // reached the pit; a gutter or wall
    bool oiled;     // game 2: the oiled middle, where the spin curves a fifth as much
};
// the lane a bowler rolls on: game 1's, or game 2's in one of its shapes
struct LaneShape {
    Game game = Game::one;
    int kind = 0;   // 0 to 14
    int level = -1; // 0 to 2; -1 flat
    std::int32_t frame = 0;
};
LaneContact touch_lane(const LaneShape& lane, Vec3 pos, Vec3 prev_pos, float radius);
void reset_bowling_ball(World& world, int player);
void throw_ball(World& world, int player);
void return_ball(World& world, int player);
void step_bowling_ball(World& world, const Stage& stage, int player);

// bowling_lane2.cpp: game 2's lane
LaneShape lane_shape(const Bowling& bowling, const Bowler& bowler);
LaneContact touch_lane2(const LaneShape& lane, Vec3 pos, Vec3 prev_pos, float radius);
void lane_edges2(const LaneShape& lane, float z, float& left, float& right);
float lane_height2(const LaneShape& lane, Vec3 pos); // -1000 off the lane
// a lane mesh's vertex in this shape; true when `normal` is its new one
bool deform_lane_point2(const LaneShape& lane, Vec3 rest, Vec3& out, Vec3& normal);
void lane_tilt2(const LaneShape& lane, int& tilt_a, int& tilt_b);

// bowling_pins.cpp
Vec3 pin_place(int pin);
void rack_pins(Bowler& bowler, unsigned which);
// a bit for each pin of a full rack for this bowler's frame: ten, or 9 pins' nine
unsigned full_rack(const Bowling& bowling, const Bowler& bowler);
unsigned count_pins(Bowler& bowler); // a bit for each that stands
void remove_fallen_pins(Bowler& bowler);
void knock_pins(Bowler& bowler);
void hold_pins(Bowler& bowler);
void lift_pins(Bowler& bowler, float y);
void sweep_pins(World& world, Bowler& bowler, float z);
bool pins_settled(const Bowler& bowler);
void step_pins(World& world, int player);

// bowling_score.cpp
struct BowlingPattern {
    std::uint16_t pins;
    const char* name;
};
extern const BowlingPattern patterns[bowling_patterns];
void clear_card(ScoreCard& card);
// a newcomer's: nothing in the frames already bowled
// zero frames up to this one, from where the card is
void catch_up_card(ScoreCard& card, int frame, bool strike);
// the frame being bowled starts again (its bowler went to watch)
void drop_frame_rolls(ScoreCard& card, bool strike);
int roll_index(const ScoreCard& card);
void score_roll(ScoreCard& card, unsigned standing);
// game 2's Strike: a frame's one ball, its pins in ScoreCard::pins
void score_strike(ScoreCard& card, unsigned standing);
void next_strike_frame(ScoreCard& card);
int card_frames(const Bowling& bowling); // 10, or Strike's 20
int last_roll(const Bowling& bowling, const ScoreCard& card); // the roll just scored
// on to the next roll; true when that ended the frame
bool next_roll(ScoreCard& card);
const char* split_name(int split);
