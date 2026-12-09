#pragma once
// Monkey Race: part of World, and stepped in place of a stage while World::screen is Screen::race.
// Racer i drives World::balls[i] and is player i; the computer drives those who aren't here.
#include "math/vec.hpp"
#include "world/inputs.hpp"

#include <array>
#include <cstdint>
#include <vector>

struct Ball;
struct GameData;
enum class Game : std::uint8_t;
struct RacePath;
struct Stage;
struct World;

inline constexpr int race_tracks = 6;
inline constexpr int max_race_laps = 50;
inline constexpr int race_lap_times = 8; // of the last ones, kept by lap % this
inline constexpr int race_rounds = 6;    // of a grand prix
inline constexpr int max_race_items = 64;
inline constexpr int race_intro_steps = 150; // the original's 90, and time to fly by
inline constexpr int race_round_intro_steps = 180;
inline constexpr int race_result_skip_steps = 60; // then the leader can go on
inline constexpr int race_ready_steps = 300; // READY for 120, then 3, 2, 1
inline constexpr int race_over_steps = 300;  // the last human is home
inline constexpr int race_result_steps = 300;
inline constexpr int race_round_result_steps = 480; // with another round to come
inline constexpr int race_jingle_steps = 330; // the music waits this long after a finish
inline constexpr int race_jingle_last_steps = 180;
inline constexpr int race_popup_steps = 120; // a lap's time, FINAL LAP

#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic error "-Wpadded"
#endif

// one track, every track for points, or everyone against the clock
enum class RaceMode : std::uint8_t { one_track, grand_prix, time_attack };

// what the leader has picked. Computers, handicap and items count at once, the rest from the next race
struct RaceRules {
    RaceMode mode;
    std::uint8_t track;
    std::uint8_t computers; // where nobody is; alone there always are some
    std::uint8_t handicap;  // who is behind goes a little faster
    std::uint8_t items;
    std::array<std::uint8_t, race_tracks> laps;
    std::uint8_t pad;
};


enum class RacePhase : std::uint8_t { intro, ready, race, result };

enum class RacerState : std::uint8_t {
    hold, // before the start
    drive,
    fallen,
    slow_down, // over the line on the last lap
    float_up,  // not last: up, then to the podium
    podium,
    unplaced, // last, or out of time: rolls on alone
    unplaced_fallen,
};

// numbered as the original's pictures of them
enum class RacePower : std::uint8_t {
    none = 0,
    star = 1,        // pushes harder for a while
    peel = 2,        // dropped: whoever rolls over it weaves and can't steer
    icosahedron = 5, // these three are fired at who is ahead: a ball with corners
    ice = 6,         // an ice cube
    bomb = 9,
};

// Game 2's items, as bits of Racer::held2, items_on. decomp2: race2BoxItems, race2_item_update
inline constexpr std::uint16_t item2_dash = 0x1;
inline constexpr std::uint16_t item2_banana = 0x2;
inline constexpr std::uint16_t item2_float_shot = 0x4; // fired: shuts who it hits in a floating shell
inline constexpr std::uint16_t item2_shape_shot = 0x8; // a ball with corners
inline constexpr std::uint16_t item2_throw_shot = 0x10; // a bomb: up in the air
inline constexpr std::uint16_t item2_big = 0x20;
inline constexpr std::uint16_t item2_hunter = 0x40; // missiles on everyone ahead
inline constexpr std::uint16_t item2_gravity = 0x80;
// and what hits do, as bits of Racer::hits_on. Bit n's time is item_steps[n] too
inline constexpr std::uint16_t hit2_wobble = 0x2;
inline constexpr std::uint16_t hit2_float = 0x4;
inline constexpr std::uint16_t hit2_shape = 0x8;
inline constexpr std::uint16_t hit2_thrown = 0x10;
inline constexpr std::uint16_t hit2_gravity = 0x80;
inline constexpr std::uint16_t hit2_strike = 0x100; // a missile on its way down
inline constexpr int race2_bits = 10;

struct Racer {
    Vec3 path_pos; // the track's middle, level with the ball
    float drag;    // the speed left after each step
    float push;    // how much of the stick counts
    float radius;
    float dist; // round the track, 0 to 100, and the step before's
    float prev_dist;
    float lap_dist; // the same without the jump at the line: behind it at the start is below 0
    // the same as they are this very step. The ones above only follow on the ground, so that a short
    // cut through the air doesn't count
    float raw_dist;
    float raw_prev_dist;
    float raw_lap_dist;
    float total_dist; // since the start, in units
    float line_dist;  // along the line a computer follows, 0 to 100
    Vec3 line_pos;
    Quat cube; // how the ice cube it is in stands
    std::array<std::int32_t, race_lap_times> lap_steps;
    std::int32_t best_lap; // 0 for none yet
    std::int32_t total_steps;
    std::uint16_t state_steps;  // left of the state, or of blinking
    std::uint16_t ground_steps; // less than 6 in the air don't start it again
    std::uint16_t air_steps;    // and the other way round
    std::uint16_t wrong_way_steps;
    std::uint16_t star_steps;     // left
    std::uint16_t new_item_steps; // left of showing the newest item over the ball
    std::uint16_t hit_steps;      // left of hit_by
    std::uint16_t aim_wait;       // before another computer may fire at this one
    std::uint16_t popup_steps;    // left of showing the last lap
    std::uint16_t finish_steps;   // since it finished
    std::uint16_t flash_steps;    // since a bomb went off under it, 0 for not
    std::uint16_t mark_steps;     // left of the mark a star leaves
    Vec3 flash_pos;
    Angle orbit; // the camera's, round the podium
    RacerState state;
    std::uint8_t cpu;
    std::uint8_t place; // 1 the first
    std::uint8_t lap;   // done
    std::uint8_t lapped; // this step
    std::uint8_t wrong_way;
    std::uint8_t was_wrong_way;
    std::uint8_t finished;
    std::uint8_t respawning; // back on the track and blinking: nothing touches it
    std::uint8_t on_plate;
    std::uint8_t hit;    // an item hit it: the effect starts next step
    RacePower hit_by;    // the effect going on, or about to start
    std::array<RacePower, 3> held; // the first is used next
    std::uint8_t out; // of the race: nobody and no computer
    std::uint8_t pad[2];
    // game 2's: items and hits are bits, several at once. decomp2: Race2Player
    float gravity; // times the usual: the gravity bomb's
    float slip;    // drag taken off close behind another ball
    float size;    // the big ball's, 1 to 2
    std::array<std::int16_t, race2_bits> item_steps; // left, of an item or a hit by its bit
    std::uint16_t items_on, items_was, items_asked; // item2_ bits: going, the step before, to start
    std::uint16_t hits_on, hits_was, hits_new;      // hit2_ bits
    std::array<std::uint16_t, 3> held2;             // item2_ bits, the first used next
    std::int16_t use_wait; // before the next item
    std::int16_t gacha;    // how far the stick has waggled to shake a hit off
    std::int8_t gacha_x, gacha_y;
    std::uint8_t rocket_steps; // left of a rocket start
    std::uint8_t shell_steps;  // a shell changing round it: shots pass
    std::uint8_t hunt_upto;    // the hunter missile: places ahead to strike, and the next
    std::uint8_t hunt_next;
    std::array<std::uint8_t, max_players> hunt_order; // racers by place when it was fired
    std::array<std::int8_t, 8> rocket_stick;           // the stick through the start's window
};

// game 2's three shots are bomb (thrown), ice (float) and icosahedron (shape)
enum class RaceItemKind : std::uint8_t { none, box, bomb, ice, icosahedron, peel, course_box, gravity };
enum class RaceItemState : std::uint8_t { out, going, taken, shrinking, gone };

struct RaceItem {
    Vec3 pos;
    Vec3 prev_pos;
    Vec3 vel;
    float radius;
    Angles rot;
    Angles prev_rot;
    Angles rot_vel;
    std::int16_t steps_left;
    std::int16_t state_steps;
    std::uint16_t own_steps; // the owner is safe from it for so long
    std::int8_t owner;       // -1 for none
    std::int8_t target;      // who it homes on, or the taken box rides on; -1 for none
    std::uint8_t bounced;
    RaceItemKind kind;
    RaceItemState state;
    std::uint8_t home_wait; // game 2's: steps before a shot turns
    std::uint8_t pad[2];
    float turn_rate; // game 2's: how hard a shot still turns
};

struct Race {
    std::int32_t time_left;
    float length;        // of a lap
    float dist_per_unit; // 100 / length
    std::int16_t phase_steps; // left of the phase
    std::int16_t box_steps;   // until the next item box
    std::array<std::int16_t, 3> course_box_steps; // game 2's three on the track: until each is back
    std::int16_t rocket_steps; // game 2's rocket start: left of its window
    std::uint8_t track;       // 0 to 5
    std::uint8_t started;     // the track being raced + 1, 0 for none
    RacePhase phase;
    std::uint8_t over; // being decided no more
    std::uint8_t time_limit;
    std::uint8_t out_of_time;
    RaceMode mode;
    std::uint8_t laps;
    std::uint8_t round; // of a grand prix, from 0
    Game game;          // whose tracks, items and rules
    std::uint8_t course_boxes; // a bit for each there
    std::int8_t rocket_frame;
    std::array<std::uint8_t, max_players> points; // in it
    std::array<std::uint8_t, max_players> won;    // of them, this round
    std::array<std::uint8_t, max_players> by_place; // racers
    std::array<Racer, max_players> racers;
    std::array<RaceItem, max_race_items> items;
};

#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

// race.cpp
void start_monkey_race(World& world); // by World::race_rules; then back to the menu
bool race_has_computers(const World& world);
bool race_has_handicap(const World& world);
bool race_has_items(const World& world);
bool race_is_last_round(const Race& race);
int count_racers(const Race& race);
void step_race(World& world, GameData& data);
bool race_not_last(const Race& race, const Racer& racer);
int race_random(World& world); // 0 to 32767
bool race_is_sound(const Race& race); // one from another machine
// a sound of the original's a racer makes, with its volume above the usual (-16 to 15)
void race_sound(World& world, int racer, int id, int volume = 0);

// race_menu.cpp: the leader's choices
void init_race_rules(RaceRules& rules);
bool race_rules_sound(const RaceRules& rules);
// whether a row of the menu can be changed now

// race_progress.cpp: where on the track
float race_wrap(float dist);
float measure_race(const RacePath& path);
void find_path_dist(const Race& race, const RacePath& path, Vec3 pos, float& dist);
void step_progress(World& world, const Stage& stage, int racer);

// race_ball.cpp: a step of each racer's ball, before it touches anything. `shape` is the odd ball's
// corners, three to a face
void step_racer(World& world, const Stage& stage, int racer, const std::vector<Vec3>& shape);
void face_along(World& world, const Stage& stage, int racer);
void respawn_racer(World& world, const Stage& stage, int racer); // where it last was on the track

// race_push.cpp: the stick, or the computer's own mind
Vec3 human_push(World& world, int racer);
Vec3 computer_push(World& world, const Stage& stage, int racer);
// gravity, a push and drag
void apply_push(World& world, int racer, Vec3 push);

// race_collide.cpp: the balls against each other and the track
void collide_racers(World& world, const Stage& stage);
void touch_plates(World& world, const Stage& stage, int racer);

// race_items.cpp: boxes, shots and peels
RaceItem* add_race_item(World& world, RaceItemKind kind, int owner);
void spawn_box(World& world, const Stage& stage);
void step_race_items(World& world, const Stage& stage);
void use_item(World& world, int racer);

// race_hits.cpp: what they do to a racer
void step_hit(World& world, const Stage& stage, int racer, const std::vector<Vec3>& shape);
void end_hit(Racer& racer);
Quat cube_on_floor(const World& world, const Stage& stage, const Ball& ball);
void rest_on_shape(World& world, int racer, const std::vector<Vec3>& shape);
Vec3 thrown_push(World& world, float hard);

// race2_items.cpp: game 2's items and hits on a racer, its boxes, rings, slipstream and rocket start
void use_items2(World& world, int racer);
void step_items2(World& world, const Stage& stage, int racer, const std::vector<Vec3>& shape);
void touch_rings(World& world, const Stage& stage, int racer);
void take_box2(World& world, RaceItem& box, int racer);
void hit_by_item2(World& world, RaceItem& item, int racer);
void fire2(World& world, int racer, RaceItemKind kind);
void home2(const World& world, RaceItem& item);
void step_course_boxes(World& world, const Stage& stage);
void step_slipstream(World& world);
void step_rocket(World& world);
float push_scale2(const World& world, int racer);
void start_racer2(Racer& racer);

// race_camera.cpp
void step_race_camera(World& world, int racer);
