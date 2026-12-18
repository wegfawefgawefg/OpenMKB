#pragma once
// A run played alone, kept as its start and the pads of every step: played back through step_world it
// comes out the same, so it can be watched, and the scoreboards' server can check a claimed score by
// playing it again (server/boards). A run starts from a world built from the RunStart alone, never
// from the bytes of the world it was played in.
#include "world/world.hpp"

#include <cstdint>
#include <string>
#include <vector>

#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic error "-Wpadded"
#endif

// what is ranked
enum class RunKind : std::uint8_t { stage, course, target, golf, bowling, race, fight, count };

struct RunStart {
    RunKind kind;
    Game game;
    Course course;
    std::uint8_t floor;
    CourseMode mode;
    std::uint8_t multi_balls;
    std::uint8_t chained;
    std::uint8_t monkey;
    std::uint8_t ball_colour;
    std::uint8_t target_length;
    std::uint8_t golf_course;
    std::uint8_t bowling_challenge;
    FallOut fall_out; // the player's
    std::uint8_t bot_invaders; // the party's setting: a bot can come into the run, so it plays back the same
    std::uint8_t bowling_special; // game 2's SPECIAL MODE: 0, or its level + 1
    std::uint8_t bowling_rule;    // game 2's: 0 ten pins, 1 nine
    std::uint8_t practice;        // a stage played over and over (Practice, the All stages list): its best try
    std::uint8_t pad[3];
    std::uint32_t seed; // the world's random number as the run starts
    RaceRules race_rules;
    FightRules fight_rules;
};

// one step of player 0: the only one there
struct RunStep {
    PadInput pad;
    Command command;
};

#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

struct Replay {
    std::uint8_t format = 0; // its file's: 4 has stage and epoch, 3 doesn't (read_replay works them out)
    std::uint32_t wire = 0; // net_wire_version of the build that played it
    std::string sim;        // that build's sim_hash: all of its simulation
    std::string stage;      // its stage_hash: only stage play. A replay plays the same where this is the same
    std::uint32_t epoch = 0; // its physics_epoch: the boards it goes on (physics_epoch.hpp)
    RunStart start{};
    std::int32_t result = 0; // what the run claims (run_result)
    std::vector<RunStep> steps;
};

// what a run comes to, as it is stepped
struct RunWatch {
    std::int32_t result = 0; // 0 for none yet: a stage's best time and a race's in steps, a score
    std::uint16_t stage = 0; // the stage played (RunKind::stage)
    std::uint8_t over = 0;   // nothing after this counts
    std::uint8_t floor = 0;  // a course's last
    std::uint16_t falls = 0; // on a course: shown by its score, not ranked
    std::uint8_t try_invaded = 0; // an invader came into this try of the stage: its time isn't ranked
    std::uint8_t invaded = 0;     // tries that reached the goal invaded (a stage), or the course was invaded
    std::uint8_t tries = 0;       // world.run.tries, to see a new try
};

inline constexpr int replay_most_steps = 60 * 60 * 60; // an hour
// in a run nothing may be asked but these: no rules changed, nobody joins
bool run_command_allowed(CommandKind kind);
bool lower_is_better(RunKind kind);

// the world a run starts from, before its first step
void start_run(World& world, const RunStart& start);
// after each step
void watch_run(RunWatch& watch, const RunStart& start, const World& world);
// plays it all through; false if it doesn't stand up (bad start, a command not allowed)
bool replay_result(const Replay& replay, GameData& data, RunWatch& watch, std::string& why);

// the start of the run the world is about to step into, if this step starts one worth keeping:
// alone, in a stage or a party game. world is before the step, after is after it
bool run_starting(const World& world, const World& after, RunKind kind, RunStart& start);
// the step took the menus' play_stage command and stepped the stage it started: it is the run's first,
// without the command, which the run's start has
bool run_played(const World& world, const World& after);

// the board it belongs on: what was played and the rules that change how it plays ("s1-12.m1")
std::string board_of(const Replay& replay, const RunWatch& watch);

// an old build's (replay format 3, before replays kept a stage hash) stage hash, if its stage play is
// this build's (replay_old.cpp); "" if not, or not known
std::string old_build_stage(const std::string& sim);

std::vector<std::uint8_t> replay_bytes(const Replay& replay);
bool read_replay(const std::uint8_t* bytes, std::size_t size, Replay& replay, std::string& why);
