#pragma once
// Runs played alone, kept: each stage's last and best in the user folder, sent to the scoreboards,
// and watched again (one from the boards or your own) in the game itself, from its pads.
#include "local_runs.hpp"
#include "net/boards.hpp"
#include "screens/pages.hpp"
#include "screens/ui.hpp"
#include "world/replay.hpp"

#include <array>
#include <future>
#include <map>
#include <memory>
#include <string>
#include <vector>

struct State;
struct SeatInputs;
struct Canvas;

struct Recording {
    bool on = false;
    Replay replay;
    RunWatch watch;
};

// what a finished run came to, from the worker that checked, kept and sent it
struct RunNews {
    std::string line; // "" for nothing to say
    bool kept = false; // in this machine's table of the board (local_runs.hpp)
};

// a replay being played back in place of the party's game
struct Watching {
    bool on = false;
    Replay replay;
    RunWatch watch;
    std::size_t at = 0; // its next step
    std::string who;
    int done_steps = 0; // since it ended: a moment, then back
    std::unique_ptr<World> saved; // the world before
    std::vector<OpenPage> pages;  // the pages that were up, the Leaderboards' cursor and all, to come back to
};

// the Leaderboards page
struct BoardPick {
    int kind = 0; // stages, courses, party games
    int course = 1; // a Course
    int floor = 1;
    int party = 0;  // of the party boards
    int balls = 0;  // 1, 2, 2 chained, 3...
    bool week = false;
    std::string asked; // the board shown
    std::future<BoardAnswer> pending;
    bool busy = false;
    BoardAnswer shown;
    std::future<std::vector<std::uint8_t>> replay; // one to watch, on its way
    std::string replay_who, replay_error;
    bool fetching = false;
};

// the All stages pages (page_stages.cpp); the online board comes through BoardPick
struct StagePick {
    int game = 0;  // 0 game 1, 1 game 2
    int group = 0; // a course or Story world of it
    int floor = 0; // of the group's, from 0
    std::map<std::string, int> bests; // every stage board's best here
    std::future<std::map<std::string, int>> bests_pending;
    bool bests_busy = false;
    int bests_kept = -1; // Replays::kept when they were read
    std::string local_board; // the board whose runs here are read
    int local_kept = -1;
    std::vector<LocalRun> local;
    std::vector<OpenPage> back; // the pages to come back to once the stage played from them is left
    bool playing = false, left = false;
};

struct Replays {
    std::unique_ptr<World> before = std::make_unique<World>(); // the world before this step
    std::array<Recording, 2> recording; // a stage or a party game; a whole course
    std::vector<std::future<RunNews>> jobs;
    std::string line; // the last run's news, for a while
    float line_seconds = 0;
    Watching watching;
    BoardPick pick;
    StagePick stages;
    int kept = 0;    // runs put in this machine's tables: the stage list reads them again
    std::string key; // this install's, so nobody else can be you on the boards
    bool send = true; // to the boards and from them: captures only when told where (OPENMKB_BOARDS_URL)
};

void replays_start(State& state, bool headless);
// a step: before (the pads it takes, while watching), after it
void replays_inputs(State& state, SeatInputs& local);
void replays_before(State& state);
void replays_after(State& state, const SeatInputs& local);
// every frame: the news from the workers, a replay ending
void replays_frame(State& state, float seconds);
void draw_replay_line(State& state, Canvas& canvas, float seconds);
void watch_replay(State& state, const Replay& replay, const std::string& who);

// the board's numbers as people read them: a time, a score, strokes, wins
std::string board_score(RunKind kind, int score);
// the Leaderboards' service, asked on a worker (page_boards.cpp): a board, a replay to watch, and
// every frame what has come back
void ask_board(Replays& replays, const std::string& board, bool week);
void fetch_replay(BoardPick& pick, const RankRow& row);
void take_board_answers(State& state);
// where this install keeps a board's runs: ".../replays/SIM/BOARD."
std::string replay_file(const std::string& board, const char* which);
bool load_replay_file(const std::string& path, Replay& replay);
