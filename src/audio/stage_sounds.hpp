#pragma once
// What a stage sounds like: its song, the announcer, the balls.
#include "audio/audio.hpp"
#include "world/world.hpp"

// game 2's world's song, by its theme. decomp2: g_bgm_id_lookup_table
int stage2_song(int theme);
// the balls alone: hitting things, rolling
void play_ball_sounds(Audio& audio, const World& world);
// after every world step; `background` picks the song, unless `song` names one of the game's own
// `attract`: the title's attract loop, which never runs the game's goal (no GOAL call, 8)
void play_stage_sounds(Audio& audio, const World& world, int background, int song = -1, bool attract = false);
// the fall-out replays' cry again, once the replayed ball drops: `wait` keeps the count between steps
void play_fall_replay_sounds(Audio& audio, int& wait, const World& world, const World& shown, int ball);
// a ball hitting something, so much louder than usual
void play_hit(Audio& audio, const World& world, const Ball& ball, int volume);
