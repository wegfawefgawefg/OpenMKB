// This machine's own tables of runs, kept as files named by score and time (local_runs.hpp).
#include "local_runs.hpp"

#include "sim_hash.hpp"
#include "user_folder.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>

static std::string board_folder(const std::string& board) {
    return user_folder() + "replays/" + sim_hash + "/" + board + "/";
}

// "000000123.1765280000.rpl": what it came to, when
static bool read_name(const std::string& name, int& result, std::int64_t& when) {
    long long score = 0, seconds = 0;
    char end[8] = {};
    if (std::sscanf(name.c_str(), "%9lld.%12lld.%3s", &score, &seconds, end) != 3 || std::string(end) != "rpl") {
        return false;
    }
    result = static_cast<int>(score);
    when = seconds;
    return true;
}

std::vector<LocalRun> local_runs(const std::string& board, RunKind kind) {
    std::vector<LocalRun> runs;
    std::error_code error;
    for (const auto& entry : std::filesystem::directory_iterator(board_folder(board), error)) {
        LocalRun run;
        if (read_name(entry.path().filename().string(), run.result, run.when)) {
            run.path = entry.path().string();
            runs.push_back(run);
        }
    }
    const bool lower = lower_is_better(kind);
    std::sort(runs.begin(), runs.end(), [lower](const LocalRun& a, const LocalRun& b) {
        if (a.result != b.result) {
            return lower ? a.result < b.result : a.result > b.result;
        }
        return a.when != b.when ? a.when < b.when : a.path < b.path; // the first to get there leads
    });
    return runs;
}

int keep_local_run(const std::string& board, const Replay& replay) {
    if (replay.result <= 0) {
        return 0;
    }
    std::error_code error;
    const std::string folder = board_folder(board);
    std::filesystem::create_directories(folder, error);
    const std::int64_t now =
        std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
    std::string path;
    for (std::int64_t when = now; path.empty() || std::filesystem::exists(path, error); ++when) {
        char name[48];
        std::snprintf(name, sizeof name, "%09d.%lld.rpl", replay.result, static_cast<long long>(when));
        path = folder + name;
    }
    const std::vector<std::uint8_t> bytes = replay_bytes(replay);
    std::ofstream(path, std::ios::binary | std::ios::trunc)
        .write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    // the rest past the table go
    const std::vector<LocalRun> runs = local_runs(board, replay.start.kind);
    int place = 0;
    for (std::size_t i = 0; i < runs.size(); ++i) {
        if (i >= static_cast<std::size_t>(local_runs_kept)) {
            std::filesystem::remove(runs[i].path, error);
        } else if (runs[i].path == path) {
            place = static_cast<int>(i) + 1;
        }
    }
    return place;
}

std::map<std::string, int> local_stage_bests() {
    std::map<std::string, int> bests;
    std::error_code error;
    for (const auto& entry : std::filesystem::directory_iterator(user_folder() + "replays/" + sim_hash, error)) {
        const std::string board = entry.path().filename().string();
        if (!entry.is_directory(error) || (board.rfind("s1-", 0) != 0 && board.rfind("s2-", 0) != 0)) {
            continue;
        }
        const std::vector<LocalRun> runs = local_runs(board, RunKind::stage);
        if (!runs.empty()) {
            bests[board] = runs.front().result;
        }
    }
    return bests;
}

std::string local_run_date(std::int64_t when) {
    using namespace std::chrono;
    const year_month_day day{floor<days>(sys_seconds{seconds{when}})};
    char text[16];
    std::snprintf(text, sizeof text, "%04d-%02u-%02u", static_cast<int>(day.year()), static_cast<unsigned>(day.month()),
                  static_cast<unsigned>(day.day()));
    return text;
}
