#pragma once
// Monkey Shot's bosses at the end of the ride: the spider (kumo, Jungle Wars), the octopus (tako, Ocean Attack)
// and the lion (leo, Planet Monkeys), on their skeletons. decomp2: shooting_boss.c
#include "world/shot_skeleton.hpp"

#include <array>
#include <cstdint>

struct World;
struct ShotData;

inline constexpr int boss_part_count = 9;
inline constexpr int boss_shot_count = 24;
inline constexpr int boss_bubble_slots = 8;
inline constexpr int boss_wait_steps = 300;  // decomp2: sh_start_boss: 5 seconds after the ride
inline constexpr int boss_goal_wait = 300;   // and after the boss is done
inline constexpr int shot_goal_steps = 600;  // decomp2: SH_STATE_GOAL, 10 seconds
inline constexpr int boss_coli_none = -1;

enum BossType : std::uint8_t { boss_kumo, boss_leo, boss_tako };

enum BossState : std::uint8_t {
    bst_kumo_blink,
    bst_kumo_walk,
    bst_kumo_back_walk,
    bst_kumo_jump,
    bst_kumo_expand,
    bst_dead,
    bst_leo_tail_blink,
    bst_leo_damage,
    bst_leo_close,
    bst_leo_close_blink,
    bst_leo_open,
    bst_tako_in,
    bst_tako_1_out, // 12-18: an earlier fight nothing leads to
    bst_tako_1_blink,
    bst_tako_1_shot,
    bst_15,
    bst_tako_4_blink,
    bst_tako_4_even,
    bst_tako_4_odd,
    bst_tako_4_out,
    bst_tako_3_out,
    bst_tako_3_blink,
    bst_tako_5_swim,
    bst_tako_stretch,
    bst_states,
    bst_none = 0xFF
};

enum BossCamMode : std::uint8_t {
    bcam_front,
    bcam_right,
    bcam_back,
    bcam_left,
    bcam_above,
    bcam_leo,
    bcam_tako,
    bcam_away,
    bcam_stay_look,
    bcam_stay,
    bcam_modes
};

#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic error "-Wpadded"
#endif

// something of the boss that can be shot: kumo's eyes, tako's arms and head, leo's eyes
struct BossPart {
    Vec3 pos;  // kumo's eye on the head; a fallen arm's drift
    Vec3 fall; // unk1C: a dead arm drifts this way
    Vec3 dir;  // it can be hit from where this faces
    Mtx mtx;   // kumo's eye on the head
    float scale; // a new eye of leo's grows to 1
    std::int16_t life, max_life;
    std::int16_t flash; // frames of blinking after a hit
    std::uint8_t on;
    std::int8_t state; // leo: lives left after this one
    std::uint8_t bone_count;
    std::uint8_t model; // kumo's eye's model (dead: + 1)
    std::array<std::uint8_t, 7> bones;
    std::uint8_t pad[3];
};

struct BossShot {
    Vec3 pos, prev_pos; // kind 0: in the camera's space; a bubble in the world
    Vec3 target;        // where it is to arrive, in the camera's space
    Vec3 vel;
    Quat quat;
    float radius, scale;
    std::int32_t time, max_time; // frames until it hits
    std::int16_t rot;
    std::int16_t charge; // a bubble's glow grows back after it fires
    std::uint8_t on;
    std::uint8_t drift;   // it keeps some of the speed it left with
    std::uint8_t player;  // whom it flies at
    std::uint8_t kind;    // 1: leo's bubble
    std::uint8_t slot;    // a bubble's place round leo
    std::uint8_t out_timer;
    std::uint8_t to_fire;
    std::uint8_t model;   // in the course's models
};

struct BossTurn {
    Vec3 vel, dir, push;
};

struct ShotBoss {
    Mtx place; // mtx: where it stands
    Vec3 pos, dir, vel, spin; // spin: unk34
    Quat quat, quat_vel;      // tako's
    Vec3 aim, center, head_pos, head_dir, tail_pos, tail_dir;
    std::array<Vec3, 8> arm_pos, arm_dir;
    BossTurn head, neck;
    Vec3 eye, look, new_eye, new_look; // the camera: eye and direction, pulled to the new ones
    Vec3 cam_spot;      // lbl_15_bss_2C8E8: leo's camera's place
    Vec3 last_place;    // lbl_15_bss_2C8F8
    Vec3 spiral_axis;   // lbl_15_bss_2C904: tako's death spiral
    Vec3 spiral_center; // lbl_15_bss_2C910
    std::array<Vec3, boss_bubble_slots> bubble_spots; // lbl_15_bss_2C928
    float motion_speed;
    float glow; // unk178: leo's tail glow
    float sway[2];
    std::int32_t timer;      // in this state
    std::int32_t fight;      // unkC: steps since the fight began
    std::int32_t blast;      // lbl_15_bss_2C8F4: the glow before the explosion; 10000 exploded
    std::int32_t cam_steps;  // lbl_15_bss_2C988
    BossMotion motion;
    std::array<BossPart, boss_part_count> parts;
    std::array<BossShot, boss_shot_count> shots;
    std::int16_t sway_angle;  // lbl_15_bss_2C920
    std::int16_t leo_speed;   // lbl_15_bss_2C922
    std::int16_t leo_angle;   // lbl_15_bss_2C924
    std::int16_t spin_steps;  // lbl_15_bss_2C91E
    std::int16_t eye_model, eye_model2; // leo's mane
    std::int16_t blend;
    std::int16_t head_timer;
    std::uint8_t type;       // BossType
    std::uint8_t state;      // BossState, bst_none before the first
    std::uint8_t prev_state;
    std::uint8_t next_state;
    std::uint8_t players;    // with lives and bullets
    std::uint8_t arm;        // tako: the head's part (8)
    std::uint8_t cam_mode;   // BossCamMode
    std::uint8_t eyes_seen;  // lbl_15_data_51894: eyes left when it last fired for one
    std::uint8_t arms_dead;  // lbl_15_bss_2C91D
    std::uint8_t head_state; // tako's head: 0 whole, 1 cracked, 2 breaking, 3 gone
    std::uint8_t face_shown;
    std::uint8_t fire_pattern;
    std::int8_t fire_start, fire_timer;
    std::int16_t fire_count, fire_left;
    std::int8_t fire_from; // 0 head, 1 tail, 2-9 an arm, 10 and 11 every other arm
    std::int8_t mouth;     // kumo: how far its mouth is open
    std::uint8_t shake;    // frames of the camera's shake
    std::uint8_t done;     // the goal has been asked for
    std::int16_t goal_steps; // till the goal
};

// what a gunner's sight is on, of the boss: decomp2: lbl_15_bss_1ED30, lbl_15_bss_20000
struct BossAim {
    Vec3 pos;
    Vec3 hit_pos; // unk178: where it hit
    float radius;
    float best;          // unk16C: how far from the sight
    std::int16_t coli;   // which sphere, boss_coli_none for none
    std::uint8_t hit;    // lbl_15_bss_564: one of its shots has hit this step
    std::uint8_t result; // unk174: 1 a weak point, 2 bounced off
};

#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

// decomp2: sh_boss_init
void start_boss(World& world, const ShotData& data);
// decomp2: sh_boss_main, sh_boss_motion_main
void step_boss(World& world, const ShotData& data);
bool boss_is_sound(const ShotBoss& boss);
// decomp2: sh_boss_is_dead
bool boss_dead(const ShotBoss& boss);
// shot_boss_fire.cpp. decomp2: sh_boss_fire, sh_boss_fire_main, sh_boss_shots_main, sh_boss_colis_main
void boss_fire(ShotBoss& boss);
void boss_fire_main(World& world);
void boss_shots_main(World& world);
void boss_colis_main(World& world, const ShotData& data, const std::vector<Mtx>& bones);
// shot_boss_camera.cpp. decomp2: sh_boss_camera, sh_boss_dead
void boss_camera(World& world);
void boss_dead_init(World& world, const ShotData& data);
void boss_dead(World& world, const ShotData& data);
// the bone of a part's first model in the skeleton's parts table, for the view and the hit spheres
const ShotSkeleton& boss_skeleton(const ShotData& data, int course);
// decomp2: sh_leo_eyes_state: the most lives any eye has left
int leo_eyes_state(const ShotBoss& boss);
