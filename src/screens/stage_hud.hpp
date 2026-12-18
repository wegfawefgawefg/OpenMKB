#pragma once
// The screen while playing a stage: the clock, score, bananas, speed, floor and falls in the
// corners (game 2's in stage_hud2.cpp), and the banners (banners.hpp) over them.
#include "view/minimap.hpp"
#include "screens/banners.hpp"
#include "screens/bomb_fuse.hpp"
#include "screens/extra_intro.hpp"
#include "screens/name_entry_screen.hpp"
#include "screens/staff_roll2_screen.hpp"
#include "screens/name_entry2_screen.hpp"
#include "screens/staff_roll_screen.hpp"
#include "world/world.hpp"

// what the stage is doing
enum class HudMoment : std::uint8_t {
    none,
    floor_name, // the stage is shown, then READY
    play,
    goal,
    fall_out,
    time_over,
    perfect, // all a bonus floor's bananas
    results, // of the course
    extra_intro, // game 1 before Extra or Master (extra_intro.hpp)
    ending,      // game 1 after a course (ending_screen.hpp)
    name_entry,  // game 1 after the ending (name_entry_screen.hpp)
    staff_roll,  // game 1 between them (staff_roll_screen.hpp)
    staff_roll2, // game 2's (staff_roll2_screen.hpp)
    name_entry2, // game 2's (name_entry2_screen.hpp)
};

enum class HudCourse : std::uint8_t { practice, beginner, advanced, expert, master };

struct StageHud {
    // what it shows
    HudMoment moment = HudMoment::none;
    int replay_steps = -1; // REPLAY's: steps since it came, -1 for none
    int replay_leave = 0;  // when it goes
    Ending ending{};      // the world's, in the ending
    int ending_monkey = 0; // who talks in it
    NameEntryHud name_entry{}; // the world's, in the name entry; its table from this machine's records
    RollHud roll{};            // the player's, in the staff roll
    NameEntry2Hud names2{};    // the player's, in game 2's name entry
    Roll2Player roll2{};       // the player's, in game 2's
    int moment_steps = 0;  // since it began
    int moment_gone = 1;   // steps it went on by in the last step: holding A runs the fly-in at two
    int moment_length = 0; // in steps, 0 when nobody knows
    int clock = 0;         // 60ths of a second left
    HudCourse course = HudCourse::practice;
    bool extra = false;
    bool bonus_floor = false;
    bool final_floor = false;
    int floor = 1;
    int score = 0;
    int practice_best = 0; // Practice's BEST SCORE, 0 for none
    int practice_gain = 0; // the last goal beat it by this
    int bananas = 0;
    int bananas_left = 0; // on the stage
    bool counts_falls = false; // an Original course: the falls show where the original had lives
    int falls = 0;             // on the course
    int floor_falls = 0;       // on this floor
    bool rough = false;        // through after rough_floor_falls: the sad monkey and the continue song
    int monkey = 0;       // AiAi, MeeMee, Baby, GonGon
    float speed = 0;      // miles an hour
    GoalScore goal_score;
    int jump_floor = 0; // a warp goal goes there, else 0
    bool retry = false; // not the first try at the floor
    int scores[max_players] = {};  // at the results; -1 for nobody
    int falls_of[max_players] = {}; // theirs on the course
    bool rough_course = false;      // a lot of falls on the course: the results are the sad monkey's
    int monkeys[max_players] = {}; // their monkeys
    int colours[max_players] = {};  // and balls' colours
    bool rush = false;     // Rush or Race: the leaderboard has the top right and the score
    bool clock_off = false; // no clock yet
    bool hidden = false;    // the standings are up
    ExtraIntroSeen extra_intro;

    // its own motion
    std::uint32_t starts = 0; // World's; a new one starts all this again
    int one_up = 0;           // steps left of 1UP
    int fall_flash = 0;       // steps left of an Instant fall's FALL OUT, kept over the restart
    int since_go = 0;    // steps
    int out_of_time = 0; // steps since the clock ran out
    int digits[3] = {0, 0, 0};
    int digit_pops[3] = {0, 0, 0}; // steps left of one jumping when it changes
    int shown_score = 0;           // rolls up to score
    int roll_steps = 0;
    int roll_by = 0;
    int bonus_shown = 0;  // 0 to 60: BANANAS LEFT fading in
    float face_angle = 0; // 0x10000 is a full turn
    float last_face_angle = 0, last_ball_turn = 0; // a step before: what turns is drawn on from them
    int last_clock = 0;
    int clock_full = 0; // the floor's time, all of it
    BombSpark spark;

    // game 2's
    bool game2 = false;
    bool story = false;
    bool master_extra = false;
    bool party = false; // more than one playing: whose this is shows
    int player = 0;
    int stage = 0;       // for its name
    int story_world = 0; // 1 to 10
    int story_stage = 0;
    int plate_steps = 0; // the stage's plate bounces in
    int ball_spin = 0;   // the clock's ball, under ten seconds
    float ball_turn = 0;
    int flash_phase = 0;
    int flash_speed = 136;
    float ball_red = 1, ball_green = 1;
};

// call after every world step: what `player` of this machine sees
void step_stage_hud(StageHud& hud, const World& world, int player);
// stage_hud_end.cpp: the course's results
void draw_course_end(Canvas& canvas, const StageHud& hud, float t);
// stage_hud2.cpp
void step_stage_hud2(StageHud& hud);
void draw_corners2(Canvas& canvas, const StageHud& hud);
// stage_hud.cpp: the face that shows how the monkey is doing
Bitmap face_picture(const StageHud& hud);
// `alpha` of the way from the last step to the next
// a value the HUD steps, drawn `part` of a step on at the pace of its last step; a jump (a new
// moment) is not carried on
float hud_ahead(float last, float now, float part, float most = 0x2000);

void draw_stage_hud(Canvas& canvas, const StageHud& hud, float alpha);
// stage_hud2.cpp: the face on game 2's minimap (view/minimap.cpp says where)
void draw_minimap_face(Canvas& canvas, const StageHud& hud, const MinimapFace& face);
// the course's results, over the whole window and not in each split view
void draw_course_results(Canvas& canvas, const StageHud& hud, float alpha);
// glove_hud.cpp: the boxing glove's corner, when the player carries one
void draw_glove_hud(Canvas& canvas, const World& world, int player, float alpha);
