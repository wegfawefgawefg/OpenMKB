// The mix, on the device's thread: every sound, then the music.
#include "audio/audio.hpp"
#include "audio/audio_log.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

constexpr int mix_block = 256; // frames between looks at the volumes

// decomp: musyx_vol_tab, as a curve: what the hardware makes of a volume, 0-1
static float volume_gain(float volume) {
    const float v = std::clamp(volume, 0.0f, 1.0f);
    return v <= 0.0f ? 0.0f : std::pow(v, 2.11f + 0.26f * v);
}

// decomp: CalcBus. An ear's share of a sound off to one side: -1 is the far one
static float pan_gain(float side) {
    return side >= 0.0f ? 0.7079f + (1.0f - 0.7079f) * side : 0.7079f * (1.0f + side);
}

// between b and c, with the frames either side
static float between(float a, float b, float c, float d, float t) {
    const float slope_b = (c - a) * 0.5f;
    const float slope_c = (d - b) * 0.5f;
    const float square = 3.0f * (c - b) - 2.0f * slope_b - slope_c;
    const float cube = 2.0f * (b - c) + slope_b + slope_c;
    return b + t * (slope_b + t * (square + t * cube));
}

static void mix_sound(Audio& audio, PlayingSound& sound, float* out, int frames) {
    const BankSample& sample = *sound.sample;
    // both games play effects at 90 of 100
    // a jingle's side is at its song's own level, as the songs are (mix_stream)
    const float gain = (sound.song ? sound.volume * sound.level : volume_gain(sound.volume * sound.level * 0.9f)) *
                       audio.bus_volume[static_cast<int>(sound.bus)] / 32768.0f;
    const float left = gain * pan_gain(-sound.pan);
    const float right = gain * pan_gain(sound.pan);
    if (!sound.mixed) {
        sound.left = left;
        sound.right = right;
        sound.mixed = true;
    }
    const float left_step = (left - sound.left) / static_cast<float>(frames);
    const float right_step = (right - sound.right) / static_cast<float>(frames);
    const double step = static_cast<double>(sound.step) * sound.pitch;
    for (int i = 0; i < frames; ++i) {
        sound.left += left_step;
        sound.right += right_step;
        const int at = static_cast<int>(sound.at);
        const std::int16_t* pcm = &sample.pcm[at];
        const float value =
            sound.fade * between(pcm[0], pcm[1], pcm[2], pcm[3], static_cast<float>(sound.at - at));
        out[i * 2] += value * sound.left;
        out[i * 2 + 1] += value * sound.right;
        sound.at += step;
        while (sound.at >= sample.frames && sample.loop_frames > 0) {
            sound.at -= sample.loop_frames;
        }
        sound.fade += sound.fade_step;
        if (sound.at >= sample.frames || sound.fade <= 0.0f) {
            sound = {};
            return;
        }
    }
}

static bool holds_song(const MusicStream& stream, Game game, int track) {
    return stream.ready && stream.track != no_track && stream.game == game && stream.track == track;
}

// Crossing over: the stream with the song asked for fades in, the other out. A newly opened one
// starts at nothing, unless there was nothing before
static void cross_songs(MusicState& music) {
    MusicStream& old = music.streams[music.now];
    MusicStream& next = music.streams[1 - music.now];
    if (!holds_song(old, music.game, music.track) && holds_song(next, music.game, music.track)) {
        if (next.fresh) {
            next.fade = old.track == no_track ? 1.0f : 0.0f;
            next.fresh = false;
        }
        music.now = 1 - music.now;
    }
    MusicStream& heard = music.streams[music.now];
    MusicStream& other = music.streams[1 - music.now];
    heard.fade_step = holds_song(heard, music.game, music.track) ? music.cross_step : -music.cross_step;
    heard.least = 0;
    if (!other.fresh) {
        other.fade_step = music.under_step > 0 ? -music.under_step : -music.cross_step;
        other.least = music.under;
    }
}

// goes over to the next song once this one has faded out or ended
static void change_song(MusicState& music) {
    if (music.cross) {
        cross_songs(music);
        return;
    }
    MusicStream& old = music.streams[music.now];
    MusicStream& next = music.streams[1 - music.now];
    const bool over = old.track == no_track || old.fade <= 0.0f ||
                      (old.ended && old.at >= static_cast<double>(old.written));
    if (!over || music.prepared != music.asked || !next.ready || !next.fresh) {
        return;
    }
    old.ready = false;
    old.track = no_track;
    next.fade = 1.0f;
    next.fade_step = 0.0f;
    next.fresh = false;
    music.now = 1 - music.now;
}

static float ring_sample(const MusicStream& stream, std::int64_t frame, int side) {
    if (frame < 0 || frame >= static_cast<std::int64_t>(stream.written)) {
        return 0.0f;
    }
    return stream.ring[(static_cast<std::uint64_t>(frame) % music_ring_frames) * 2 +
                       static_cast<std::size_t>(side)];
}

// one stream into the mix, each frame at its level; false once it has ended
static bool mix_stream(Audio& audio, MusicStream& stream, const float* levels, float* out, int frames) {
    const float gain = stream.volume * audio.bus_volume[static_cast<int>(Bus::music)] / 32768.0f;
    const double step = static_cast<double>(stream.rate) / mix_rate;
    const double last = static_cast<double>(stream.written) - (stream.ended ? 0.0 : 3.0);
    if (stream.fade <= 0.0f && stream.fade_step <= 0.0f && stream.least <= 0.0f) {
        // unheard, it plays on
        stream.at = std::min(last, stream.at + step * frames);
        return !(stream.ended && stream.at >= last);
    }
    for (int i = 0; i < frames && stream.at < last; ++i) {
        stream.fade = std::clamp(stream.fade + stream.fade_step, 0.0f, 1.0f);
        const float fade = std::max(stream.least, stream.fade * stream.fade * (3.0f - 2.0f * stream.fade));
        const std::int64_t at = static_cast<std::int64_t>(stream.at);
        const float t = static_cast<float>(stream.at - static_cast<double>(at));
        for (int side = 0; side < 2; ++side) {
            const float value = t == 0.0f ? ring_sample(stream, at, side)
                                          : between(ring_sample(stream, at - 1, side),
                                                    ring_sample(stream, at, side),
                                                    ring_sample(stream, at + 1, side),
                                                    ring_sample(stream, at + 2, side), t);
            out[i * 2 + side] += value * gain * fade * levels[i];
        }
        stream.at += step;
    }
    return !(stream.ended && stream.at >= last);
}

static void mix_songs(Audio& audio, float* out, int frames) {
    MusicState& music = audio.music;
    change_song(music);
    float levels[mix_block];
    for (int i = 0; i < frames; ++i) {
        if (music.level_step != 0.0f) {
            music.level += music.level_step;
            if ((music.level_step > 0.0f) == (music.level >= music.level_target)) {
                music.level = music.level_target;
                music.level_step = 0.0f;
            }
        }
        if (music.duck_step != 0.0f) {
            music.duck += music.duck_step;
            if ((music.duck_step > 0.0f) == (music.duck >= music.duck_target)) {
                music.duck = music.duck_target;
                music.duck_step = 0.0f;
            }
        }
        levels[i] = music.level * music.duck;
    }
    // the one before, crossing over or unheard
    MusicStream& other = music.streams[1 - music.now];
    if (other.ready && !other.fresh && other.track != no_track && !mix_stream(audio, other, levels, out, frames)) {
        other.ready = false;
        other.track = no_track;
    }
    MusicStream& stream = music.streams[music.now];
    if (stream.track == no_track) {
        return;
    }
    // over: a song that plays once (a jingle) stays over while it is still the one asked for, as the
    // original's port is freed and nothing asks again; only another song (or none) starts anything.
    // It went back to none here, and the next frame's same ask played it again and again
    // Its stream is free again: a crossing over to a song the other stream holds makes this one the spare,
    // and the worker waits for a spare still heard to fade out, which an ended one never does. Every song
    // after that went unheard (the menu's past its intro, the party games')
    if (!mix_stream(audio, stream, levels, out, frames)) {
        audio_log("music %d is over", stream.track);
        stream.track = no_track;
        stream.ready = false;
    }
}

// the songs, and how loud they came out, for what moves to them (the music page's monkeys)
static void mix_music(Audio& audio, float* out, int frames) {
    float before[mix_block * 2];
    std::copy_n(out, frames * 2, before);
    mix_songs(audio, out, frames);
    float peak = 0;
    for (int i = 0; i < frames * 2; ++i) {
        peak = std::max(peak, std::abs(out[i] - before[i]));
    }
    MusicState& music = audio.music;
    music.meter = std::max(std::min(peak, 1.0f), music.meter * std::pow(0.5f, static_cast<float>(frames) / 6000.0f));
}

// The master limiter: loud stacks (guns, crowds on music) are turned down smoothly instead of
// clipping. Nothing happens below the threshold; above it the gain falls within a millisecond,
// holds, then comes back slowly, so it doesn't pump. A soft knee catches what gets past the attack.
static constexpr float limit_threshold = 0.891f;  // -1 dBFS
static constexpr float limit_attack = 0.04f;      // about 0.5 ms at 48 kHz
static constexpr float limit_release = 0.00010f;  // about 200 ms
static constexpr int limit_hold_samples = mix_rate / 20;
static constexpr float knee = 0.95f;

static float soft_knee(float x) {
    const float size = std::fabs(x);
    if (size <= knee) {
        return x;
    }
    const float over = (size - knee) / (1 - knee);
    const float bent = knee + (1 - knee) * over / (1 + over); // toward 1, never past it
    return x < 0 ? -bent : bent;
}

static void limit(Audio& audio, float& left, float& right) {
    const float peak = std::max(std::fabs(left), std::fabs(right));
    const float want = peak > limit_threshold ? limit_threshold / peak : 1.0f;
    if (want < audio.limit_gain) {
        audio.limit_gain += (want - audio.limit_gain) * limit_attack;
        audio.limit_hold = limit_hold_samples;
    } else if (audio.limit_hold > 0) {
        audio.limit_hold -= 1;
    } else {
        audio.limit_gain += (want - audio.limit_gain) * limit_release;
    }
    left = soft_knee(left * audio.limit_gain);
    right = soft_knee(right * audio.limit_gain);
}

void audio_mix(Audio& audio, float* out, int frames) {
    const std::lock_guard<std::mutex> hold(audio.lock);
    for (int done = 0; done < frames;) {
        const int n = std::min(mix_block, frames - done);
        float* here = out + done * 2;
        std::memset(here, 0, sizeof(float) * static_cast<std::size_t>(n) * 2);
        for (PlayingSound& sound : audio.sounds) {
            if (sound.sample && !sound.held) {
                mix_sound(audio, sound, here, n);
            }
        }
        mix_music(audio, here, n);
        for (int i = 0; i < n; ++i) {
            float left = here[i * 2] * audio.master_volume;
            float right = here[i * 2 + 1] * audio.master_volume;
            if (audio.mono) {
                left = right = (left + right) * 0.5f;
            }
            limit(audio, left, right);
            here[i * 2] = std::clamp(left, -1.0f, 1.0f);
            here[i * 2 + 1] = std::clamp(right, -1.0f, 1.0f);
        }
        done += n;
    }
}
