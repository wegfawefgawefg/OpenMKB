#pragma once
// The party games' record tables this machine keeps, as game 2 keeps them in its save (nameentry2.c
// rankData): each Monkey Shot course's best five scores and each Monkey Race 2 course's best five
// times and best lap, and Bowling 2's, Golf 2's, Target 2's and Dogfight's alone, in the user folder's
// records.txt. A lone player's result is answered from
// them (CommandKind::record): whether it ranks in decides if the prize-giving comes.
#include <array>
#include <string>

struct Disc;
struct State;

struct RecordRow {
    std::string name;
    int monkey = 0;
    int value = 0; // a score, or hundredths of a second
    int floor = 0; // game 1's courses: the floor reached
    int extra = 0; // and where: 0 the course, 1 its Extra, 2 Master
};

// game 1's party games' tables (mini_ranking.c), by rankModeInfo's modes: name up to 3 letters, monkey the
// ball. Race: value hundredths, extra the flags, the sixth row the best lap; Target: value the score;
// Bowling: value the score (Challenge's patterns cleared); Golf: floor and extra the two scores, value both
struct Party1Records {
    std::array<std::array<RecordRow, 6>, 6> race;
    std::array<std::array<RecordRow, 5>, 3> target;
    std::array<std::array<RecordRow, 5>, 2> bowling;
    std::array<RecordRow, 5> golf;
};

struct Records {
    bool loaded = false;
    Party1Records party1;          // game 1's party games'
    Party1Records party1_defaults; // the disc's, read at boot (read_party1_defaults)
    std::array<std::array<RecordRow, 5>, 3> shot;  // by course, best first
    std::array<std::array<RecordRow, 5>, 6> race;  // by course, fastest first
    std::array<RecordRow, 6> race_lap;              // by course
    std::array<bool, 4> answered{};                 // by seat: this result's place is sent
    // game 2's party games played alone (nameentry2.c rankU16, rankU16x2, rankScore2, rankScore2b)
    std::array<std::array<RecordRow, 5>, 7> bowling; // Normal, 9 pins, Strike, Challenge, Special 1-3
    std::array<RecordRow, 5> golf;                   // 18 holes, fewest strokes first
    std::array<std::array<RecordRow, 5>, 2> target;  // 3 rounds, 6 or 9
    std::array<std::array<RecordRow, 5>, 3> dogfight; // by minutes
    // game 1's courses by difficulty (name_entry.c s_scoreRecordInfo): a place is answered as the
    // ending starts and kept as "---" until the name entry gives its name
    std::array<std::array<RecordRow, 5>, 3> course1;
    std::array<int, 4> named_table{}, named_place{}; // by seat: the row waiting for its name, place -1 none
    // game 2's Challenge courses by difficulty, then Story's (nameentry2.c rankings, defaultStory): name up
    // to 6 letters; floor 0xFF none; extra the course's icon (0 none, 1 Extra, 2 Master, 3 Master Extra).
    // Story's: value the score, floor the bananas, extra the seconds played
    std::array<std::array<RecordRow, 5>, 4> course2;
    std::array<RecordRow, 5> story;
    int play_points = 0;        // game 2's, all told here (decomp2: UnlockInfo playPoints): only shown
    bool points_added = false;  // this name entry's are in
    bool roll_seen = false; // game 1's staff roll was watched to its end here: A skips it (progressFlags bit 1)
    // World::reached as far as this machine has seen it (reached_places): Practice's floors
    std::array<int, 26> reached{};
};

// game 1's party tables' defaults, from its program on the disc (decomp: rankJungleCircuit to rankGolf)
void read_party1_defaults(Records& records, const Disc& disc);

// game 1's table for a course: 0 Beginner, 1 Advanced, 2 Expert and Master
int course1_table(int course);
// game 2's: 0 Beginner, 1 Advanced, 2 Expert, 3 Master; -1 not game 2's Challenge. decomp2: fn_1_11A1B8
int course2_table(int course);
// the name entry's ranking: this machine's table for the course
struct StageHud;
struct World;
// this machine's records.txt over the defaults
void read_records(Records& records);
void show_course_records(StageHud& hud, const Records& records, const World& world);

// how far the party has got: the world's into our records (saved when it grows), loading them first
void keep_reached(Records& records, const World& world);

// each local player the world asks: the place its result takes, put in and saved
void answer_records(State& state);
