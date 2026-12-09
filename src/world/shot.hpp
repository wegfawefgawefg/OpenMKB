#pragma once
// Monkey MonkeyShot (game 2's shooting rel): one ride on rails, everyone aiming their own sight at what flies
// at the camera. decomp2: shooting_mode.c, shooting_gun.c, shooting_camera.c, shooting_target.c
#include "math/vec.hpp"
#include "world/inputs.hpp"
#include "world/shot_boss.hpp"

#include <array>
#include <cstdint>

struct GameData;
struct Stage;
struct World;

inline constexpr int shot_courses = 3;
inline constexpr int shot_ride_steps = 3 * 60 * 60; // three minutes to the end of the path
inline constexpr int shot_intro_steps = 15 * 60;   // decomp2: PERF, round the gathered apes
inline constexpr int shot_intro2_steps = 150;      // PERF2: to the path's start
inline constexpr int shot_intro_rise = 5 * 60;     // PERF: the apes rise off this long before its end
inline constexpr int shot_intro_land = 150;        // PERF: and come down to their places from here
inline constexpr int shot_ready_steps = 210;       // START: READY at 3 s, GO at 1 s
inline constexpr int shot_skip_steps = 15;         // A or Start: the quarter second fade to black
inline constexpr int shot_clear_steps = 240;
inline constexpr int shot_lose_steps = 180; // decomp2: LOSE, 3 seconds
inline constexpr int shot_result_steps = 600;    // decomp2: after the goal, FPS * 10
inline constexpr int shot_lost_result_steps = 180; // after LOSE, FPS * 3
inline constexpr int shot_result2_steps = 61;     // RESULT2: from A to the prize-giving, the white fade's 60 and one
inline constexpr int shot_gun_size = 6;
inline constexpr int shot_spare = 194;
inline constexpr int shot_lives = 5;
inline constexpr int shot_charge = 50;
inline constexpr float shot_focal = 415.69f; // 240 / tan(30 degrees): the original's 60 degree view

#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic error "-Wpadded"
#endif

struct ShotRules {
    std::uint8_t course;      // 0 Jungle Wars, 1 Ocean Attack, 2 Planet Monkeys
    std::uint8_t auto_reload; // the gun fills itself when empty
    std::uint8_t items;       // things fall that give power-ups
    std::uint8_t pad;
};

// result2: the tally stays, the apes pose anew, A fades to white and the prize-giving (decomp2: SH_STATE_RESULT2)
// intro2: the camera goes to the path's start (decomp2: SH_STATE_PERF2)
enum class ShotPhase : std::uint8_t { intro, ready, shoot, end, result, lose, boss, result2, intro2 };

// CueKind::shot's value; a hit's and a kill's have the target's ShotKind above
enum ShotCue : std::uint8_t {
    shot_cue_fire,
    shot_cue_hit,
    shot_cue_kill,
    shot_cue_reload,
    shot_cue_empty,
    shot_cue_go,
    shot_cue_enemy_fire, // a bullet comes at a player (0x3A1)
    shot_cue_hurt,       // a bullet hit the player: a life goes in a second (0x397)
    shot_cue_item,       // the player took an item (0x39, 0x20)
    shot_cue_combo,      // every fifth hit in a row (0x2F0)
    shot_cue_lose,       // everyone's lives are gone (0x51, 0x15)
    shot_cue_load,       // a bullet goes into the gun while reloading (0x39B)
    shot_cue_stop,       // the stop watch: everything stops (0x3A3)
    shot_cue_boss_start,   // the boss fight begins: its music (stream 0x53)
    shot_cue_boss_coming,  // Planet Monkeys, 178.5 s into the ride: the lion is near (0x398, 0x39C)
    shot_cue_boss_hit,     // a shot hits a weak point or a boss's shot (0x35E)
    shot_cue_boss_bounce,  // a shot bounces off the boss (0x40, 0x396)
    shot_cue_boss_break,   // a weak point is gone; above: BossType (0x39F kumo, 0x399 leo, 0x39A tako)
    shot_cue_boss_roar,    // leo's DAMAGE, tako's head goes (0x398)
    shot_cue_boss_arm,     // tako's arm flies to bits; above: the arm
    shot_cue_boss_die,     // the boss's death begins (0x3BE)
    shot_cue_boss_blast,   // a burst near the dying boss; above: 0 (0x3C2) or 1 (0x3C4)
    shot_cue_boss_flame,   // fire out of the dying boss
    shot_cue_boss_ray,     // leo: a ray out of it
    shot_cue_boss_gather,  // leo: the light gathers
    shot_cue_boss_charge,  // leo: about to burst (0x399)
    shot_cue_boss_explode, // the boss explodes (0x3BE)
    shot_cue_clear,        // the goal: STAGE CLEAR (stream 0x4F)
    shot_cue_warning,      // WARNING flashes, every 40 frames from 175.5 s (0x34)
    shot_cue_wave,         // a wave of enemies comes from where its first one starts (SH_EFFECT_WAVE)
    shot_cue_points,       // a target's points pop up (SH_EFFECT_SCORE); above: shot_cue_points_value
    shot_cue_points2,      // a weak point's (SH_EFFECT_SCORE2)
    shot_cue_rise,         // the gathered apes rise off, 5 s before the intro's end (0x126); 32, which no
                           // points cue's low byte is
};

// shot_cue_points' value: the points as 8 bits times 10 to 2 bits' power, doubled or not. The
// first 5 bits are the cue, so value & 0xFF never matches another cue unless it is this one
inline std::uint16_t shot_cue_points_value(int cue, int points, bool doubled) {
    int power = 0;
    while (points > 255 && power < 3) {
        points = (points + 5) / 10;
        power += 1;
    }
    points = points > 255 ? 255 : points < 0 ? 0 : points;
    return static_cast<std::uint16_t>(cue | (doubled ? 1 << 5 : 0) | power << 6 | points << 8);
}
inline int shot_cue_points_of(std::uint16_t value) {
    int points = value >> 8;
    for (int power = (value >> 6) & 3; power > 0; --power) {
        points *= 10;
    }
    return points;
}

// what a target is: shooting_target.c's `type`
enum ShotKind : std::uint8_t {
    shot_path_move,
    shot_ufo,
    shot_fix,
    shot_fall,
    shot_jar,
    shot_alien,
    shot_balloon,
    shot_bullet,
    shot_fuguta,
    shot_ebina,
    shot_tatuno,
    shot_jecchuu,
    shot_chopper,
    shot_dom,
    shot_kabtora,
    shot_enban,
    shot_kinds
};

// what it does now: TGTM_SHOOTING_*
enum ShotState : std::uint8_t {
    shot_start,
    shot_move,  // PATH_MOVE
    shot_fly,   // the flyers: UFO and FUGUTA to ENBAN
    shot_fixed, // FIX, JAR
    shot_end,
    shot_dying, // HIT
    shot_falling,
    shot_wander, // ALIEN
    shot_shooting, // BULLET
    shot_states,
    shot_no_state = 0xFF
};

inline constexpr int max_shot_targets = 50;
inline constexpr int max_shot_items = 30;
inline constexpr int max_gunner_shots = 8;
inline constexpr int max_shot_waves = 40;

// a shot in flight: it moves in the camera's space, so the moving camera never outruns it
struct ShotShot {
    Vec3 pos, prev_pos; // in the world
    Vec3 start, vel;    // in the camera's space
    float size;         // the sight's size: wider hits more
    std::int16_t life;  // frames left, 0 for none
    std::int16_t aim_steps; // till an aimed shot meets its target
    std::int8_t target; // aimed at, -1 for none
    std::uint8_t pad;
    std::int16_t coli;  // the boss's sphere it was aimed at, boss_coli_none for none
};

struct Gunner {
    std::int32_t score;
    std::int16_t site_x, site_y; // pixels from the middle of the 640x480 screen, y up
    std::int16_t reload_steps;   // the gun's wait (unk24): after a shot, or reloading
    std::int16_t reload_rate;    // x 100 (unk28): how fast a reload goes
    std::int16_t charge;         // hammering A with nothing left: from 50 to 0 (unk1D8)
    std::int16_t charge_bar;     // x 100 (unk1DC): follows it slowly
    std::uint16_t spare;
    std::uint16_t hits;
    std::uint16_t shots;
    std::int16_t hurt_steps;   // a life goes when this runs out
    std::int16_t wide_steps;   // the wide sight (unkB0)
    std::int16_t double_steps; // scores count twice (unkB8)
    std::uint16_t combo, best_combo;
    std::uint8_t held_steps; // the stick has been pushed, up to 40
    std::uint8_t bullets;    // in the gun
    std::uint8_t lives;
    std::int8_t lock;        // the target the sight found, -1 for none
    std::uint8_t lock_steps; // its rings closing in
    std::uint8_t gun;        // GUNM_SHOOTING_*: 0 shoot, 1 wait, 2 dead, 4 reload, 5 no bullets
    std::uint8_t big_gun;    // 18 bullets (unkBC)
    std::uint8_t in;         // playing
    float sight_size;        // 1, to 2 with the wide sight (unkB4)
    std::array<ShotShot, max_gunner_shots> flying;
};

// an enemy, one of its bullets or a thing that falls. pos is in the world; cam_pos, dest and the speeds of
// those that move on the screen are in the camera's space
struct ShotTarget {
    Vec3 pos, prev_pos;
    Vec3 cam_pos, prev_cam_pos;
    Vec3 vel;   // a bullet's
    Vec3 speed; // points[1]
    Vec3 pull;  // points[2]
    Vec3 dest;
    Vec3 kick, kick_vel, kick_spin, kick_turn; // thrown back by a hit or its own shot
    Vec3 death_vel; // the last shot's, in the camera's space: throws the pieces
    float scale;
    float radius; // the sphere shots meet
    float fire, prev_fire;
    std::int32_t timer, life;
    std::int32_t score, score_step;
    std::int32_t dest_timer, kick_timer;
    std::int16_t path; // into ShotData::paths, -1 for none
    std::int16_t hits; // it can still take
    Angle yaw, pitch;  // facing, in the camera's space
    std::uint8_t kind; // ShotKind; 0xFF for none
    std::uint8_t state;
    std::uint8_t next_state;
    std::uint8_t hit_type; // 5: falls to pieces, 4: spins away
    std::uint8_t flags;    // 2: a bullet that has hit its player
    std::uint8_t player;   // whom a bullet flies at
    std::uint8_t item;     // what a falling thing drops
    std::uint8_t shooter;  // a bullet's: who fired it
    std::uint8_t flash;    // lit, after a hit
    std::uint8_t bounces;  // left, off the edges of the screen
    std::uint8_t size;     // an ALIEN's: 2 splits in two
    std::uint8_t turns;    // not 0: doesn't face the way it flies
};

struct ShotItem {
    Vec3 dest; // where it floats to, in the camera's space
    Vec3 pos, vel;
    std::int16_t timer;     // frames left
    std::int16_t get_steps; // not 0: taken, flies to the player's sight
    std::uint8_t kind;      // 0 none, else the item + 1
    std::uint8_t player;    // who took it
    std::uint8_t pad[2];
};

struct MonkeyShot {
    Vec3 eye, look_at; // the ride's camera
    Vec3 right, up, ahead;
    std::int32_t ride; // steps along the path
    std::int16_t phase_steps;
    std::uint8_t course;
    std::uint8_t started; // the course + 1, 0 for none
    ShotPhase phase;
    std::uint8_t stopper;  // who took the stop watch
    std::int16_t stop_steps; // the stop watch: everything waits
    std::int16_t wave_next;
    std::int16_t wave_count;
    std::array<std::int16_t, max_shot_waves> wave_lists;
    std::array<std::int32_t, max_shot_waves> wave_steps;
    std::array<std::int32_t, max_shot_waves> wave_ends;
    std::array<Gunner, max_players> gunners;
    std::array<ShotTarget, max_shot_targets> targets;
    std::array<ShotItem, max_shot_items> items;
    std::array<BossAim, max_players> boss_aims;
    ShotBoss boss;
    std::int16_t boss_wait; // after the ride, till the boss
    std::uint8_t boss_on;   // the fight has begun: the camera is the boss's
    std::uint8_t leaving;   // RESULT2: A was pressed, the white fade is on
    // the results' camera: its place on the path in steps, a tenth more each step, and the place of
    // the list it jumped to last (decomp2: sh_camera_result's lbl_15_bss_A7C, lastResult)
    float result_ride;
    std::uint8_t result_place;
    std::uint8_t skip;    // the intro skipped: steps of the fade to black left (decomp2: lbl_15_bss_A30)
    std::uint8_t skipped; // START fades back in (lbl_15_bss_A60)
    std::uint8_t pad2;
    Vec3 intro_eye, intro_look; // the intro's camera, eased in PERF2
    // the intro's gathered balls, each gunner's (decomp2: sh_ball_perf, sh_ball_perf2), and the turn
    // PERF2's look at the last one is made with (sh_camera_perf2's `turn`)
    std::array<Vec3, max_players> intro_pos, intro_vel;
    std::array<std::int16_t, max_players> intro_yaw; // each ape's facing (mot_ape_set_quat_from_vec)
    std::int16_t intro_turn;
    std::int16_t pad3;
};

#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

void start_monkey_shot(World& world); // by World::shot_rules; then back to the menu
void step_shot(World& world, GameData& data);
// the camera's space and the world
Vec3 shot_to_world(const MonkeyShot& shot, Vec3 pos);
Vec3 shot_to_camera(const MonkeyShot& shot, Vec3 pos);
Vec3 shot_vector_to_world(const MonkeyShot& shot, Vec3 v);
// shot_intro.cpp
void gather_shot_balls(MonkeyShot& shot);
void step_shot_intro(World& world, Vec3 path_eye, Vec3 path_look);
void skip_shot_intro(World& world);
// shot_targets.cpp
struct ShotData;
void reset_shot_targets(MonkeyShot& shot);
void step_shot_targets(World& world, const ShotData& waves, const Stage& stage);
void drop_shot_item(World& world, Vec3 pos, int item);
void hit_shot_targets(World& world);
// shot_gun.cpp
void step_gunner(World& world, int player);
void step_shot_items(World& world);
void hurt_gunner(World& world, int player);
// --shot-unhurt, captures only: a hit takes no life, so a script player reaches the boss
extern bool shot_capture_unhurt;
void push_shot_sights(MonkeyShot& shot);
void place_sight(MonkeyShot& shot, int player, int count);
int shot_random(World& world);
float shot_random01(World& world);
bool shot_is_sound(const MonkeyShot& shot);
bool shot_rules_sound(const ShotRules& rules);
int shot_course_stage(int course);
const char* shot_course_name(int course);
// where a point of the camera's space is on the 640x480 screen; false behind the camera
bool shot_on_screen(Vec3 pos, float& x, float& y);
int shot_standings(const World& world, std::array<int, max_players>& order);
