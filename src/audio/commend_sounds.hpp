#pragma once
// Game 2's prize-giving heard: its song, the message's fanfare and words as the world cues them, and
// the apes' voices as the camera looks at them (the view's). decomp2: mini_commend.c fn_1_E4708
// (track 49 "hyosho"), event_commend_tick; scene_ape.c fn_1_140B1C
#include "audio/audio.hpp"
#include "view/commend_fireworks.hpp"
#include "world/world.hpp"

#include <array>
#include <span>

// and Bowling 2's fireworks (decomp2: bowl_fireworks_sound)
void play_commend_sounds(Audio& audio, const World& world, std::span<const std::array<int, 2>> voices,
                         std::span<const FireworkSound> fireworks);
