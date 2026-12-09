#pragma once
// What game 2's party games' sounds share: where a sound is heard from (louder near the camera,
// panned by which way it is from where the camera looks), loops kept on or off, lines said a while
// after what they are about, and what the world says once while it is so.
#include "audio/audio.hpp"
#include "math/vec.hpp"

#include <cstdint>
#include <vector>

inline constexpr int sound2_full = 127; // game 2's: SoundArgs::volume 0 is this

struct SoundPlace {
    int volume; // 0 to 127: full at the camera, nothing 100 away
    int pan;    // -64 left to 63 right
};

SoundPlace sound_place(Vec3 eye, Vec3 look_at, Vec3 pos);
// the same from a player's camera; full and in the middle for none
SoundPlace sound_place_for(const World& world, int player, Vec3 pos);
// args at that place
SoundArgs sound_args_at(const World& world, int player, Vec3 pos, SoundArgs args = {});

// once for a world state that lasts a step: not again when the same step is stepped again
bool sound_first_time(std::uint32_t& last, std::uint32_t tick);
// a loop that should be on or off
void sound_keep(Audio& audio, Voice& voice, bool on, SoundId id, const SoundArgs& args = {});
void sound_stop(Audio& audio, Voice& voice);

struct LaterSound {
    std::uint32_t tick;
    SoundId id;
    SoundArgs args;
};
// plays those due by `tick`
void play_later_sounds(Audio& audio, std::vector<LaterSound>& later, std::uint32_t tick);
