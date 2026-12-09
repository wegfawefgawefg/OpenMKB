#include "discs_open.hpp"

#include "user_folder.hpp"

#include <SDL3/SDL.h>
#include <filesystem>

namespace fs = std::filesystem;

// the images in a folder: the id's third letter says which game (GMBE8P, GM2E8P)
static void find_in(const fs::path& folder, std::string& disc1, std::string& disc2) {
    std::error_code ignore;
    for (const fs::directory_entry& entry : fs::directory_iterator(folder, ignore)) {
        const std::string ext = entry.path().extension().string();
        if (ext != ".iso" && ext != ".gcm" && ext != ".rvz") {
            continue;
        }
        Disc probe;
        std::string why;
        if (!disc_open(probe, entry.path().string(), why) || !probe.id.starts_with("GM") || probe.id.size() < 3) {
            continue;
        }
        if (probe.id[2] == 'B' && disc1.empty()) {
            disc1 = entry.path().string();
        } else if (probe.id[2] == '2' && disc2.empty()) {
            disc2 = entry.path().string();
        }
    }
}

void find_discs(const Settings& settings, std::string& disc1, std::string& disc2) {
    std::error_code ignore;
    disc1 = fs::exists(settings.disc1, ignore) ? settings.disc1 : "";
    disc2 = fs::exists(settings.disc2, ignore) ? settings.disc2 : "";
    if (!disc1.empty() && !disc2.empty()) {
        return;
    }
    if (SDL_getenv("OPENMKB_NO_DISC_SEARCH")) {
        return; // to see the screen that asks for them
    }
    find_in("../gc-tools/discs", disc1, disc2);
    if (const char* base = SDL_GetBasePath()) {
        find_in(base, disc1, disc2);
        find_in(fs::path(base) / "../../gc-tools/discs", disc1, disc2); // the build folder of a checkout
    }
    if (const std::string folder = user_folder(); !folder.empty()) {
        find_in(folder, disc1, disc2);
    }
    if (const char* downloads = SDL_GetUserFolder(SDL_FOLDER_DOWNLOADS)) {
        find_in(downloads, disc1, disc2);
    }
}

bool discs_open(GameData& data, const std::string& disc1, const std::string& disc2, std::string& error) {
    const std::string path[2] = {disc1, disc2};
    for (int i = 0; i < 2; ++i) {
        if (path[i].empty()) {
            error = "disc " + std::to_string(i + 1) + " not found";
            return false;
        }
        std::string why;
        if (!disc_open(data.discs[i], path[i], why)) {
            error = "disc " + std::to_string(i + 1) + " (" + path[i] + "): " + why;
            return false;
        }
        SDL_Log("disc %d: %s is %s", i + 1, path[i].c_str(), data.discs[i].id.c_str());
    }
    return true;
}
