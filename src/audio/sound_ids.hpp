#pragma once
// The originals' sounds by number. Ported code can use the numbers it has: sound1(0x6C). These are
// the ones wanted often; docs/sounds.md lists them all, and the announcer's lines.

inline constexpr int sound_game2_flag = 0x1000;
inline constexpr int sound_fx_flag = 0x2000; // a bank's effect by its own number, not an id
inline constexpr int sound_row_flag = 1 << 16; // a row of the table by its place, not an id (SoundReq)
// game 2's Monkey Baseball and Monkey Tennis number their banks' effects on their own
inline constexpr int sound_series_shift = 14;
inline constexpr int sound_bball_flag = 1 << sound_series_shift;
inline constexpr int sound_tennis_flag = 2 << sound_series_shift;

enum SoundId : int {
    // the menus
    sound_cursor = 108,
    sound_accept = 106,
    sound_back = 107,
    sound_change = 101, // a setting, a column
    sound_start = 2,    // Start at the title
    sound_pause = 112,
    sound_pause_cursor = 111,
    sound_count = 103, // a score counting up

    // the stage
    sound_banana = 3,
    sound_banana_bunch = 57,
    sound_extra_life = 14,
    sound_bumper = 17,
    sound_tick = 6, // the clock
    sound_goal_tape = 295,
    sound_goal_ball = 22, // the party ball opens
    sound_fly_off = 294,  // the ball shoots up out of the stage
    sound_bomb = 296,     // out of time
    sound_falling = 21,
    sound_land_hard = 105, // a ball on the floor, five ways
    sound_land = 47,
    sound_land_soft = 20,
    sound_land_softer = 19,
    sound_land_softest = 18,

    // the announcer
    sound_ready = 4,
    sound_go = 5,
    sound_hurry_up = 7,
    sound_goal = 8,
    sound_time_over = 11,
    sound_fall_out = 12,
    sound_game_over = 13,
    sound_zero = 35, // and on to nine
    sound_bonus_finish = 69,
    sound_congratulations = 70,
    sound_continue = 71,
    sound_perfect = 72,
    sound_finish = 510,
    sound_player_1 = 490, // and on to four
    sound_result = 480,
    sound_draw = 465,
    sound_rank_in = 494,
    sound_win = 495,
    sound_you_lose = 496,
    sound_you_win = 497,
    sound_new_record = 485,
    sound_best_record = 483,

    // the monkeys; give args.monkey
    sound_monkey_bump = 23,
    sound_monkey_bump_hard = 24,
    sound_monkey_bump_hardest = 26,
    sound_monkey_ready = 30, // dropping in
    sound_monkey_goal = 27,
    sound_monkey_goal_2 = 88,
    sound_monkey_goal_3 = 89,
    sound_monkey_time_over = 28,
    sound_monkey_falling = 29,
    sound_monkey_banana = 31,
    sound_monkey_bunch = 32,
    sound_monkey_bumper = 90, // and on to 97
    sound_monkey_laugh = 82,
    sound_monkey_picked = 79, // in the character select
};

constexpr SoundId sound1(int id) {
    return static_cast<SoundId>(id);
}
constexpr SoundId sound2(int id) {
    return static_cast<SoundId>(id | sound_game2_flag);
}
// decomp: SoundReq takes a row of g_soundDesc: a monkey's own voice whoever is playing
constexpr SoundId sound_row1(int row) {
    return static_cast<SoundId>(row | sound_row_flag);
}
constexpr SoundId sound_row2(int row) {
    return static_cast<SoundId>(row | sound_row_flag | sound_game2_flag);
}
constexpr SoundId sound_fx1(int fx) {
    return static_cast<SoundId>(fx | sound_fx_flag);
}
constexpr SoundId sound_fx2(int fx) {
    return static_cast<SoundId>(fx | sound_fx_flag | sound_game2_flag);
}
constexpr SoundId sound_bball(int fx) {
    return static_cast<SoundId>(fx | sound_fx_flag | sound_game2_flag | sound_bball_flag);
}
constexpr SoundId sound_tennis(int fx) {
    return static_cast<SoundId>(fx | sound_fx_flag | sound_game2_flag | sound_tennis_flag);
}
