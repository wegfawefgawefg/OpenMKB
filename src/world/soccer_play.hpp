#pragma once
// Monkey Soccer's own functions, shared by its files (src/world/soccer*.cpp).
#include "stage/soccer_data.hpp"
#include "world/soccer.hpp"

inline constexpr float soccer_gravity = 0.006787392f; // a kick's, rising to 0.75 in 15 frames
inline constexpr int soccer_spot_sets = 37;

// soccer.cpp
int soccer_rand(World& world); // 0 .. 0x7FFF
float soccer_rand_float(World& world);
int chara_of(const Soccer& soccer, const SoccerMan& man); // the monkey: 0 AiAi .. 3 Gongon
void sound_pass(World& world, float volume);
void sound_flick(World& world, float volume);
void sound_shot(World& world, float volume);
void sound_touch(World& world, float speed);
void sound_bounce(Soccer& soccer, float volume, int frame);
void sound_tackle(World& world, float volume);
void sound_net(Soccer& soccer, float volume, int frame);
void clear_ball_sounds(Soccer& soccer);
void place_men(World& world, int team);
void play_sound(World& world, SoccerCue cue, int sound);
void queue_sound(Soccer& soccer, int sound, int delay);
void sound_end(World& world, bool jingle);
void clear_sounds(Soccer& soccer);
void reset_match(World& world);

// soccer_ball.cpp
float segment_distance(float x0, float z0, float x1, float z1, float px, float pz);
Quat quat_times(Quat a, Quat b);
Quat quat_unit(Quat q);
Quat roll_spin(float r, Vec3 vel, Vec3 up);
bool soccer_walls(Vec3& pos, float radius, Vec3& dir, float& speed, float bounce, bool reflect, bool ball, bool slide);
bool ball_hits(Vec3& pos, float radius, Vec3& dir, float& speed, float bounce);
bool soccer_blocked(Vec3& pos, Vec3 prev, float radius);
bool dir_at_wall(const Soccer& soccer, Vec3 dir, Vec3& out);
void reset_ball(Soccer& soccer);
void kick_to(World& world, Vec3 from, Vec3 to, float height, int frames, float gravity);
void kick_ball(World& world, float speed, float vy, Vec3 dir, Vec3 from, float gravity);
void ball_at(Soccer& soccer, Vec3 pos);
Vec3 ball_in(const Soccer& soccer, float n);
void move_ball(Soccer& soccer);

// soccer_plan.cpp
Vec3 spot_of(const Soccer& soccer, int team, int i);
std::uint8_t kickoff_spots_of(const Soccer& soccer, int team);
std::uint8_t receive_spots_of(const Soccer& soccer, int team);
SoccerDir face_dir(Vec3 from, Vec3 to);
void request_kick(World& world, int player, int target, int kind, Vec3 from, Vec3 to, float height, int frames,
                  float gravity);
void push_ball(World& world, const SoccerMan& man, float x, float z);
int meet_ball(Soccer& soccer, SoccerMan& man, float speed, Vec3& vel);
bool dribble_pos(const Soccer& soccer, Vec3& out, const SoccerMan& man, bool next);
int reach_ball_beside(const Soccer& soccer, Vec3 pos, float speed, Vec3& vel, Vec3& dest, Vec3 ofs);
bool runs_by_pad(const Soccer& soccer, const SoccerMan& man);
void think(World& world);
void plan_restart(World& world);
bool turns_ball(Soccer& soccer, SoccerMan& man);
void plan_dests(World& world);
void goal_detours(Soccer& soccer);
int first_to_ball(Soccer& soccer, int start, int end, const std::array<Vec3, soccer_men>& places);

// soccer_show.cpp
int soccer_winner(const Soccer& soccer);
bool skip_pressed(Soccer& soccer, int team);
void perform_place(World& world, int scorer);
void versus_init(World& world);
void versus_main(World& world);
void replay_init(World& world);
void replay_main(World& world);
void perform_init(World& world);
void perform_main(World& world);
void gameover_init(World& world);
void gameover_main(World& world);
void ver_restart_main(World& world);
void commend_main(World& world);

// soccer_pk.cpp
void pk_reset(World& world);
void pk_keep(World& world, SoccerMan& man);
void pk_kick(World& world, SoccerMan& man);
void pk_coin_init(World& world);
void pk_coin_main(World& world);
void pk_restart_main(World& world);
void pk_init(World& world);
void pk_main(World& world);

// soccer_cursor.cpp
SoccerPad& pad_of(Soccer& soccer, const SoccerMan& man);
const SoccerPad& pad_of(const Soccer& soccer, const SoccerMan& man);
void pick_cursors(World& world);
void read_pads(World& world);
void change_tactics(Soccer& soccer);
void hand_out_men(World& world);

// soccer_run.cpp
bool run_to_ball(Soccer& soccer, SoccerMan& man, float speed, Vec3& to_ball, Vec3 dir);
int steer(SoccerMan& man, Vec3& vel, Vec3 target, float max_speed, std::uint8_t mode);
void touch_ball(World& world, SoccerMan& man);
bool in_wall(Vec3 place);
bool wall_behind(const Soccer& soccer, Vec3 dir);
void flick_ball(World& world, SoccerMan& man, Vec3 dir);
void dribble(World& world, SoccerMan& man);
void turn(SoccerMan& man, float x, float z);

// soccer_kick.cpp
void pass(World& world, SoccerMan& man);
void receive(World& world, SoccerMan& man);
void shoot(World& world, SoccerMan& man);

// soccer_cpu.cpp
void cpu_pad(World& world, SoccerPad& pad, int team);
bool soccer_team_at(const Soccer& soccer, Vec3 pos, int team, float radius);

// soccer_men.cpp
void defend(World& world, SoccerMan& man);
void keep_goal(World& world, SoccerMan& man);
void run_players(World& world);
void start_frame(Soccer& soccer);
void do_kick(World& world);
void part_players(Soccer& soccer);
void move_players(Soccer& soccer);
void run_motions(Soccer& soccer, const SoccerMotions& motions);
bool in_motion(const SoccerMan& man, int scene, int state);
void show_men(World& world, const Stage& stage);
