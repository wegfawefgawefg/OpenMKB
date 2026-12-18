#include "audio/commend_sounds.hpp"

#include "audio/sound_ids.hpp"

static constexpr int commend_song = 49; // hyosho
static constexpr int commend_song1 = 64; // hyo: mini_commend_init's u_play_music(0x40, 0)

void play_commend_sounds(Audio& audio, const World& world, std::span<const std::array<int, 2>> voices,
                         std::span<const FireworkSound> fireworks) {
    // game 1's: its song, and its own bank's fanfare, words and voices (the same numbers)
    if (world.commend.flags & commend_game_one) {
        audio_music(audio, Game::one, commend_song1, 0.5f);
        for (int i = 0; i < world.cue_count; ++i) {
            if (world.cues[i].kind == CueKind::commend) {
                audio_play(audio, sound1(world.cues[i].value & 0xFFF));
            }
        }
        for (const std::array<int, 2>& voice : voices) {
            SoundArgs args;
            args.monkey = voice[1];
            audio_play(audio, sound1(voice[0]), args);
        }
        for (const FireworkSound& sound : fireworks) {
            SoundArgs args;
            args.volume = sound.volume;
            args.pan = sound.pan;
            args.pitch = sound.pitch;
            audio_play(audio, sound1(sound.id), args);
        }
        return;
    }
    // decomp2: mini_commend_init plays hyosho (play_track_and_fade_out_other_tracks(0x31, 30, 100)); Soccer's
    // lineup (fn_1_E4DFC) plays none, so the match's song goes on
    if (world.screen != Screen::soccer) {
        audio_music(audio, Game::two, commend_song, 0.5f);
    }
    for (int i = 0; i < world.cue_count; ++i) {
        if (world.cues[i].kind == CueKind::commend) {
            const int value = world.cues[i].value;
            const int id = value & 0xFFF;
            audio_play(audio, (value & commend_cue_tennis)     ? sound_tennis(id)
                              : (value & commend_cue_baseball) ? sound_bball(id)
                                                               : sound2(id));
        }
    }
    for (const std::array<int, 2>& voice : voices) {
        SoundArgs args;
        args.monkey = voice[1];
        audio_play(audio, sound2(voice[0]), args);
    }
    for (const FireworkSound& sound : fireworks) {
        SoundArgs args;
        args.volume = sound.volume;
        args.pan = sound.pan;
        args.pitch = sound.pitch;
        audio_play(audio, sound2(sound.id), args);
    }
}
