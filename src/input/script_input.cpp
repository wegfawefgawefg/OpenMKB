#include "input/script_input.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>

bool script_load(Script& script, const std::string& path, std::string& error) {
    std::FILE* file = std::fopen(path.c_str(), "r");
    if (!file) {
        error = "can't open " + path;
        return false;
    }
    char text[256];
    int number = 0;
    int pad = 0;
    while (std::fgets(text, sizeof text, file)) {
        number += 1;
        const char* at = text;
        while (*at == ' ' || *at == '\t') {
            at += 1;
        }
        if (*at == '#' || *at == '\n' || *at == 0) {
            continue;
        }
        int player_number = 0;
        if (std::sscanf(at, "player %d", &player_number) == 1) {
            pad = std::clamp(player_number - 1, 0, max_players - 1);
            continue;
        }
        int frames = 0, x = 0, y = 0, look = 0;
        char buttons[32] = "0";
        const int read = std::sscanf(at, "%d %d %d %31s %d", &frames, &x, &y, buttons, &look);
        if (read < 3) {
            error = path + ":" + std::to_string(number) + ": want frames stick_x stick_y buttons";
            std::fclose(file);
            return false;
        }
        script.pads[static_cast<std::size_t>(pad)].lines.push_back({frames, static_cast<std::int8_t>(std::clamp(x, -128, 127)),
                                static_cast<std::int8_t>(std::clamp(y, -128, 127)),
                                static_cast<std::uint16_t>(std::strtol(buttons, nullptr, 0) |
                                                          (read == 5 ? button_look : 0)),
                                static_cast<std::int16_t>(look * 65536 / 360)});
    }
    std::fclose(file);
    return true;
}

PadInput script_read(ScriptPad& script) {
    PadInput pad{};
    while (script.line < static_cast<int>(script.lines.size()) &&
           script.played >= script.lines[static_cast<std::size_t>(script.line)].frames) {
        script.line += 1;
        script.played = 0;
    }
    if (script.line >= static_cast<int>(script.lines.size())) {
        return pad;
    }
    const ScriptLine& line = script.lines[static_cast<std::size_t>(script.line)];
    script.played += 1;
    pad.stick_x = line.stick_x;
    pad.stick_y = line.stick_y;
    pad.held = line.buttons;
    pad.look = line.look;
    return pad;
}
