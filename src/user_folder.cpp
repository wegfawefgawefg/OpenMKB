#include "user_folder.hpp"

#include <SDL3/SDL.h>

std::string user_folder() {
    char* prefs = SDL_GetPrefPath(user_folder_org, user_folder_app);
    if (!prefs) {
        return "";
    }
    std::string folder = prefs;
    SDL_free(prefs);
    return folder;
}
