#pragma once
// Monkey Dogfight (game 2): everyone flies an open ball over the sea with a machine gun and
// missiles; the computer pilots make up the numbers. A pilot's ball is the one of its number in
// World::balls. Points come from distance flown, hits, shooting planes down and bananas.
// decomp2: dogfight.c, dogfight_missile.c, item_dogfight.c
#include "math/vec.hpp"
#include "world/inputs.hpp"

#include <array>
#include <cstdint>

struct GameData;
struct Stage;
struct World;

#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic error "-Wpadded"
#endif

inline constexpr int dogfight_stages = 3;
inline constexpr int max_dogfight_shots = 60;
inline constexpr int max_dogfight_items = 40;
inline constexpr int dogfight_health = 100;  // Survival: 200
inline constexpr int dogfight_missiles = 10; // at the start; 20 at most
inline constexpr int dogfight_ready_steps = 120;
inline constexpr int dogfight_end_steps = 180;
inline constexpr float dogfight_radius = 0.9f;

// what the leader picks. decomp2: struct DogfightSettings
struct DogfightRules {
    std::uint8_t minutes;  // 0 to 2 for 3, 5, 10
    std::uint8_t survival; // last one flying wins, no clock
    std::uint8_t stage;    // 0 to 2
    std::uint8_t fill;     // the computer makes up the numbers: 0 for not, 1 to 3 for 4, 6, 8
};

enum class DogfightPhase : std::uint8_t {
    ready, // READY, then GO
    play,
    time_up,
    results,
};

enum class DogfightItemKind : std::uint8_t { banana, bunch, missiles };

// Cue::value of a CueKind::dogfight, in the low byte; what else there is to say is above it
enum class DogfightCue : std::uint8_t {
    ready,
    go,
    count,  // above: 5 to 1
    time_up,
    gun,    // a burst begins
    gun_off,
    missile,
    empty,  // B with no missiles left
    hit,    // a bullet; pos is where
    blast,  // a missile: above, 1 at the stage (+4 if it had a target), 2 in a plane (+ its owner << 3)
    shot_down,
    splash,
    item,   // above: the DogfightItemKind
    lock,   // a plane is locked
    results,
    bump,   // two planes met: the cue's player's and above (& 7) the other's, its pitch above that (>> 3)
};

// one per ball. decomp2: struct DogfightPlayer
struct Pilot {
    float lift;
    float air_speed;
    float spread; // of the wings: 20 open
    float tumble; // after a hit
    float distance; // a point's worth flown
    float stick_x, stick_y, throttle; // this step's controls, the pad's or the computer's
    float com_pitch, com_turn;
    std::int32_t score;
    std::int32_t uncounted; // points still counting into the score
    std::int32_t popup;     // the points popup's value
    std::int32_t out_time;  // Survival: when it went out, later is better
    std::int16_t health;
    std::int16_t gun_wait;
    std::int16_t missile_wait;
    std::int16_t gun_heat;   // steps the gun has fired; it stops at 2 s
    std::int16_t down_steps; // since it was shot down
    std::int16_t sea_steps;
    std::int16_t gone_steps; // since it was shot down or fell in the sea
    std::int16_t popup_steps;
    std::int16_t count_steps; // left for the uncounted points to count in
    std::uint16_t steps;      // since it set off from its start place
    std::uint16_t boost_steps;
    std::uint16_t homed_steps; // a missile has chased it
    std::int16_t com_skill_steps, com_fire_steps, com_missile_wait, com_target_steps, com_lock_steps;
    std::array<std::int16_t, max_players> lock_steps; // each other plane has been in its sight
    std::array<std::int8_t, 3> locks; // the locked planes, first locked first; -1 none
    std::int8_t sight;   // the plane nearest the middle of its sight, -1 none
    std::int8_t shot_by; // who shot it down last
    std::int8_t com_target; // the ball it chases, -1 for the stage's middle
    std::int8_t com_skill;  // 0 to 2
    std::int8_t last_chaser; // the last missile after it
    std::uint8_t in;
    std::uint8_t computer;
    std::uint8_t missiles;
    std::uint8_t aiming;    // bit a player: in the sight's box
    std::uint8_t locked;    // bit a player: locked on
    std::uint8_t full_lock; // bit a player: held two seconds, the missile turns three times as hard
    std::uint8_t locked_by; // bit a player
    std::uint8_t chased_by; // bit a player whose missile is after it
    std::uint8_t fire, launch; // this step's
    std::uint8_t right_steps, left_steps, right_flick, left_flick, roll_steps, roll_flags;
    std::uint8_t com_flags, com_missiles;
    std::uint8_t down;    // shot down: falls without control
    std::uint8_t in_sea;  // stuck in the sea
    std::uint8_t flying;  // the controls answer
    std::uint8_t back;    // just back at its start: blinks
    std::uint8_t safe;    // can't be locked or hit yet
    std::uint8_t spent;   // downed a while ago: hits no longer count
    std::uint8_t out;     // Survival: out of the round
    std::uint8_t close;   // its sight's plane is in gun range
    std::uint8_t stall;
    std::uint8_t rank;
    // steps since its missile hit a plane or it shot one down, 0 none: the HUD's "MISSILE HIT" and
    // "SHOT DOWN" (decomp2: DogfightPlayer unk34, unk38)
    std::uint8_t hit_steps;
    std::uint8_t hit_note; // the plane it hit (low 3 bits), + 8 when it went down (decomp2: unk3A)
};

// a missile or a bullet. decomp2: struct DogfightMissile
struct DogfightShot {
    Vec3 pos;
    Vec3 prev_pos;
    Vec3 vel;
    Vec3 aim;  // the point ahead of the target it steers to
    Mtx turn;  // it flies along -z
    float radius;
    float power; // 3 with a full lock
    std::int16_t age;
    std::int16_t off_cone;   // steps the target has been out of its cone
    std::int16_t stop_steps; // since it stopped: the trail fades
    std::int8_t owner;
    std::int8_t target; // -1 none
    std::uint8_t used;
    std::uint8_t bullet;
    std::uint8_t stopped; // hit something or ran out
    std::uint8_t full_lock;
};

struct DogfightItem {
    Vec3 pos;
    std::uint16_t gone_steps; // till it comes back; 0 while there
    DogfightItemKind kind;
    std::uint8_t there;
};

struct Dogfight {
    std::int32_t steps;          // of the phase
    std::int32_t clock;          // steps left
    std::int32_t clock_start;
    std::int32_t survival_steps; // since it began
    DogfightPhase phase;
    std::uint8_t stage; // 0 to 2
    std::uint8_t item_count;
    std::uint8_t pad;
    std::array<Pilot, max_players> pilots;
    std::array<DogfightShot, max_dogfight_shots> shots;
    std::array<DogfightItem, max_dogfight_items> items;
};

#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

// from anywhere, by World::dogfight_rules: the next step starts the match
void start_dogfight(World& world);
void step_dogfight(World& world, GameData& data);
int dogfight_minutes(const DogfightRules& rules);
int dogfight_fill(const DogfightRules& rules);
int dogfight_stage_id(int stage);
int pilot_count(const World& world);
// best first; how many are in it
int dogfight_standings(const World& world, std::array<int, max_players>& order);
bool dogfight_is_sound(const World& world);
void add_dogfight_cue(World& world, DogfightCue cue, int player, Vec3 pos, int more = 0);
void give_points(World& world, int player, int points, int steps);

// dogfight_flight.cpp
void place_pilot(World& world, int player);
void fly_pilot(World& world, const Stage& stage, int player);
void bump_pilots(World& world);
void step_pilot_camera(World& world, int player, int follow);

// dogfight_brain.cpp
void think_pilot(World& world, int player);

// dogfight_shots.cpp
void step_weapons(World& world, int player);
void step_shots(World& world, const Stage& stage);
void place_dogfight_items(World& world);
void step_dogfight_items(World& world);
