#include "audio/invade_sounds.hpp"

#include "audio/audio_log.hpp"

#include <SDL3/SDL.h>
#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <string>

namespace fs = std::filesystem;

static const char* const sound_names[invade_sound_count] = {"invaded.wav", "phantom.wav", "you-died.wav",
                                                            "defeated.wav"};

// a mono 16-bit WAV into a sample the mixer reads: a frame of silence before, three after
static void load_wav(const fs::path& path, BankSample& sample) {
    SDL_AudioSpec spec{};
    Uint8* bytes = nullptr;
    Uint32 length = 0;
    if (!SDL_LoadWAV(path.string().c_str(), &spec, &bytes, &length)) {
        SDL_Log("invade sounds: %s", SDL_GetError());
        return;
    }
    if (spec.format == SDL_AUDIO_S16 && spec.channels == 1) {
        const int frames = static_cast<int>(length / 2);
        sample.rate = spec.freq;
        sample.frames = frames;
        sample.pcm.assign(static_cast<std::size_t>(frames) + 4, 0);
        SDL_memcpy(sample.pcm.data() + 1, bytes, static_cast<std::size_t>(frames) * 2);
        // the clips are quiet beside the game's music: up to just under full
        int peak = 1;
        for (const std::int16_t value : sample.pcm) {
            peak = std::max(peak, std::abs(static_cast<int>(value)));
        }
        const float gain = std::min(29000.0f / static_cast<float>(peak), 4.0f);
        for (std::int16_t& value : sample.pcm) {
            value = static_cast<std::int16_t>(static_cast<float>(value) * gain);
        }
    }
    SDL_free(bytes);
}

void load_invade_sounds(InvadeSounds& sounds) {
    const char* base = SDL_GetBasePath();
    if (!base) {
        return;
    }
    // beside the game, or in the checkout above its build folder
    for (const fs::path& folder : {fs::path(base) / "assets/sounds/invade", fs::path(base) / "../assets/sounds/invade"}) {
        std::error_code error;
        if (!fs::exists(folder / sound_names[0], error)) {
            continue;
        }
        for (int i = 0; i < invade_sound_count; ++i) {
            load_wav(folder / sound_names[i], sounds.samples[static_cast<std::size_t>(i)]);
        }
        return;
    }
}

bool invasion_lost_here(const World& seen, bool invader_here) {
    const Invasion& invasion = seen.invasion;
    if (invasion.phase != InvasionPhase::over && invasion.phase != InvasionPhase::leaving) {
        return false;
    }
    return invader_here ? invasion.end == InvasionEnd::hosts_won : invasion.end == InvasionEnd::invader_won;
}

float invade_music_level(const World& seen, bool invader_here) {
    // the music steps back for the banner's sting and the cards'
    const Invasion& invasion = seen.invasion;
    const bool banner = (invasion.phase == InvasionPhase::arriving && invasion.steps >= invasion_arrive_steps / 2) ||
                        (invasion.phase == InvasionPhase::on && invasion.steps < 120);
    if (invasion.phase == InvasionPhase::over) {
        return invasion_lost_here(seen, invader_here) ? 0.3f : 0.4f;
    }
    return banner ? 0.4f : 1.0f;
}

void play_invade_sounds(Audio& audio, const InvadeSounds& sounds, const World& seen, bool invader_here) {
    const auto play = [&](InvadeSound sound, float volume) {
        audio_log("invade sound %s starts", sound_names[sound]);
        audio_play_sample(audio, sounds.samples[static_cast<std::size_t>(sound)], Bus::effects, volume);
    };
    for (int i = 0; i < seen.cue_count; ++i) {
        const Cue& cue = seen.cues[i];
        if (cue.kind != CueKind::invasion) {
            continue;
        }
        switch (cue.value) {
        case invasion_arrive:
        case invasion_leave:
            play(invade_sound_phantom, 0.8f);
            break;
        case invasion_banner:
            play(invade_sound_invaded, 1.0f);
            break;
        case invasion_hosts_won:
            play(invader_here ? invade_sound_died : invade_sound_defeated, 1.0f);
            break;
        case invasion_invader_won:
            play(invader_here ? invade_sound_defeated : invade_sound_died, 1.0f);
            break;
        default:
            break;
        }
    }
}
