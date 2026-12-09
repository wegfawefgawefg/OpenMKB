#pragma once
// The words that fly over a stage: READY, GO, GOAL, FALL OUT... Each is drawn from how long it has
// been up alone: `t`, in 60ths of a second.
#include "screens/draw.hpp"

#include <string_view>

// how long they stay up. The 360 steps before a first try are the floor's name, then READY
inline constexpr int floor_banner_steps = 240;
inline constexpr int ready_banner_steps = 120;
inline constexpr int go_banner_steps = 60;
inline constexpr int goal_banner_steps = 360;
inline constexpr int fall_out_banner_steps = 270;
inline constexpr int fall_flash_steps = 40; // FALL OUT flashed over an Instant fall's restart
inline constexpr int time_over_banner_steps = 120;
inline constexpr int hurry_up_banner_steps = 30;
inline constexpr int one_up_steps = 120;

// "FLOOR 1", a letter at a time, at the start of a stage; flies apart after floor_banner_steps
void draw_floor_banner(Canvas& canvas, std::string_view text, bool extra, float t);
// "FINAL FLOOR" under it, which then shrinks into the bottom right and stays; difficulty 0 to 2
void draw_final_floor_banner(Canvas& canvas, std::string_view text, int difficulty, bool two, float t);
// "BONUS FLOOR", the same
void draw_bonus_floor_banner(Canvas& canvas, bool two, float t);

// `two`: in game 2's font 9
void draw_ready_banner(Canvas& canvas, float t, bool two = false);
void draw_name_entry_banner(Canvas& canvas, float t); // NAME ENTRY, as READY
void draw_go_banner(Canvas& canvas, float t, bool two = false);
void draw_goal_banner(Canvas& canvas, bool two, float t);
// "JUMP TO FLOOR 5", from a warp goal
void draw_jump_banner(Canvas& canvas, int floor, float t);
// `length` is fall_out_banner_steps, or less: it then hurries and stays in the middle
void draw_fall_out_banner(Canvas& canvas, float t, float length, bool two = false);
void draw_time_over_banner(Canvas& canvas, bool two, float t);
// the bonus floor's ends
void draw_bonus_finish_banner(Canvas& canvas, float t, bool two = false);
void draw_perfect_banner(Canvas& canvas, float t, bool two = false);
// "REPLAY" at the bottom right while a replay plays; it goes from `leave`
void draw_replay_text(Canvas& canvas, bool two, float t, float leave);
void draw_hurry_up_banner(Canvas& canvas, float t);
void draw_one_up_banner(Canvas& canvas, float t);

// banners2.cpp, game 2's own: "STAGE 1" and the stage's name under it; a story stage's name is bigger
void draw_stage_banner2(Canvas& canvas, std::string_view text, bool extra, std::string_view name,
                        bool story, float t);
// "JUMP TO STAGE 5", from a warp goal
void draw_jump_banner2(Canvas& canvas, int stage, float t);

// what a goal was worth, spelled out at the left
struct GoalScore {
    char goal = 'B';   // B, G or R
    int clear = 0;     // the time left and the goal's colour
    int jump = 1;      // floors jumped
    bool half = false; // more than half the time was left: doubled
    int total = 0;
};
void draw_goal_score(Canvas& canvas, const GoalScore& score, bool two, float t);
