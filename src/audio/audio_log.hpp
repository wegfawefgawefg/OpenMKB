#pragma once
// OPENMKB_AUDIO_LOG=file: every song asked for, stopped, faded, looped and every jingle, a line each with the frame,
// for checking ours against the originals' calls. Off (and free) without it.
#include <cstdint>

void audio_log_frame(std::uint64_t frame);
bool audio_log_on();
void audio_log(const char* format, ...) __attribute__((format(printf, 1, 2)));
