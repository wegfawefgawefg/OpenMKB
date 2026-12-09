#include "audio/adpcm.hpp"

#include <algorithm>

static int signed_nibble(int nibble) {
    return nibble >= 8 ? nibble - 16 : nibble;
}

static std::int16_t clamp16(int value) {
    return static_cast<std::int16_t>(std::clamp(value, -32768, 32767));
}

void decode_dsp(const std::uint8_t* block, const std::int16_t* coefs, AdpcmHistory& history,
                std::int16_t* out, int frames) {
    const int scale = 1 << (block[0] & 15);
    const std::int16_t* coef = &coefs[(block[0] >> 4 & 7) * 2];
    for (int i = 0; i < frames; ++i) {
        const std::uint8_t byte = block[1 + i / 2];
        const int nibble = signed_nibble(i % 2 == 0 ? byte >> 4 : byte & 15);
        const int guess = coef[0] * history.last + coef[1] * history.before;
        out[i] = clamp16((nibble * scale * 2048 + 1024 + guess) >> 11);
        history.before = history.last;
        history.last = out[i];
    }
}

static std::int16_t decode_adp_sample(int nibble, int header, AdpcmHistory& history) {
    int guess = 0;
    switch (header >> 4) {
    case 1:
        guess = history.last * 60;
        break;
    case 2:
        guess = history.last * 115 - history.before * 52;
        break;
    case 3:
        guess = history.last * 98 - history.before * 55;
        break;
    }
    // the history has 6 more bits than what comes out
    guess = std::clamp((guess + 32) >> 6, -0x200000, 0x1FFFFF);
    const int sample = (signed_nibble(nibble) * 4096 >> (header & 15)) * 64 + guess;
    history.before = history.last;
    history.last = sample;
    return clamp16(sample >> 6);
}

void decode_adp(const std::uint8_t* block, AdpcmHistory& left, AdpcmHistory& right,
                std::int16_t* out) {
    for (int i = 0; i < adp_block_frames; ++i) {
        const std::uint8_t byte = block[4 + i];
        out[i * 2] = decode_adp_sample(byte & 15, block[0], left);
        out[i * 2 + 1] = decode_adp_sample(byte >> 4, block[1], right);
    }
}
