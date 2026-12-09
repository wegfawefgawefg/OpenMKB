#pragma once
// --script FILE: a player's controls from a file instead of the devices. One line per run of
// frames: "frames stick_x stick_y buttons", the stick as the world reads it (-60 to 60) and the
// buttons as a number (0x80 is Start). A fifth turns the camera to a yaw in degrees. # starts a
// comment. After the last line the pad lets go.
// A line "player 2" makes the lines after it player 2's, who is then in the party.
#include "world/inputs.hpp"

#include <array>
#include <string>
#include <vector>

struct ScriptLine {
    int frames;
    std::int8_t stick_x, stick_y;
    std::uint16_t buttons;
    std::int16_t look;
};

struct ScriptPad {
    std::vector<ScriptLine> lines;
    int line = 0;  // the line being played
    int played = 0; // frames of it played
};

struct Script {
    std::array<ScriptPad, max_players> pads;
};

bool script_load(Script& script, const std::string& path, std::string& error);
// the next frame's controls
PadInput script_read(ScriptPad& script);
