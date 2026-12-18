#pragma once
// This machine's own best runs on each board, every one with its replay: the user folder's
// replays/SIM/BOARD/SCORE.WHEN.rpl, the ten best kept. The name says what it came to and when, so a
// board's table is read from its folder without opening a file.
#include "world/replay.hpp"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

inline constexpr int local_runs_kept = 10;

struct LocalRun {
    int result = 0;
    std::int64_t when = 0; // seconds since 1970
    std::string path;
};

// on a worker: keeps it if it is among the board's best; its place from 1, or 0 if not
int keep_local_run(const std::string& board, const Replay& replay);
// a board's, best first
std::vector<LocalRun> local_runs(const std::string& board, RunKind kind);
// every stage board's best time (boards s1-... and s2-...), from the folder names alone
std::map<std::string, int> local_stage_bests();
// 2026-12-09
std::string local_run_date(std::int64_t when);
// once, as the game starts: copies the runs of old builds (kept by sim hash, before stage hashes) whose
// stage play is this build's in under its stage hash. Nothing is moved or deleted
void gather_old_runs();
