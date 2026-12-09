#pragma once
// The GameCube's two compressed sound formats, a block at a time.
#include <cstdint>

// the last two samples, which the next one is guessed from
struct AdpcmHistory {
    int last = 0, before = 0;
};

// DSP-ADPCM, effects and game 2's music: 8 bytes are 14 samples of one channel. `coefs` is the 16
// the file comes with
inline constexpr int dsp_block_bytes = 8, dsp_block_frames = 14;
void decode_dsp(const std::uint8_t* block, const std::int16_t* coefs, AdpcmHistory& history,
                std::int16_t* out, int frames);

// ADP, game 1's music: 32 bytes are 28 frames of left and right
inline constexpr int adp_block_bytes = 32, adp_block_frames = 28;
void decode_adp(const std::uint8_t* block, AdpcmHistory& left, AdpcmHistory& right,
                std::int16_t* out);
