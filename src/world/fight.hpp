#pragma once
// Monkey Fight: everyone in one ring with a boxing glove, the computer's monkeys too. A fighter's
// ball is the one of their number in World::balls, and what they do with the pad is in their Player,
// the computer's as well.
#include "math/vec.hpp"
#include "world/inputs.hpp"

#include <array>
#include <cstdint>

struct GameData;
enum class Game : std::uint8_t;
struct Stage;
struct World;
struct Ball;

#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic error "-Wpadded"
#endif

inline constexpr int fight_stages = 3;
inline constexpr int first_fight_stage = 143;
inline constexpr int max_boxes = 16;
inline constexpr int max_fight_items = 16;
inline constexpr int brain_numbers = 36; // game 2's; game 1 has the first 27
inline constexpr float box_radius = 0.75f * 1.51f;
inline constexpr float glove_model_radius = 0.3927f;
// the punch, on the courses too (glove.cpp)
inline constexpr int punch_wait = 10;          // BLT INTERVAL
inline constexpr int longest_punch = 90;       // BLT TIME
inline constexpr float punch_kick = 0.2f;      // BLT SPD
inline constexpr float glove_mass = 1.3f;      // BLT POWER
inline constexpr float puncher_brake = 0.8f;   // BLT BALL BREAK
inline constexpr int fight_countdown_steps = 180;
inline constexpr int fight_drop_steps = 45; // into the count down
inline constexpr int fight_bells = 5; // as a round ends

// what the leader picks
struct FightRules {
    std::uint8_t wins;  // rounds to win, 1 to 5
    std::uint8_t time;  // of a round: 0 to 3 for 30, 60, 90, 120 seconds
    std::uint8_t stage; // 0 for all in turn, or which
    std::uint8_t fill;  // the computer makes up the numbers: 0 for not, 1 to 3 for 4, 6, 8
};

enum class FightPhase : std::uint8_t {
    intro,     // ROUND 1, round the ring
    countdown, // 3, 2, 1
    play,
    sudden_countdown,
    sudden, // a fall is the end; the last ball wins
    round_end,
    results,
};

enum class FighterState : std::uint8_t {
    hidden,
    play,
    falling,
    revive, // a star flies back to the start
    hover,  // above the start, till A
    out,    // of the sudden death
};

// windup and charged: game 2's charged punch, let go
enum class GloveState : std::uint8_t { rest, ready, punch, spin_out, spin, windup, charged };

enum class FightItemKind : std::uint8_t { big, reach, spin, metal }; // metal: game 2's

// Cue::value of a CueKind::fight, in the low byte; what else there is to say is above it
enum class FightCue : std::uint8_t {
    intro,
    round,
    count, // 3, 2, 1
    fight,
    yell, // the monkeys', as it starts
    sudden,
    bell,
    over,
    cheer,
    results,
    punch,
    hit,       // above: 1 if a big glove, 2 a long one; 4 and up how hard, 0 to 63
    thump,     // a punch on something else: 1 and 2 as above
    hurt,
    bump,      // above: how hard, 0 to 255
    box_bump,  // above: 0 to 2
    box_land,
    box_crack,
    box_break,
    box_gone,
    powered,   // the glove has grown
    item,      // above: the kind
    fall,
    knocked_out, // of the sudden death
    star,        // the star sets off
    back,        // it is there
    respawn,
    // game 2's
    charge,      // B held: the glove takes in power
    charge_stop, // let go or lost
    spin,        // the spinning glove starts going round
    wall_fall,   // a wall lands flat: above, 1 if it was knocked down
    panels,      // panels start to move
};

// the glove on its spring
struct Glove {
    Vec3 pos;
    Vec3 prev_pos;
    Vec3 vel;
    Vec3 aim; // one long
    std::array<std::uint8_t, max_players> hit_wait; // before it hits the same ball again
    std::array<std::uint8_t, max_boxes> box_wait;
    std::int16_t steps;      // left of the state
    std::uint16_t spin_left; // of having the spin
    GloveState state;
    std::uint8_t size;  // how many of each it has picked up
    std::uint8_t reach;
    std::uint8_t punching;
    std::uint8_t struck; // its ball was hit: the punch ends
    std::uint8_t reset;  // back to the ball at once
    std::uint8_t voice_wait;
    std::uint8_t camera_wait;
    std::uint8_t power_wait;
    // game 2's
    std::uint8_t metal;        // the metal item: a heavier glove
    std::uint8_t charge_level; // 0 to 4, one a 24 steps of charging
    std::uint8_t kind;         // its monkey's: how strong, how far, how long (fight2_glove.cpp)
    float shown_reach;  // eased toward the reach items
    float shown_radius; // eased toward the size
    std::uint16_t charge_steps;
    std::uint8_t charging;
    std::uint8_t charged; // the punch let go is a charged one
    std::uint8_t held;        // A, or the C stick, a step ago
    std::uint8_t charge_held; // B or R
    std::uint8_t fresh;       // the state has just begun: 2 for a charged spin
    std::uint8_t pad;
};

// game 2's computer: what it is doing. decomp2: cpuStates
enum class BrainState : std::uint8_t { attack, run, charge };

// the computer's. decomp: struct FightCpu
struct Brain {
    std::array<float, brain_numbers> numbers;
    std::array<float, brain_numbers> factors; // how they were last changed (game 2: by how much)
    Vec3 stick;
    Vec3 target;
    Vec3 target_vel;
    Vec3 aim; // game 2's: where it punches with the C stick, or none
    float target_radius;
    float nearest; // how far the closest thing is
    std::int32_t charge_wait; // game 2's: steps before it may charge again
    std::uint8_t retreats;
    std::uint8_t punches;
    std::uint8_t hold; // steps the button stays down
    BrainState state;  // game 2's
    std::uint8_t charges; // game 2's: B held
    std::uint8_t target_flags; // game 2's: 1 the target punches, 2 charges, 4 lets a charged punch go
    std::uint8_t pad[2];
};

struct Fighter {
    std::int32_t score; // this round's
    Vec3 fell_at;       // where the star sets off
    Glove glove;
    std::uint16_t state_steps;
    std::uint8_t in;
    std::uint8_t computer;
    FighterState state;
    std::uint8_t place; // where it starts
    std::uint8_t rank;  // 0 is the lead
    std::uint8_t wins;
    std::uint8_t survivor; // of the sudden death
    std::uint8_t invincible; // steps left
    std::uint8_t bump_wait;
    std::uint8_t star_steps; // how long the star takes
    std::array<std::uint8_t, max_players> credit; // steps left in which that player knocked it out
    // game 2's
    std::uint8_t hit_stop;  // steps the ball and glove stand still after a hard punch
    std::uint8_t pad;
    std::uint16_t punched;  // up 48 a punch taken, down 1 a step: it steers worse meanwhile
    std::uint16_t total;    // the KO points of the rounds before this one, to 9999
    std::uint8_t pad2[2];
    Brain brain;
};

struct FightBox {
    Vec3 pos;
    Vec3 prev_pos;
    Vec3 vel;
    Angles rot;
    Angles spin; // a step
    std::array<std::uint8_t, max_players> ball_wait;
    std::array<std::uint8_t, max_boxes> box_wait;
    std::uint16_t steps; // since it was dropped
    std::uint16_t gone_steps; // left of falling apart; 0 while it is whole
    std::uint8_t there;
    std::uint8_t hits;
    std::uint8_t on_ground;
    std::uint8_t landed;
    std::uint8_t last_hitter; // 1 on; 0 for nobody
    std::uint8_t pad[3];
};

struct FightItem {
    Vec3 pos;
    Vec3 prev_pos;
    Vec3 vel;
    float radius;
    std::uint16_t left; // steps
    FightItemKind kind;
    std::uint8_t there;
};

// game 2's rings move their parts. decomp2: fightStage.stage
enum class RingSetup : std::uint8_t { boxes, walls, panels, falling };

inline constexpr int ring_walls = 3;
inline constexpr int ring_panels = 12;
inline constexpr int ring_blocks = 111; // every group but the first

// ring 2's: hinged at 10 out, it springs back up when hit, and falls for good when out of life
struct RingWall {
    Vec3 dir; // in its base's yz plane: (0, 1, 0) is standing
    Vec3 vel;
    Vec3 mul; // its flash
    Vec3 add;
    std::int16_t life;
    std::uint8_t fallen;
    std::uint8_t flags; // 1 shakes as it first lands, 2 drops items then
    std::array<std::uint8_t, max_players> hit_wait;
};

// ring 3's: they sink and rise round the ring
struct RingPanel {
    Vec3 pos; // z: how far it has sunk
    Vec3 vel;
    Vec3 target;
    Vec3 colour; // its flash, added
    float swing; // the first hinge, up from folded
    float swing_vel;
    float tilt; // the second, tipped before it sinks
    float tilt_vel;
    float push; // a spring hits push
    float push_vel;
    std::int16_t timer;
    std::uint8_t group;
    std::uint8_t id;
    std::uint8_t state; // 0 still, 1 2 about to sink, 3 4 about to rise, 5 knocked off
    std::uint8_t item;  // drops one when it next sinks
    std::uint8_t swings;
    std::uint8_t upright;
    std::array<std::uint8_t, max_players> hit_wait;
};

// a piece of the floor in sudden death
struct RingBlock {
    Vec3 pos; // of its middle
    Vec3 prev_pos;
    Vec3 vel;
    Vec3 centre; // in the stage's space
    float radius;
    Angles rot;
    Angles prev_rot;
    Angles spin;
    std::int16_t timer;
    std::int16_t wait;
    std::uint8_t state; // start, rest, loose, fall
    std::uint8_t pad;
};

struct FightRing {
    std::array<RingWall, ring_walls> walls;
    std::array<RingPanel, ring_panels> panels;
    std::array<RingBlock, ring_blocks> blocks;
    std::int32_t panel_steps; // of the mode
    std::int16_t panel_phase;
    RingSetup setup;
    std::uint8_t panel_mode;
    std::uint8_t panel_step; // the next of the list
    std::uint8_t standing;   // the walls haven't all been let fall
    std::uint8_t panel_sound;
    std::uint8_t pad;
};

enum class FightCameraState : std::uint8_t { circle, fly_in, ring, winner };

// everyone sees the same
struct FightCamera {
    Vec3 eye;
    Vec3 eye_vel;
    Vec3 look_at;
    Vec3 look_vel;
    Vec3 from; // the fly-in's look_at
    float far; // how far back
    float up;
    Angles rot;
    Angles from_rot;
    std::uint16_t steps;
    FightCameraState state;
    std::uint8_t pad;
};

struct Fight {
    std::int32_t steps; // of the phase
    std::int32_t clock; // steps left of the round
    std::int32_t clock_start;
    FightPhase phase;
    std::uint8_t stage; // 0 to 2
    std::uint8_t round; // from 1; 0 before the first
    std::uint8_t drop;  // how far through the round's list of boxes
    std::uint8_t leaders; // how many share the lead
    std::uint8_t focus;   // one of them
    std::uint8_t rank_again;
    std::uint8_t over; // somebody has won
    Game game;         // whose stages, items and rules
    std::uint8_t pad[3];
    FightCamera camera;
    std::array<Fighter, max_players> fighters;
    std::array<FightBox, max_boxes> boxes;
    std::array<FightItem, max_fight_items> items;
    FightRing ring;
};

#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

// from anywhere, by World::fight_rules: the next step shows the first round
void start_fight(World& world);
void step_fight(World& world, GameData& data);
int fight_seconds(const FightRules& rules);
int fight_fill(const FightRules& rules);
// everyone who could still win is a round away from it
bool is_final_round(const World& world);
int fighter_count(const World& world);
// best first, by rounds won; how many are in it
int fight_standings(const World& world, std::array<int, max_players>& order);
// its ball is in the ring and can be touched
bool is_fighting(const World& world, int player);
float glove_radius(const Glove& glove);
float glove_reach(const Glove& glove);
float glove_range(const Glove& glove); // its monkey's: game 1's is 1
// the middle of the fist
Vec3 glove_centre(const World& world, int player);

// fight_rules.cpp
// nothing from another machine points outside the fight's arrays
bool fight_is_sound(const World& world);
Vec3 fight_start(const Stage& stage, int place);
void rank_fighters(World& world);
void score_fall(World& world, int player);
void clear_glove(Fighter& fighter);

// fight_ball.cpp
void drop_fighter(World& world, const Stage& stage, int player);
void revive_fighter(World& world, const Stage& stage, int player);
void step_fighter(World& world, const Stage& stage, int player);
void collide_fighters(World& world);

// fight_glove.cpp
void reset_glove(World& world, int player);
void step_glove(World& world, const Stage& stage, int player);
void hit_with_glove(World& world, int player);

// fight_box.cpp
void drop_boxes(World& world, const Stage& stage);
void step_boxes(World& world, const Stage& stage);
void collide_boxes(World& world);
void push_boxes(World& world, int player); // with the ball
void punch_boxes(World& world, const Stage& stage, int player);
void step_fight_items(World& world, const Stage& stage);

// fight_brain.cpp
void new_brain(World& world, int player);
void breed_brains(World& world);
void think(World& world, const Stage& stage, int player);
bool floor_ahead(const World& world, const Stage& stage, Vec3 at);
Vec3 ahead_of(const Ball& ball, float how_far); // toward the edge it is going to, this much of its way

// fight2_brain.cpp: game 2's computer
void new_brain2(World& world, int player);
void breed_brains2(World& world);
void think2(World& world, const Stage& stage, int player);

// fight_camera.cpp
void set_fight_camera(World& world, FightCameraState state);
void step_fight_camera(World& world, const Stage& stage);

// fight2_glove.cpp: game 2's gloves
void step_glove2(World& world, const Stage& stage, int player);
void hit_with_glove2(World& world, int player);
void give_glove_item2(World& world, int player, FightItemKind kind);
float glove_mass2(const Glove& glove);
float glove_brake(const Glove& glove);
void set_glove_kind(World& world, int player);

// fight2_ring.cpp: game 2's rings
void start_ring(World& world, const Stage& stage, RingSetup setup);
void step_ring(World& world, const Stage& stage);
// a glove (1) or a ball (0) hit a group of the stage
void hit_ring(World& world, const Stage& stage, int type, int player, int group, float speed, Vec3 normal);
// 1 floor, 2 wall (gloves stop at it). decomp2: fight_stage_group_flags
int ring_group_flags(const Stage& stage, int group);
FightItemKind random_fight_item(World& world);
void throw_fight_item(World& world, const Stage& stage, Vec3 pos, Vec3 vel, FightItemKind kind);

// fight_hits.cpp
// if two things that move touch, both are taken back to where they first do.
// decomp: test_moving_spheres_hit_pos
bool stop_where_they_touch(Vec3 from1, Vec3& to1, Vec3 from2, Vec3& to2, float radius1, float radius2);
// decomp: bounce_velocities
void bounce_apart(Vec3 normal, Vec3& vel1, Vec3& vel2, float mass1, float mass2);

void add_fight_cue(World& world, FightCue cue, int player, Vec3 pos, int more = 0);
