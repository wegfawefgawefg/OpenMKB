#pragma once
// Opens the two disc images.
#include "settings.hpp"
#include "stage/game_data.hpp"

#include <string>

// looks for them: the settings', then beside the game, in the user folder, in Downloads. "" for one
// that isn't there
void find_discs(const Settings& settings, std::string& disc1, std::string& disc2);
bool discs_open(GameData& data, const std::string& disc1, const std::string& disc2, std::string& error);
