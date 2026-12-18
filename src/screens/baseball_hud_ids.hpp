#pragma once
// bmp_bbl's pictures (bitmap group 0x16, by sun_flare.c's names) and the HUD's sprite places. decomp2: bb_sprite.c
#include <cstdint>

enum : std::uint16_t {
    bb_placeholder = 0x1600,
    bb_10run_mercy_rule = 0x1600, bb_1base_hit, bb_2base_hit, bb_3base_hit, bb_ball_four, bb_bottom, bb_called_game,
    bb_end_com, bb_end_draw, bb_game_set, bb_inning, bb_inning_1digit, bb_main_1p, bb_main_2p, bb_main_aiai,
    bb_main_baby, bb_batter_panel, bb_batter_number_1 = 0x1612, bb_count_bso = 0x161B, bb_main_com,
    bb_main_fellower, bb_main_gongon, bb_inning_board, bb_inning_0, bb_main_meemee = 0x162D, bb_map = 0x162F,
    bb_map_icon_blue = 0x1631, bb_map_icon_red = 0x1633, bb_map_icon_yellow = 0x1635, bb_count_sbo,
    bb_count_green, bb_count_red, bb_count_yellow, bb_runs_0, bb_runs_hyphen = 0x1644, bb_title_1p, bb_title_2p,
    bb_title_aiai, bb_title_baby, bb_title_com, bb_title_gongon, bb_title_fellower, bb_title_madhihi,
    bb_title_meemee, bb_title_name_board, bb_play_ball, bb_title_vs, bb_score_0, bb_score_batsu = 0x165B,
    bb_score_inning_1, bb_score_inning_hyphen = 0x1668, bb_top, bb_end_1p = 0x1671, bb_end_2p,
    bb_end_win = 0x1674, bb_ball = 0x1676, bb_banana_stadium, bb_change = 0x1679, bb_foul, bb_four_ball,
    bb_home_run, bb_monkey_dome, bb_out, bb_lot_panel, bb_lot_1, bb_lot_7, bb_lot_c, bb_lot_h, bb_lot_l,
    bb_lot_out, bb_lot_r, bb_scoreboard, bb_strike,
};

// the sprites' places in BaseballHud::sprites
enum : int {
    spr_call = 0,
    spr_count = 6,  // 8: the panel, two strikes, three balls, two outs
    spr_score = 18, // 15
    spr_map = 34,   // 13: the field, the ball, seven fielders, four runners
    spr_board = 50, // 67: the scoreboard, also the title and the draw's text
};
