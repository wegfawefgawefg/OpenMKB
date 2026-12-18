// Replays from before stage hashes (format 3) say only their build's sim_hash. A build knows its own
// stage play in some of them: those it lists here. Kept out of the stage hash (cmake/stage_files.cmake).
#include "world/replay.hpp"

#include "stage_hash.hpp"

#include <array>

// the stage hash, by cmake/stage_hash.cmake's rules, of the last builds before stage hashes (main at
// 3b4ce89), worked out from each commit's sources with its world.hpp marked as this one's is
static constexpr const char* last_old_stage = "6f80a4b941d292b4";
// the builds with that stage play: of every commit since sim hashes began, only these
static constexpr std::array<const char*, 1> last_old_sims = {"fbed3a924680f8cb"};
// the stage hash that plays as last_old_stage: it differs only in a replay file's head and in a run
// ending as game 1's ending starts, not after its name entry (the time or score made before it). When
// stage play changes again stage_hash is another, and no old build's runs are this build's
static constexpr const char* plays_as_last_old = "afe5b9e09a821c50";

std::string old_build_stage(const std::string& sim) {
    if (std::string(stage_hash) != plays_as_last_old) {
        return "";
    }
    for (const char* old : last_old_sims) {
        if (sim == old) {
            return stage_hash;
        }
    }
    return "";
}
