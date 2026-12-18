#pragma once
// Monkey Boat (game 2's boat rel): rowing races on three water courses, up to 8 boats. A boat is a
// player's Ball (for its place, the monkey and the camera) with a Boater beside it.
#include "math/vec.hpp"
#include "world/inputs.hpp"

#include <array>
#include <cstdint>

struct GameData;
struct RacePath;
struct Stage;
struct World;

inline constexpr int boat_courses = 3;
inline constexpr int max_boat_laps = 50; // the menu's (decomp2: sel_ngc fn_3_12644)
inline constexpr int boat_lap_times = 9;
inline constexpr int boat_intro_steps = 180;  // boat_ready: 3 s, the course's name 2.1 s of it
inline constexpr int boat_ready_steps = 180;  // boat_go: 3, 2, 1
inline constexpr int boat_go_steps = 60;      // GO
inline constexpr int boat_finish_steps = 300; // after the race is decided
inline constexpr int boat_result_steps = 480;
inline constexpr int boat_result_skip_steps = 60;
inline constexpr int boat_full_oar = 140; // a trigger all the way in, for the monkey
inline constexpr int max_boat_items = 24;
inline constexpr int boat_power_steps = 600; // POWER UP TIME, 10 s
inline constexpr int max_boat_whirls = 8;
inline constexpr int boat_whirl_steps = 240; // VORTEX TIME, 4 s

#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic error "-Wpadded"
#endif

enum class BoatMode : std::uint8_t { one_course, grand_prix };

// the leader's, from the menu
struct BoatRules {
    BoatMode mode;
    std::uint8_t course;    // 0 to 2
    std::array<std::uint8_t, 3> laps; // a course's own; Water Dragon Route goes one way
    std::uint8_t computers; // fill to 8 where nobody is; alone there always are some
    std::uint8_t items;
    std::uint8_t catch_up; // who is behind rows a little harder (race flag 8)
};

// CueKind::boat's value: what happened (boat_sounds.cpp)
enum BoatCue : std::uint8_t {
    boat_cue_count, boat_cue_go, boat_cue_over, boat_cue_lap, boat_cue_final_lap, boat_cue_goal,
    boat_cue_box, boat_cue_fire, boat_cue_hit, boat_cue_bump, boat_cue_power,
    boat_cue_box_appear, // 0x261
    boat_cue_burst,      // a fired thing bursts
    boat_cue_whirl,      // a whirlpool starts: 0x278 loops for its 4 s
    boat_cue_whale,      // 0x283 + the player, under the whale's spin
    boat_cue_time_bonus, // 0x267: racing alone, a lap or a mark passed
};

enum class BoatPhase : std::uint8_t { intro, ready, race, finish, result };
// goal: 2 s past the line; drift: retired, or home last; sink: going up out of sight; podium: on its place's
enum class BoaterState : std::uint8_t { hold, row, goal, drift, out, sink, podium };

// what a boat holds, as the original's item bits: three fired kinds and the power-up
enum class BoatItem : std::uint8_t { none, torpedo, vortex, whale, power };

struct Boater {
    Vec3 thrust; // this step's pushes
    Vec3 flow;   // the current's
    Vec3 water_normal;
    float water_y;
    float depth; // into the water, -1 out of it
    float prev_depth;
    float scale; // 0.75, 1 with the power-up
    float turn;  // added to rot_y each step
    float ape_timer; // through the monkey's stroke: 40 is a whole one
    float ape_speed;
    float progress; // along the course, 0 to 100
    float prev_progress;
    float lap_t;    // through this lap, 0 to 100; below 0 behind the line
    float distance; // raced, in units
    float cpu_t;    // a computer's along its own line
    std::array<std::int32_t, boat_lap_times> lap_steps;
    std::int32_t lap_start; // the race's step this lap began
    std::int32_t race_steps; // its time, once finished
    std::int32_t best_lap;
    std::int32_t spin_angle; // turned round by the whale, up to two turns
    Angle rot_y, rot_x, rot_z;
    std::int16_t cb_l, cb_r; // the stroke power: one side pulled again and again
    std::int16_t stroke_l, stroke_r; // how far each oar came in this step
    std::uint16_t state_steps;
    std::uint16_t item_wait;
    std::uint16_t power_steps; // left of the power-up
    std::uint16_t hit_steps;   // left of being hit
    std::uint16_t popup_steps; // left of showing the last lap's time
    std::uint16_t box_flash;   // left of the new item's flash
    std::int16_t spin;         // a torpedo's roll, running down
    std::uint8_t oar_l, oar_r; // 0 to 140
    std::uint8_t slow_l, slow_r; // follow the oars up at once and down slowly
    std::uint8_t idle_l, idle_r; // steps with the oar out
    std::uint8_t ape_motion; // 0 both, 1 left, 2 right
    std::int8_t ape_next;    // -1 none
    BoaterState state;
    BoatItem hit_by;
    std::uint8_t cpu;
    std::uint8_t out; // of the race: nobody and no computer
    std::uint8_t place;
    std::uint8_t lap; // done
    std::uint8_t finished;
    std::uint8_t reverse;
    std::array<BoatItem, 3> held; // the first is used next
    std::uint8_t pad[1];
};

enum class BoatThingKind : std::uint8_t { none, box, torpedo, vortex, whale };
// grow, float (or home), hit: burst and shrink; a box taken flies up over its boat
enum class BoatThingState : std::uint8_t { grow, go, taken, rise, burst, shrink };
struct BoatThing {
    Vec3 pos;
    Vec3 prev_pos;
    Vec3 vel;
    float progress; // a box's along the course
    float radius;
    float size;     // its full radius
    Angle spin;     // about y
    std::int16_t steps;     // left
    std::int16_t home_wait; // steps before it homes
    std::int8_t owner;  // who fired it, or whose boat a box was put ahead of
    std::int8_t target; // whom it homes on, or who took a box
    BoatThingKind kind;
    BoatThingState state;
    std::uint8_t solid;  // bumps into the stage
    std::uint8_t hidden; // a box blinking out
};

// a vortex burst on the water: it sinks the water round it and pulls the other boats round. decomp2:
// boat_obst.c, boat_vortex.c
struct BoatWhirl {
    Vec3 pos;
    std::int16_t steps; // left; 0 for none
    std::int8_t owner;
    std::uint8_t dip; // found water to sink
};

struct BoatRace {
    float length;        // of the course
    float dist_per_unit; // 100 / length
    std::int32_t steps;  // since GO
    std::int32_t time_left; // racing alone: the clock, in steps (decomp2: boatTimeLeft)
    std::int16_t phase_steps;
    std::int16_t box_steps; // until the next item box
    std::uint16_t bonus_steps; // TIME BONUS up, from 120
    std::uint8_t course;
    std::uint8_t started; // the course being raced + 1, 0 for none
    BoatPhase phase;
    std::uint8_t laps;
    std::uint8_t round; // of a grand prix, from 0
    std::uint8_t boats;
    std::uint8_t clocked; // the alone player's boat + 1 while the clock runs, else 0 (decomp2: boatFlags 1)
    std::uint8_t pad[3];
    std::array<std::uint8_t, max_players> points;
    std::array<std::uint8_t, max_players> by_place;
    std::array<Boater, max_players> boaters;
    std::array<BoatThing, max_boat_items> things;
    std::array<BoatWhirl, max_boat_whirls> whirls;
};

#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

// boat.cpp
void start_boat(World& world); // by World::boat_rules; then back to the menu
void step_boat(World& world, GameData& data);
void init_boat_rules(BoatRules& rules);
bool boat_rules_sound(const BoatRules& rules);
bool boat_is_sound(const BoatRace& boat);
int boat_course_stage(int course);
int boat_laps(const World& world, int course);
int boat_time_start(int course); // racing alone: the clock's seconds at GO
bool boat_is_last_round(const BoatRace& boat);
int boat_random(World& world); // 0 to 32767
const char* boat_course_name(int course);

// boat_ball.cpp: one boat's rowing and water
void start_boater(World& world, const Stage& stage, int index);
void step_boater(World& world, const Stage& stage, int index);
void collide_boats(World& world);
void step_boat_camera(World& world, const Stage& stage, int index);
float find_course_t(const RacePath& path, Vec3 pos, float t, bool looped);
float course_t_near(const RacePath& path, Vec3 pos, bool looped);
float wrap_course(float t);
struct BallBody;
struct Ball;
void collide_boat_stage(const World& world, const Stage& stage, BallBody& body);
bool find_water(const World& world, const Stage& stage, Vec3 pos, float& water_y, Vec3& normal);

void face_ball(Ball& ball, const Boater& boater);

// boat_goal.cpp: after the goal
void end_boat_goal_drift(World& world, int index);
void step_boat_lift(World& world, const Stage& stage, int index);
bool step_boat_goal_camera(World& world, int index);
int boat_followed(const World& world, int player); // whose boat a player's view watches
bool boat_on_podium(const World& world, int index);

// boat_items.cpp
void step_boat_items(World& world, const Stage& stage);
void use_boat_item(World& world, int index);
void pull_to_whirls(World& world, int index);
float whirl_dip(const BoatRace& race, Vec3 pos, Vec3* normal);

// --boat-autopilot, captures only: people's boats row their computer line, faster than the fastest
extern bool boat_capture_autopilot;
