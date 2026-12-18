// The scoreboards' check: plays a replay through the same world the game has, without a window, and
// says in one line of JSON what it came to. server.py runs it for every run sent in.
//
// It plays any replay whose stage play is its own (the same stage_hash), whichever build recorded it.
//
//     openmkb_replay --hashes                   {"sim": ..., "stage": ..., "epoch": ...} of this build
//     openmkb_replay --sim                      this build's sim_hash (what checkers before epochs had)
//     openmkb_replay DISC1 DISC2 REPLAY         {"ok": true, "board": ..., "result": ..., ...}
#include "sim_hash.hpp"
#include "stage_hash.hpp"
#include "world/physics_epoch.hpp"
#include "stage/game_data.hpp"
#include "world/replay.hpp"

#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>

static const char* const kind_names[] = {"stage", "course", "target", "golf", "bowling", "race", "fight"};

static int refuse(const std::string& why) {
    std::printf("{\"ok\": false, \"why\": \"%s\"}\n", why.c_str());
    return 0;
}

int main(int argc, char** argv) {
    if (argc == 2 && std::string(argv[1]) == "--sim") {
        std::printf("%s\n", sim_hash);
        return 0;
    }
    if (argc == 2 && std::string(argv[1]) == "--hashes") {
        std::printf("{\"sim\": \"%s\", \"stage\": \"%s\", \"epoch\": %d}\n", sim_hash, stage_hash, physics_epoch);
        return 0;
    }
    if (argc != 4) {
        std::fprintf(stderr, "openmkb_replay --hashes | --sim | DISC1 DISC2 REPLAY\n");
        return 2;
    }
    // read the replay
    std::ifstream file(argv[3], std::ios::binary);
    const std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(file), {}};
    Replay replay;
    std::string why;
    if (!read_replay(bytes.data(), bytes.size(), replay, why)) {
        return refuse(why);
    }
    if (replay.stage != stage_hash && replay.sim != sim_hash) {
        return refuse("played on another version of the physics");
    }

    // open the discs
    GameData data;
    for (int i = 0; i < 2; ++i) {
        if (!disc_open(data.discs[i], argv[1 + i], why)) {
            std::fprintf(stderr, "disc %d: %s\n", i + 1, why.c_str());
            return 1;
        }
    }

    // play it
    RunWatch watch;
    if (!replay_result(replay, data, watch, why)) {
        return refuse(why);
    }
    if (!watch.over || watch.result <= 0) {
        return refuse("the run doesn't finish");
    }
    if (watch.result != replay.result) {
        return refuse("it comes to " + std::to_string(watch.result) + ", not " + std::to_string(replay.result));
    }
    std::printf("{\"ok\": true, \"kind\": \"%s\", \"board\": \"%s\", \"result\": %d, \"lower_better\": %s, "
                "\"floor\": %d, \"falls\": %d, \"monkey\": %d, \"steps\": %zu, \"sim\": \"%s\", \"stage\": \"%s\", "
                "\"epoch\": %d}\n",
                kind_names[static_cast<int>(replay.start.kind)], board_of(replay, watch).c_str(), watch.result,
                lower_is_better(replay.start.kind) ? "true" : "false", watch.floor, watch.falls, replay.start.monkey,
                replay.steps.size(), sim_hash, stage_hash, physics_epoch);
    return 0;
}
