// Monkey Golf 2's sounds: game 2's ids from its bank, the calls by the score against the hole's par.
// decomp2: mini_golf.c golf_main (CHEER_SOUND, golf_voice_sound), mini_golf_2.c golf_camera_func,
// mini_golf_6.c golf_ape_reaction
#include "audio/golf_sounds.hpp"

#include "audio/sound_ids.hpp"

static void play_jingle2(Audio& audio, int left, SoundArgs args) {
    args.pan = -64;
    audio_play(audio, sound2(left), args);
    args.pan = 63;
    audio_play(audio, sound2(left + 1), args);
}

// strokes against par; a hole in one is -10
static int vs_par(const World& world, int player) {
    const int took = world.golf.golfers[player].strokes[world.golf.hole];
    return took == 1 ? -10 : took - hole_par(world.golf, world.golf.hole);
}

static bool gave_up(const World& world, int player) {
    return world.golf.golfers[player].state == GolferState::gave_up;
}

// decomp2: CHEER_SOUND
static int cheer(int score) {
    switch (score) {
    case -10:
        return 0x1D5;
    case -3:
        return 0x2E7;
    case -2:
        return 0x2E8;
    case -1:
        return 0x1D2;
    case 0:
        return 0x1D9;
    case 1:
        return 0x1D3;
    case 2:
        return 0x3EB;
    default:
        return 0x1DA;
    }
}

// decomp2: golf_voice_sound
static int voice(int score) {
    return score == -10 || score == -3 ? 0x130 : score == -2 || score == -1 ? 0x12F : score == 0 ? 0x12E : 0x12C;
}

// decomp2: golf_main, holedFrames == 25
static int tune(int score) {
    return score == -10 ? 0x146 : score == -1 ? 0x13E : score == 0 ? 0x14A : score < -1 ? 0 : 0x140;
}

void play_golf_cue2(Audio& audio, const World& world, const Cue& cue, int player) {
    const int who = cue.player;
    const Golfer& golfer = world.golf.golfers[who];
    const bool own = who == player;
    SoundArgs args;
    args.player = who;
    args.monkey = world.players[who].monkey;
    args.volume = own ? 0 : -20;
    const int club = golfer.club;
    const int score = vs_par(world, who);
    const auto play = [&](int id) { audio_play(audio, sound2(id), args); };
    switch (static_cast<GolfCue>(cue.value)) {
    case GolfCue::start:
        play(0xC4);
        break;
    case GolfCue::turn:
        if (own) {
            play(0x1E);
        }
        break;
    case GolfCue::club:
        if (own) {
            play(0x112);
        }
        break;
    case GolfCue::look:
        play(0x10C);
        break;
    case GolfCue::look_back:
        play(0x10D);
        break;
    case GolfCue::back:
        play(0x119);
        break;
    case GolfCue::press:
        play(0x339);
        break;
    case GolfCue::full:
        play(0x339);
        play(0xA);
        play(0x12D);
        break;
    case GolfCue::shout: // decomp2: golf_ape_reaction, the hit
        play(club < 3 ? 0xBF : club < 12 ? 0xCC : 0xCD);
        break;
    case GolfCue::hit:
        play(golfer.set_power >= 1.0f ? 0x20 : 0x1F);
        break;
    case GolfCue::nice:
        play(0x38B);
        if (club < 3 && golfer.set_power > 0.8f) {
            play(0x368);
        }
        break;
    case GolfCue::roll:
        play(0xBC);
        break;
    case GolfCue::at_cup:
        play(0xB7);
        break;
    case GolfCue::out:
        play(0x51);
        play(0x15);
        break;
    case GolfCue::out_call:
        play(0x1D8);
        break;
    case GolfCue::out_crowd:
        play(0xC5);
        break;
    case GolfCue::out_tune:
        play_jingle2(audio, 0x148, args);
        break;
    case GolfCue::close:
        play(0xCF);
        break;
    case GolfCue::past:
        play(0xD0);
        break;
    case GolfCue::good:
        play(0x1D6);
        break;
    case GolfCue::holed:
        play(gave_up(world, who) ? 0x1D4 : cheer(score));
        // decomp2: golf_main, holedFrames 1: an eagle or albatross starts golf_eagle (89) at 100 over the song
        if (!gave_up(world, who) && (score == -2 || score == -3)) {
            audio_song2_over(audio, 89);
        }
        break;
    case GolfCue::holed_voice:
        play(gave_up(world, who) ? 0x12C : voice(score));
        break;
    case GolfCue::holed_crowd:
        play(!gave_up(world, who) && score <= 0 ? 0xC6 : 0xC5);
        break;
    case GolfCue::holed_tune:
        if (gave_up(world, who)) {
            play_jingle2(audio, 0x142, args);
        } else if (tune(score) != 0) {
            play_jingle2(audio, tune(score), args);
        }
        break;
    case GolfCue::knock:
        play(0x18);
        break;
    case GolfCue::fly_off:
        play(0x126);
        break;
    case GolfCue::match_won:
        play(0x1F5);
        break;
    case GolfCue::hole:
    case GolfCue::gauge:
    case GolfCue::card:
    case GolfCue::results:
    case GolfCue::count:
        break;
    }
}
