// The how-to's tables for both games, from the decomps: the recorded stick (world.c
// tutorialStickInputs; game 2's tutorialStickXInputs and tutorialStickZInputs), the script (adv.c
// infoScript) and the English lines (englishTranslation; game 2's tutorialText).
#pragma once
#include "screens/attract_howto.hpp"

#include <span>

// decomp: struct Spline, all of whose tangents here are 0
struct SplinePoint {
    int x;
    float y;
};

// decomp: infoScript's commands
enum class Do : std::uint8_t { say, camera_flags, map_size, ball_state, world_state, fade_in, fade_out,
                               camera_43, hide_box, pad, sound, ball_rises };
struct HowtoCommand {
    int time;
    Do what;
    int value; // the line said, the pad's state, the fade's steps
};

// one game's how-to
struct HowtoTables {
    int steps;          // submode_adv_info_init_func's timer
    int stage;          // its tutorial stage
    int skip_from, skip_to; // the second go comes sooner: the timer jumps
    int faces_at;       // the monkey faces drop in
    int spiky_line;     // the line whose param is 1: TEXTBOX_STYLE_SPIKY (game 2: TEXTBOX_FLAG_SPIKY)
    Vec3 second_start;  // ball_func_16: where the second go starts
    std::span<const SplinePoint> stick_x, stick_z;
    std::span<const HowtoCommand> script;
    std::span<const char* const> lines;
};

inline constexpr SplinePoint stick_x_points[] = {
    {0, 0},        {240, 0},      {300, -384},   {480, -384},   {540, -256},   {720, -256},   {780, -32},
    {960, -32},    {1020, 23},    {1170, 23},    {1200, 0},     {2160, 0},     {2220, -208},  {2700, -208},
    {2940, 0},     {3000, -384},  {3060, -384},  {3090, -2624}, {3360, -2624}, {3390, 0},     {3795, 0},
    {3796, -2048}, {3870, -2048}, {3900, 0},     {4380, 0},
};
inline constexpr SplinePoint stick_z_points[] = {
    {0, 0},     {540, 0},   {660, -448}, {780, 0},   {2160, 0},  {2220, -44}, {2280, -44}, {2340, 0},
    {2940, 0},  {3060, 864}, {3098, 0},  {3120, 0},  {3180, 128}, {3240, 0},  {4380, 0},
};

inline constexpr const char* howto_lines[] = {
    "How to play Super Monkey Ball!",
    "The further you push the Control\nStick, the faster you'll roll.",
    "And if the ball starts moving,\nthe camera will follow.",
    "So, you'll want to make sure\nto remember that when you move.",
    "There's a map of the stage\nin the bottom right corner.",
    "If you press the c/0xffffff/p/BUTTON_A/c/0x000000/a/ Button,",
    "you can change\nthe size of the map!",
    "The goal and level boundaries\nare easy to see.",
    "I really love bananas!",
    "If you eat 100 bananas,",
    "you'll get an extra life!",
    "Make sure to use the Control Stick\nand stay on the ground!",
    "When you want to climb up a hill,",
    "make sure to press hard\non the Control Stick!",
    "If you fall off, you'll lose a lifep/TENNTENN/",
    "Make sure not to fall off!",
    "If you make it to the goal\nbefore time runs out,",
    "you'll advance to the next stage!",
};

// in its order (several share a step)
inline constexpr HowtoCommand howto_script[] = {
    {4380, Do::pad, 0},           {4320, Do::say, 0},           {4140, Do::ball_state, 4},
    {4140, Do::world_state, 1},   {4140, Do::say, 1},           {3840, Do::say, 2},
    {3600, Do::say, 3},           {3300, Do::pad, 1},           {3240, Do::say, 4},
    {3000, Do::say, 5},           {2970, Do::map_size, 0},      {2970, Do::pad, 2},
    {2955, Do::pad, 1},           {2760, Do::say, 6},           {2730, Do::map_size, 0},
    {2730, Do::pad, 2},           {2715, Do::pad, 1},           {2520, Do::say, 7},
    {2490, Do::map_size, 0},      {2490, Do::pad, 2},           {2475, Do::pad, 1},
    {2250, Do::pad, 0},           {2220, Do::say, 8},           {1980, Do::say, 9},
    {1740, Do::say, 10},          {1550, Do::say, 11},          {1380, Do::say, 12},
    {1240, Do::say, 13},          {1100, Do::say, 14},          {960, Do::say, 15},
    {600, Do::fade_out, 16},      {585, Do::fade_in, 15},       {585, Do::ball_state, 16},
    {585, Do::camera_43, 0},      {584, Do::ball_state, 4},     {600, Do::say, 16},
    {330, Do::say, 17},           {90, Do::ball_rises, 0},      {90, Do::hide_box, 0},
    {90, Do::sound, 294},
};

inline constexpr HowtoTables howto_one = {4380, 150, 820, 600, 4320, 15, {14.5f, 2.5f, -13.5f},
                                          stick_x_points, stick_z_points, howto_script, howto_lines};

// game 2's (adv.c, world.c)
inline constexpr SplinePoint stick_x_points2[] = {
    {0, 0},        {240, 0},      {300, -478},   {480, -382},   {540, -382},   {720, -510},   {780, -30},
    {960, -30},    {1020, 24},    {1170, 24},    {1200, 0},     {2160, 0},     {2220, -416},  {2700, 0},
    {2940, 0},     {3030, -2560}, {3060, -2816}, {3090, -2560}, {3360, -2304}, {3390, 0},     {3810, 0},
    {3840, -3695}, {3870, 0},     {3990, 0},     {4050, -938},  {4420, -1024}, {4450, 3072},  {4510, -6144},
    {4520, -6144}, {4550, -2048}, {4580, 0},     {4600, 512},   {4630, 0},     {4660, 0},     {4690, -1024},
    {4870, -1024}, {4900, 0},     {5160, 0},
};
inline constexpr SplinePoint stick_z_points2[] = {
    {0, 0},     {540, 0},     {660, -768},  {780, 0},     {2850, 0},     {2910, 574},  {2970, 0},  {3240, 0},
    {3360, -96}, {3480, 0},   {4200, 0},    {4260, 1408}, {4420, 1408},  {4450, -3584}, {4510, -3584},
    {4540, 2048}, {4570, -1024}, {4580, -1024}, {4610, 0}, {4640, -640}, {4700, -640}, {4730, 0}, {5160, 0},
};

// its A is a picture in the font (Shift-JIS alpha): ours is the pad's
inline constexpr const char* howto_lines2[] = {
    "How to play Super Monkey Ball 2!",
    "The further you push the Control Stick,\nthe faster you'll roll.",
    "And if the ball starts moving,\nthe camera will follow.",
    "So, you'll want to make sure\nto remember that when you move.",
    "There's a map of the stage\nin the bottom right corner.",
    "If you press c/0xffffff/p/BUTTON_A/c/0x000000/,",
    "you can change the size of the map!",
    "The goal and the level boundaries\nshould be easy to see.",
    "I really love bananas!",
    "Get a bunch of bananas",
    "and make it to the goal!!",
    "Make sure to use the Control Stick\nand stay on the ground!",
    "When you want to climb up a hill,",
    "make sure to press hard\non the Control Stick!",
    "Be careful not to drop off the stage!",
    "Make sure not to fall off!",
    "Push if you find a switch.",
    "You can start and stop the moving parts.",
    "Try to keep your balance when",
    "you're on a seesaw floor.",
    "If you make it to the goal\nbefore time runs out,",
    "You will complete the stage\nwhen you touch the goal!",
};

inline constexpr HowtoCommand howto_script2[] = {
    {5160, Do::pad, 0},          {5160, Do::camera_flags, 2}, {5100, Do::say, 0},          {4920, Do::ball_state, 4},
    {4920, Do::world_state, 1},  {4920, Do::camera_flags, 2}, {4920, Do::say, 1},          {4620, Do::say, 2},
    {4380, Do::say, 3},          {4200, Do::camera_flags, 2}, {4080, Do::pad, 1},          {4020, Do::say, 4},
    {3780, Do::say, 5},          {3750, Do::map_size, 0},     {3750, Do::pad, 2},          {3735, Do::pad, 1},
    {3540, Do::say, 6},          {3510, Do::map_size, 0},     {3510, Do::pad, 2},          {3495, Do::pad, 1},
    {3300, Do::say, 7},          {3270, Do::map_size, 0},     {3270, Do::pad, 2},          {3255, Do::pad, 1},
    {3030, Do::pad, 0},          {3000, Do::say, 8},          {2760, Do::say, 9},          {2520, Do::say, 10},
    {2330, Do::say, 11},         {2160, Do::say, 12},         {2020, Do::say, 13},         {1880, Do::say, 14},
    {1740, Do::say, 15},         {1380, Do::fade_out, 16},    {1365, Do::fade_in, 15},     {1365, Do::ball_state, 16},
    {1365, Do::camera_43, 0},    {1364, Do::ball_state, 4},   {1364, Do::camera_flags, 2}, {1380, Do::say, 16},
    {1170, Do::say, 17},         {870, Do::say, 18},          {690, Do::say, 19},          {510, Do::say, 20},
    {330, Do::say, 21},          {90, Do::ball_rises, 0},     {90, Do::hide_box, 0},       {90, Do::sound, 294},
};

inline constexpr HowtoTables howto_two = {5160, 70, 1600, 1380, 5100, 15, {14.5f, 2.5f, -20.0f},
                                          stick_x_points2, stick_z_points2, howto_script2, howto_lines2};
