#pragma once
// The per-user folder (SDL_GetPrefPath): settings, run logs, reports. ~/.local/share/OpenMKB/OpenMKB/
// on Linux, %APPDATA%\OpenMKB\OpenMKB\ on Windows.
#include <string>

inline constexpr const char* user_folder_org = "OpenMKB";
inline constexpr const char* user_folder_app = "OpenMKB";

// with the separator on the end; "" when there is none
std::string user_folder();
