// This machine's own tables of runs, kept as files named by score and time (local_runs.hpp).
#include "local_runs.hpp"

#include "stage_hash.hpp"
#include "user_folder.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>

static std::string board_folder(const std::string& board) {
    return user_folder() + "replays/" + stage_hash + "/" + board + "/";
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
    for (const auto& entry : std::filesystem::directory_iterator(user_folder() + "replays/" + stage_hash, error)) {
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

static bool read_run(const std::filesystem::path& path, Replay& replay) {
    std::ifstream file(path, std::ios::binary);
    const std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(file), {}};
    std::string why;
    return !bytes.empty() && read_replay(bytes.data(), bytes.size(), replay, why);
}

// one old build's folder into this one's: a board's table gets the runs it lacks; BOARD.best.rpl the
// better of the two, BOARD.last.rpl the later. The old folder stays as it was
static int gather_folder(const std::filesystem::path& from, const std::filesystem::path& into) {
    namespace fs = std::filesystem;
    std::error_code error;
    int copied = 0;
    for (const auto& entry : fs::directory_iterator(from, error)) {
        const std::string name = entry.path().filename().string();
        const fs::path there = into / name;
        if (entry.is_directory(error)) {
            fs::create_directories(there, error);
            for (const auto& run : fs::directory_iterator(entry.path(), error)) {
                if (run.is_regular_file(error) && !fs::exists(there / run.path().filename(), error)) {
                    copied += fs::copy_file(run.path(), there / run.path().filename(), error);
                }
            }
            continue;
        }
        if (!entry.is_regular_file(error)) {
            continue;
        }
        bool take = !fs::exists(there, error);
        Replay old, mine;
        const bool best = name.size() > 9 && name.compare(name.size() - 9, 9, ".best.rpl") == 0;
        const bool last = name.size() > 9 && name.compare(name.size() - 9, 9, ".last.rpl") == 0;
        if (!take && best && read_run(entry.path(), old) && read_run(there, mine)) {
            take = lower_is_better(old.start.kind) ? old.result < mine.result : old.result > mine.result;
        } else if (!take && last) {
            take = fs::last_write_time(entry.path(), error) > fs::last_write_time(there, error);
        }
        if (take) {
            fs::create_directories(into, error);
            copied += fs::copy_file(entry.path(), there, fs::copy_options::overwrite_existing, error);
        }
    }
    return copied;
}

void gather_old_runs() {
    namespace fs = std::filesystem;
    std::error_code error;
    const fs::path root = user_folder() + "replays";
    const fs::path into = root / stage_hash;
    const fs::path log = into / "gathered.txt";
    // each old folder once: gathered.txt names them
    std::set<std::string> done;
    {
        std::ifstream file(log);
        for (std::string line; std::getline(file, line);) {
            done.insert(line.substr(0, line.find(' ')));
        }
    }
    std::vector<fs::path> folders;
    for (const auto& entry : fs::directory_iterator(root, error)) {
        const std::string sim = entry.path().filename().string();
        if (entry.is_directory(error) && sim != stage_hash && !done.count(sim) && old_build_stage(sim) == stage_hash) {
            folders.push_back(entry.path());
        }
    }
    std::sort(folders.begin(), folders.end()); // the same order on every machine
    for (const fs::path& folder : folders) {
        const int copied = gather_folder(folder, into);
        fs::create_directories(into, error);
        std::ofstream(log, std::ios::app) << folder.filename().string() << " " << copied << " files copied\n";
        SDL_Log("replays: gathered %d files from %s into %s", copied, folder.string().c_str(), into.string().c_str());
    }
}
