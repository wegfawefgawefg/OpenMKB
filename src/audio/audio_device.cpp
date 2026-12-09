// The output device: a stream of our own on the system's default pulls the mix, and is followed as
// devices come and go. SDL moves a stream when the default changes; ours is closed and opened again
// only when it is ours that went wrong: its device went away, it stopped asking for sound, or it is
// not on the default any more. From the owner's other games, where each of these was needed.
#include "audio/audio.hpp"

#include <SDL3/SDL.h>
#include <algorithm>
#include <cstdio>
#if defined(__SSE2__) || defined(_M_X64)
#include <xmmintrin.h>
#endif

constexpr int pull_frames = 1024;         // mixed at most at once
constexpr double stall_seconds = 3.0;     // a device that asked before and hasn't for this long
constexpr double first_ask_seconds = 2.0; // a new one that never did
constexpr double move_seconds = 1.5;      // its device gone: SDL's time to move it
constexpr double look_seconds = 0.5;      // between looks at which the default is
constexpr int off_default_looks = 3;      // in a row before moving

static double seconds_now() {
    return static_cast<double>(SDL_GetTicksNS()) / 1e9;
}

static std::string device_name(SDL_AudioDeviceID id) {
    const char* name = id ? SDL_GetAudioDeviceName(id) : nullptr;
    return name ? name : "";
}

// the device wants more
static void SDLCALL pull(void* data, SDL_AudioStream* stream, int wanted, int) {
    Audio& audio = *static_cast<Audio*>(data);
#if defined(__SSE2__) || defined(_M_X64)
    _mm_setcsr(_mm_getcsr() | 0x8040); // tiny numbers are 0: they are slow to add
#endif
    // SDL leaves this thread at the ordinary priority on PipeWire, and a busy machine starves it
    if (audio.device.raise_priority.exchange(false)) {
        SDL_SetCurrentThreadPriority(SDL_THREAD_PRIORITY_TIME_CRITICAL);
    }
    audio.device.asking = true;
    audio.device.last_ask = SDL_GetTicksNS();
    float block[pull_frames * 2];
    constexpr int frame_bytes = 2 * static_cast<int>(sizeof(float));
    while (wanted > 0) {
        const int frames = std::min(pull_frames, (wanted + frame_bytes - 1) / frame_bytes);
        audio_mix(audio, block, frames);
        SDL_PutAudioStreamData(stream, block, frames * frame_bytes);
        wanted -= frames * frame_bytes;
    }
    audio.device.asking = false;
}

// SDL saying a device came or went, on any thread
static bool SDLCALL watch(void* data, SDL_Event* event) {
    const bool added = event->type == SDL_EVENT_AUDIO_DEVICE_ADDED;
    if ((!added && event->type != SDL_EVENT_AUDIO_DEVICE_REMOVED) || event->adevice.recording) {
        return true;
    }
    AudioDevice& device = static_cast<Audio*>(data)->device;
    const std::lock_guard<std::mutex> hold(device.events_lock);
    if (device.events.size() < 256) {
        device.events.push_back({added, event->adevice.which});
    }
    return true;
}

static void close_stream(AudioDevice& device) {
    if (device.stream) {
        SDL_DestroyAudioStream(device.stream);
    }
    device.stream = nullptr;
    device.id = 0;
    device.on.clear();
}

static void open_stream(Audio& audio, double now) {
    AudioDevice& device = audio.device;
    // after three misses, the listed devices in turn, with the default between
    SDL_AudioDeviceID id = SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK;
    if (device.misses >= 3 && device.misses % 2 == 0) {
        int count = 0;
        SDL_AudioDeviceID* ids = SDL_GetAudioPlaybackDevices(&count);
        if (ids && count > 0) {
            id = ids[(device.misses / 2) % count];
        }
        SDL_free(ids);
    }
    const SDL_AudioSpec spec = {SDL_AUDIO_F32, 2, mix_rate};
    device.last_ask = 0;
    device.raise_priority = true;
    device.stream = SDL_OpenAudioDeviceStream(id, &spec, pull, &audio);
    if (!device.stream) {
        device.misses += 1;
        device.retry_at = now + std::min(8.0, 0.25 * (1 << std::min(device.misses, 5)));
        if (device.misses == 1) {
            std::fprintf(stderr, "audio: no device: %s\n", SDL_GetError());
        }
        return;
    }
    device.id = SDL_GetAudioStreamDevice(device.stream);
    device.on = device_name(device.id);
    device.opened_at = now;
    device.lost_at = 0;
    device.off_default = 0;
    SDL_ResumeAudioStreamDevice(device.stream);
}

// whether the device ours is on went away; `gone` when the stream went with it
static void take_events(AudioDevice& device, double now, bool& gone) {
    std::vector<DeviceEvent> events;
    {
        const std::lock_guard<std::mutex> hold(device.events_lock);
        events.swap(device.events);
    }
    for (const DeviceEvent& event : events) {
        if (event.added) {
            device.retry_at = device.stream ? device.retry_at : now;
            continue;
        }
        if (device.stream && event.id == device.id) {
            gone = true;
        } else if (device.stream && device_name(event.id) == device.on && device.lost_at == 0) {
            device.lost_at = now;
        }
    }
}

// whether ours is on the system's default, or the default isn't one there is
static bool on_default(AudioDevice& device) {
    const std::string wanted = device_name(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK);
    device.on = device_name(device.id);
    if (wanted.empty() || device.on == wanted) {
        return true;
    }
    bool listed = false;
    int count = 0;
    SDL_AudioDeviceID* ids = SDL_GetAudioPlaybackDevices(&count);
    for (int i = 0; ids && i < count; ++i) {
        listed = listed || device_name(ids[i]) == wanted;
    }
    SDL_free(ids);
    return !listed;
}

// why ours should be opened again, null if it shouldn't
static const char* find_fault(AudioDevice& device, double now, bool gone, bool hitched) {
    if (gone) {
        return "its device went away";
    }
    const double last_ask = static_cast<double>(device.last_ask.load()) / 1e9;
    if (last_ask > device.opened_at) {
        device.misses = 0;
    }
    // a long frame of our own is no time to judge the device by, nor a mix still being made
    if (hitched || device.asking) {
        return nullptr;
    }
    if (device.lost_at != 0 && now - device.lost_at > move_seconds) {
        device.lost_at = 0;
        if (last_ask < now - 0.5) {
            return "its device went away";
        }
    }
    if (last_ask == 0 && now - device.opened_at > first_ask_seconds) {
        device.misses += 1;
        return "it never asked for sound";
    }
    if (last_ask != 0 && now - last_ask > stall_seconds) {
        device.misses += 1;
        return "it stopped asking for sound";
    }
    if (now - device.looked_at > look_seconds) {
        device.looked_at = now;
        device.off_default = on_default(device) ? 0 : device.off_default + 1;
        if (device.off_default >= off_default_looks) {
            return "it isn't the default";
        }
    }
    return nullptr;
}

void audio_open_device(Audio& audio) {
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        std::fprintf(stderr, "audio: %s\n", SDL_GetError());
        return;
    }
    audio.device.started = true;
    SDL_AddEventWatch(watch, &audio);
    open_stream(audio, seconds_now());
}

void audio_follow_device(Audio& audio) {
    AudioDevice& device = audio.device;
    if (!device.started) {
        return;
    }
    const double now = seconds_now();
    const bool hitched = now - device.checked_at > 1.0;
    device.checked_at = now;
    bool gone = false;
    take_events(device, now, gone);
    if (device.stream) {
        const char* fault = find_fault(device, now, gone, hitched);
        if (!fault) {
            return;
        }
        std::fprintf(stderr, "audio: opening again: %s\n", fault);
        close_stream(device);
        device.retry_at = device.misses > 1 ? now + std::min(8.0, 0.25 * device.misses) : now;
    }
    if (now >= device.retry_at) {
        open_stream(audio, now);
    }
}

void audio_close_device(Audio& audio) {
    if (!audio.device.started) {
        return;
    }
    SDL_RemoveEventWatch(watch, &audio);
    close_stream(audio.device);
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
    audio.device.started = false;
}
