#pragma once
// --movie DIR, for captures: every frame that stepped as DIR/frameNNNNNN.png, and the game's sound
// mixed here a step at a time (not by a device in real time) into DIR/sound.wav. ffmpeg joins them:
//   ffmpeg -framerate 60 -i DIR/frame%06d.png -i DIR/sound.wav -c:v libx264 -pix_fmt yuv420p -c:a aac out.mp4
#include "audio/audio.hpp"

#include <cstdint>
#include <string>
#include <vector>

// a step's sound onto `sound`; the picture to save this frame as
std::string movie_step(Audio& audio, const std::string& folder, std::vector<std::int16_t>& sound);
void movie_finish(const std::string& folder, const std::vector<std::int16_t>& sound);
