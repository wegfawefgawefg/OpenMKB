#include "movie.hpp"

#include <algorithm>
#include <cstdio>
#include <fstream>

static constexpr int step_frames = mix_rate / 60;

std::string movie_step(Audio& audio, const std::string& folder, std::vector<std::int16_t>& sound) {
    const std::size_t at = sound.size();
    char name[32];
    std::snprintf(name, sizeof name, "/frame%06zu.png", at / (step_frames * 2));
    float mixed[step_frames * 2] = {};
    audio_mix(audio, mixed, step_frames);
    sound.resize(at + step_frames * 2);
    for (std::size_t i = 0; i < step_frames * 2; ++i) {
        sound[at + i] = static_cast<std::int16_t>(std::clamp(mixed[i], -1.0f, 1.0f) * 32767);
    }
    return folder + name;
}

// 16-bit stereo at the mixer's rate
void movie_finish(const std::string& folder, const std::vector<std::int16_t>& sound) {
    std::ofstream file(folder + "/sound.wav", std::ios::binary);
    const auto put = [&file](std::uint32_t value, int bytes) {
        for (int i = 0; i < bytes; ++i) {
            file.put(static_cast<char>(value >> (8 * i) & 0xFF));
        }
    };
    const auto data_bytes = static_cast<std::uint32_t>(sound.size() * 2);
    file.write("RIFF", 4);
    put(36 + data_bytes, 4);
    file.write("WAVEfmt ", 8);
    put(16, 4);
    put(1, 2); // PCM
    put(2, 2);
    put(mix_rate, 4);
    put(mix_rate * 4, 4);
    put(4, 2);
    put(16, 2);
    file.write("data", 4);
    put(data_bytes, 4);
    file.write(reinterpret_cast<const char*>(sound.data()), static_cast<std::streamsize>(data_bytes));
}
