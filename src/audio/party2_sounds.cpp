#include "audio/party2_sounds.hpp"

void play_party2_sounds(Audio& audio, Party2Sounds& sounds, const World& world, int player) {
    switch (world.screen) {
    case Screen::dogfight:
        play_dogfight_sounds(audio, sounds.dogfight, world, player);
        break;
    case Screen::soccer:
        play_soccer_sounds(audio, sounds.soccer, world);
        break;
    case Screen::boat:
        play_boat_sounds(audio, sounds.boat, world, player);
        break;
    case Screen::shot:
        play_shot_sounds(audio, sounds.shot, world, player);
        break;
    case Screen::baseball:
        play_baseball_sounds(audio, sounds.baseball, world);
        break;
    case Screen::tennis:
        play_tennis_sounds(audio, sounds.tennis, world);
        break;
    default:
        break;
    }
}

void stop_party2_sounds(Audio& audio, Party2Sounds& sounds, Screen left) {
    switch (left) {
    case Screen::dogfight:
        stop_dogfight_sounds(audio, sounds.dogfight);
        break;
    case Screen::soccer:
        stop_soccer_sounds(sounds.soccer);
        break;
    case Screen::boat:
        stop_boat_sounds(audio, sounds.boat);
        break;
    case Screen::shot:
        stop_shot_sounds(audio, sounds.shot);
        break;
    case Screen::baseball:
        stop_baseball_sounds(audio, sounds.baseball);
        break;
    case Screen::tennis:
        stop_tennis_sounds(sounds.tennis);
        break;
    default:
        break;
    }
}
