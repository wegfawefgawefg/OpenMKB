#include "audio/sound_place.hpp"

#include "math/trig.hpp"
#include "world/world.hpp"

#include <algorithm>

// decomp2: sound_get_pos_pan
SoundPlace sound_place(Vec3 eye, Vec3 look_at, Vec3 pos) {
    const Vec3 to = pos - eye;
    const Vec3 ahead = look_at - eye;
    // the camera's own yaw has the same half turn taken off, so they cancel
    const auto yaw = static_cast<std::int16_t>(arc_tangent(to.x, to.z) - arc_tangent(ahead.x, ahead.z));
    SoundPlace place;
    place.volume = static_cast<int>(127.0f * std::clamp(1.0f - length(to) / 100.0f, 0.0f, 1.0f));
    int pan = 0;
    if (yaw > -0x4000 && yaw < 0x4000) {
        pan = static_cast<int>(0.0039 * -yaw);
    } else if (yaw > 0) {
        pan = static_cast<int>(0.0039 * -(0x8000 - yaw));
    } else {
        pan = static_cast<int>(0.0039 * -(-0x8000 - yaw));
    }
    place.pan = std::clamp(pan, -64, 63);
    return place;
}

SoundPlace sound_place_for(const World& world, int player, Vec3 pos) {
    if (player < 0 || player >= max_players) {
        return {sound2_full, 0};
    }
    const PlayCamera& camera = world.players[static_cast<std::size_t>(player)].camera;
    return sound_place(camera.eye, camera.look_at, pos);
}

SoundArgs sound_args_at(const World& world, int player, Vec3 pos, SoundArgs args) {
    const SoundPlace place = sound_place_for(world, player, pos);
    args.volume += place.volume - sound2_full;
    args.pan = place.pan;
    return args;
}

bool sound_first_time(std::uint32_t& last, std::uint32_t tick) {
    if (last != 0 && tick <= last + 2) {
        return false;
    }
    last = tick;
    return true;
}

void sound_stop(Audio& audio, Voice& voice) {
    audio_stop(audio, voice);
    voice = 0;
}

void sound_keep(Audio& audio, Voice& voice, bool on, SoundId id, const SoundArgs& args) {
    if (on && !audio_playing(audio, voice)) {
        voice = audio_play(audio, id, args);
    } else if (!on && voice != 0) {
        sound_stop(audio, voice);
    }
}

void play_later_sounds(Audio& audio, std::vector<LaterSound>& later, std::uint32_t tick) {
    for (std::size_t i = 0; i < later.size();) {
        if (tick >= later[i].tick) {
            audio_play(audio, later[i].id, later[i].args);
            later.erase(later.begin() + static_cast<std::ptrdiff_t>(i));
        } else {
            ++i;
        }
    }
}
