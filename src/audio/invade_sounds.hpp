#pragma once
// The invasion's sounds: our own, CC0 pieces and synthesis, in assets/sounds/invade (its CREDITS.txt), played
// over the game's own on the world's invasion cues.
#include "audio/audio.hpp"
#include "world/world.hpp"

enum InvadeSound { invade_sound_invaded, invade_sound_phantom, invade_sound_died, invade_sound_defeated, invade_sound_count };

struct InvadeSounds {
    std::array<BankSample, invade_sound_count> samples;
};

// from the assets beside the game; one that isn't there stays silent
void load_invade_sounds(InvadeSounds& sounds);
// `invader_here`: the invader plays at this machine
void play_invade_sounds(Audio& audio, const InvadeSounds& sounds, const World& seen, bool invader_here);
// the music under YOU DIED, 0-1
float invade_music_level(const World& seen, bool invader_here);
// this machine lost the invasion
bool invasion_lost_here(const World& seen, bool invader_here);
