#pragma once
// What the ending's files share (ending.cpp, ending_scenes.cpp, ending_actors.cpp).
#include "stage/ending_data.hpp"
#include "world/world.hpp"

int ending_rand(World& world);             // decomp: rand() & 0x7FFF
float ending_rand_float(World& world);     // decomp: RAND_FLOAT
void ending_sound(World& world, int id);   // decomp: u_play_sound_0, an id: the leader's monkey's voice
void ending_row(World& world, int row);    // decomp: SoundReq, a row: that one monkey's voice

void advanced_intro_init(World& world);
void advanced_intro(World& world, const EndingMotions& motions);
void advanced_dialogue_init(World& world);
void advanced_end_init(World& world);
void advanced_end(World& world, const EndingMotions& motions);
void expert_intro_init(World& world);
void expert_intro(World& world);
void expert_dialogue_init(World& world);
void expert_dialogue_eye(World& world);
void expert_fall_banana_init(World& world);
void expert_fall_banana(World& world);
void expert_house_init(World& world);
void expert_house(World& world);
void expert_walk_in_init(World& world);
void expert_walk_in(World& world);
void expert_break_in_init(World& world);
void expert_break_in(World& world);
void expert_end_init(World& world);
void expert_end(World& world);
void expert_camera_init(World& world, bool gorilla);
void expert_gorilla_camera(World& world);
void expert_ape_camera(World& world);
// decomp: ending_hgate_start, the house falling `fall` steps
void start_ending_gate(World& world, int fall);

// the monkeys move (decomp: ending_chara_main), then their motions (ending_ape_thread)
void step_ending_actors(World& world, const Stage& stage);
void animate_ending_actors(World& world, const EndingMotions& motions);
// decomp: ending_hgate_main (ending_house.cpp)
void step_ending_gate(World& world);
// the frames of what it is in; 0 if nothing
int ending_frames(const EndingMotions& motions, const EndingActor& actor);
// the leader's: what they play as and their ball's colour
int ending_monkey(const World& world);
int ending_ball(const World& world);
void ending_set_actor(Ending& ending, int i, int monkey);
