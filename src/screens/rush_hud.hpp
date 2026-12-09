#pragma once
// Rush and Race on the screen: the stage's leaderboard, the moment a new high score gets, the vote
// to skip, and the standings after a stage and a course.
#include "audio/audio.hpp"
#include "screens/monkey_show.hpp"
#include "world/world.hpp"

#include <string>

struct State;

// how long into a high score's moment things happen, in steps
inline constexpr int moment_land = 80;  // the monkey drops into its place
inline constexpr int moment_words = 105; // the words are gone
inline constexpr int moment_steps = 210; // all of it

// a player's line of the leaderboard
struct BoardRow {
    float y = 0; // in lines from the top
    float speed = 0;
    int knocked = 0; // steps left of being upset about it
    int flash = 0;   // steps left of a new time's
    int place = -1;  // where it belongs
};

// a player's nudge in the corner (rush_nudges.cpp)
struct NudgeShown {
    int player = -1; // -1 for none
    int words = 0;   // which plea
    int steps = 0;   // since it came
};
inline constexpr int nudges_shown = 4;

// one seat's
struct RushHud {
    std::uint32_t starts = 0;
    BoardRow rows[max_players];
    // the moment
    int moment = -1; // steps into it; -1 for none
    int who = 0;     // made it
    int which = 0;   // of the words
    int time = 0;
    MonkeyView hero;
    // this player's last goal
    int goal_steps = -1; // since; -1 for none
    int goal_time = 0;
    int goal_behind = 0; // their own best; below 0 is a new one
    bool goal_first = false;
    int own_best = 0;
    // players asking the leader to go on, the newest first
    std::array<NudgeShown, nudges_shown> nudges{};
    int over_steps = 0; // since the stage was decided
};

// everyone's monkeys, at the standings
struct RushShow {
    std::array<MonkeyView, max_players> monkeys;
    std::array<BoardRow, max_players> rows;
    int steps = 0;
};

// after every world step: what `player` of this machine sees and hears. What everyone sees is
// heard from the `first` seat only
void step_rush_hud(RushHud& hud, const MotionSet& set, const World& world, int player, Audio& audio,
                   bool first);
// rush_nudges.cpp
void step_nudges_shown(RushHud& hud, const World& world, Audio* audio);
void draw_nudges(const State& state, Canvas& canvas, const RushHud& hud);
void step_rush_show(RushShow& show, const MotionSet& set, const World& world, Audio& audio);
// over one seat's view
void draw_rush_hud(State& state, Canvas& canvas, const RushHud& hud, int player, float alpha);
// over the whole window: the standings (rush_show.cpp)
void draw_rush_show(State& state, Canvas& canvas, float alpha);

// 12.34, 1:02.34
std::string run_time(int steps);
// the stage is over and the standings are up
bool rush_show_up(const World& world);
// a line of the leaderboard goes to its place
void step_row(BoardRow& row);
// its line as drawn `part` of a step after it was stepped
float row_drawn_y(const BoardRow& row, float part);
// a name cut short with a dot where squeezing it into `most` would make it unreadable
std::string fit_name(const std::string& name, float scale, float most);
// '!' where asc_72x64 has it
std::string banner_text(const std::string& text);
