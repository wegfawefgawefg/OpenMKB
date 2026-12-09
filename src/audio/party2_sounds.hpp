#pragma once
// Game 2's own party games' sounds, as one: Monkey Dogfight, Soccer, Boat, Shot, Baseball, Tennis.
#include "audio/baseball_sounds.hpp"
#include "audio/boat_sounds.hpp"
#include "audio/dogfight_sounds.hpp"
#include "audio/shot_sounds.hpp"
#include "audio/soccer_sounds.hpp"
#include "audio/tennis_sounds.hpp"

struct Party2Sounds {
    DogfightSounds dogfight;
    SoccerSounds soccer;
    BoatSounds boat;
    ShotSounds shot;
    BaseballSounds baseball;
    TennisSounds tennis;
};

// after every world step, on one of their screens; `player` is whom this machine's first view follows
void play_party2_sounds(Audio& audio, Party2Sounds& sounds, const World& world, int player);
// leaving the screen `left` for another
void stop_party2_sounds(Audio& audio, Party2Sounds& sounds, Screen left);
