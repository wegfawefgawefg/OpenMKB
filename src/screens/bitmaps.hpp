#pragma once
// Game 1's pictures, by the originals' numbers (bank << 8 | index) and names. What each one looks
// like: docs/pictures.md.

enum BitmapBank {
    bank_com, // always used: fonts, faces, buttons
    bank_adv, // title screen
    bank_end, // credits
    bank_rnk, // rankings
    bank_sel, // menus
    bank_nml, // the stage HUD
    bank_bwl, // Monkey Bowling
    bank_rac, // Monkey Race
    bank_bil, // Monkey Billiards
    bank_fgt, // Monkey Fight
    bank_glf, // Monkey Golf
    bank_tgt, // Monkey Target
    bank_how, // how to play
    bank_cmd, // award ceremony
    bank_adv2, // game 2's title screen
    bank_sel2, // game 2's menus
    bank_nml2, // game 2's stage HUD
    bank_stm2, // game 2's story menu
    bank_com2, // game 2's own of bank_com: its wood is brown
    bank_boa2, // Monkey Boat
    bank_bbl,    // game 2's Monkey Baseball (baseball_hud.cpp names them)
    bank_tennis, // game 2's Monkey Tennis (tennis_hud.cpp)
    bank_badges, // built, not read: 1P to 8P (player_badge.cpp)
    bank_glyphs, // built: the buttons of every kind of pad (glyphs.cpp)
    bank_rac2, bank_fgt2, bank_tgt2, // game 2's Race, Fight, Target, by its own names' order (bitmap.c)
    bank_glf2, // game 2's Golf (bmp_glf2.tpl)
    bank_bwl2, bank_bil2, // game 2's Bowling and Billiards (its own bmp_bwl.tpl, bmp_bil.tpl), by its names' order
    bank_fut2, // game 2's Monkey Soccer (soccer_hud.cpp names them)
    bank_font2, // built: game 2's font 3 (font/fnt_asc_24x24.bin), a sheet of 18 x 17 glyphs
    bank_dog2,  // game 2's Monkey Dogfight (dogfight_hud.cpp names them)
    bank_gun2,  // game 2's Monkey Shot (shot_hud.cpp names them)
    bank_rnk2,  // game 2's rankings (ranking_screen2.cpp names them)
    bank_end2,  // game 2's bmp_end.tpl: the staff roll's last pictures (staff_roll2_screen.cpp)
    bank_how2,  // game 2's bmp_how.tpl: the how-to pages (howto_draw.cpp; 0xC00 on in the original)
    bank_count
};

enum Bitmap {
    // clang-format off
    bmp_com_ascii = bank_com << 8, bmp_com_arrow, bmp_com_icon_button, bmp_com_icon_gol_00,
    bmp_com_icon_gol_afraid01, bmp_com_asc_ball8x16_02 = 0x6, bmp_com_icon_gol_afraid02,
    bmp_com_icon_gol_afraid03, bmp_com_icon_gol_afraid04, bmp_com_icon_gol_afraid05,
    bmp_com_icon_gol_angry01, bmp_com_banana_01, bmp_com_copyright_02, bmp_com_icon_gol_angry02,
    bmp_com_icon_ape_00, bmp_com_icon_ape_afraid01 = 0x10, bmp_com_icon_ape_afraid02,
    bmp_com_icon_ape_afraid03, bmp_com_icon_ape_afraid04, bmp_com_icon_ape_afraid05,
    bmp_com_icon_ape_angry01, bmp_com_icon_ape_angry02, bmp_com_icon_ape_angry03,
    bmp_com_icon_ape_blink01, bmp_com_icon_ape_blink02, bmp_com_icon_ape_booing01,
    bmp_com_icon_ape_booing02, bmp_com_icon_ape_booing03, bmp_com_icon_ape_booing04,
    bmp_com_icon_ape_wakka, bmp_com_asc12x12, bmp_com_icon_gal_00 = 0x20, bmp_com_icon_gal_afraid01,
    bmp_com_icon_gal_afraid02, bmp_com_icon_gal_afraid03, bmp_com_icon_gal_afraid04,
    bmp_com_icon_gal_angry01, bmp_com_icon_gal_angry02, bmp_com_icon_gal_angry03,
    bmp_com_icon_gal_blink01, bmp_com_icon_gal_blink02, bmp_com_icon_gal_booing01,
    bmp_com_icon_gal_booing02, bmp_com_icon_gal_booing03, bmp_com_icon_gal_booing04,
    bmp_com_icon_gal_smile01, bmp_com_icon_gal_smile02, bmp_com_icon_gal_smile03 = 0x30,
    bmp_com_icon_gal_smile04, bmp_com_icon_gal_wakka, bmp_com_icon_kid_00,
    bmp_com_icon_kid_afraid01, bmp_com_icon_kid_afraid02, bmp_com_icon_kid_afraid03,
    bmp_com_icon_kid_angry01, bmp_com_icon_kid_angry02, bmp_com_icon_kid_angry03,
    bmp_com_icon_kid_blink01, bmp_com_icon_kid_blink02, bmp_com_icon_kid_booing01,
    bmp_com_icon_kid_booing02, bmp_com_icon_kid_booing03, bmp_com_icon_kid_booing04,
    bmp_com_icon_kid_smile01 = 0x40, bmp_com_icon_kid_smile02, bmp_com_icon_kid_wakka,
    bmp_com_icon_kmh_01, bmp_com_menu_kiwaku, bmp_com_icon_smile01, bmp_com_icon_smile02,
    bmp_com_icon_smile03, bmp_com_icon_smile04, bmp_com_mes_sake24x24, bmp_com_mes_waku24x24,
    bmp_com_white_mask8x8, bmp_com_frame, bmp_com_icon_gol_angry03, bmp_com_icon_gol_blink01,
    bmp_com_icon_gol_blink02, bmp_com_asc_tama72x64_new = 0x50, bmp_com_icon_gol_booing01,
    bmp_com_str_sega, bmp_com_icon_gol_booing02, bmp_com_icon_gol_booing03, bmp_com_banana_10,
    bmp_com_icon_gol_booing04, bmp_com_icon_gol_smile01, bmp_com_game_icon_mph,
    bmp_com_menu_kiwaku_l, bmp_com_asc_jap24x24_new, bmp_com_icon_gol_smile02,
    bmp_com_icon_gol_smile03, bmp_com_icon_gol_smile04, bmp_com_icon_gol_wakka,
    bmp_com_menu_kiwaku_l2,

    bmp_adv_logo_av256 = bank_adv << 8, bmp_adv_logo_plus, bmp_adv_logo_sega512, bmp_adv_title_bg,
    bmp_adv_title_mnk_gawa, bmp_adv_fukidashi_h, bmp_adv_fukidashi_h_mini, bmp_adv_logo_plus256x40,
    bmp_adv_title_spr_gawa, bmp_adv_title_mnk_a, bmp_adv_title_mnk_l, bmp_adv_title_mnk_b,
    bmp_adv_title_mnk_m, bmp_adv_title_mnk_o, bmp_adv_title_mnk_n, bmp_adv_title_mnk_k,
    bmp_adv_title_mnk_e = 0x110, bmp_adv_title_mnk_y, bmp_adv_title_mnk_kage, bmp_adv_title_spr_s,
    bmp_adv_title_spr_u, bmp_adv_title_spr_p, bmp_adv_title_spr_e, bmp_adv_title_spr_r,
    bmp_adv_title_spr_kage, bmp_adv_title_tm,

    bmp_end_segalogo = bank_end << 8, bmp_end_av_01, bmp_end_av_02, bmp_end_ts_dole_logos = 0x205,
    bmp_end_yobi_dole,

    bmp_rnk_asc_ball26x31 = bank_rnk << 8, bmp_rnk_asc_ball30x31, bmp_rnk_ball_a, bmp_rnk_ball_g,
    bmp_rnk_ball_i, bmp_rnk_ball_k, bmp_rnk_ball_n, bmp_rnk_ball_r, bmp_rnk_catgword,
    bmp_rnk_ex2_icon, bmp_rnk_ex_icon, bmp_rnk_lines, bmp_rnk_monkeyball_logo, bmp_rnk_obibar_blue,
    bmp_rnk_obibar_grn, bmp_rnk_obibar_red, bmp_rnk_obibar_yer = 0x310, bmp_rnk_obiword,
    bmp_rnk_rank, bmp_rnk_mini_asc32x32, bmp_rnk_mini_bar_bg, bmp_rnk_mini_bg, bmp_rnk_mini_cursor,
    bmp_rnk_mini_icon_best, bmp_rnk_mini_icon_star, bmp_rnk_mini_kiwaku, bmp_rnk_mini_kiwaku_l,
    bmp_rnk_mini_line, bmp_rnk_mini_mark_r, bmp_rnk_mini_mark_t, bmp_rnk_mini_num, bmp_rnk_mini_ptn,
    bmp_rnk_mini_pts = 0x320, bmp_rnk_mini_puramai, bmp_rnk_mini_rank, bmp_rnk_mini_score_num,
    bmp_rnk_mini_sort, bmp_rnk_mini_player, bmp_rnk_mini_bar_w, bmp_rnk_mini_mark_tgt1,
    bmp_rnk_mini_mark_tgt2,

    bmp_sel_kiwaku_be_eex = bank_sel << 8, bmp_sel_kiwaku_be_jex, bmp_sel_kiwaku_ad_eex,
    bmp_sel_kiwaku_ad_jex, bmp_sel_bg_sel, bmp_sel_flower4, bmp_sel_kiwaku_rac,
    bmp_sel_kiwaku_button, bmp_sel_kiwaku_sel, bmp_sel_kiwaku_fight, bmp_sel_chara_bar,
    bmp_sel_shine, bmp_sel_kiwaku_l, bmp_sel_kiwaku_s, bmp_sel_plate, bmp_sel_player,
    bmp_sel_player_x = 0x410, bmp_sel_playmode, bmp_sel_chara, bmp_sel_flower1, bmp_sel_flower2,
    bmp_sel_flower3, bmp_sel_kiwaku_s2, bmp_sel_kiwaku_l2, bmp_sel_kiwaku_be, bmp_sel_kiwaku_ma,
    bmp_sel_asc_sel12x24_num, bmp_sel_kiwaku_be_e, bmp_sel_kiwaku_be_j, bmp_sel_kiwaku_ad_e,
    bmp_sel_kiwaku_ad_j, bmp_sel_kiwaku_ex_e, bmp_sel_kiwaku_ex_j = 0x420, bmp_sel_kiwaku_ma_e,
    bmp_sel_kiwaku_ma_j, bmp_sel_kiwaku_ad, bmp_sel_kiwaku_ex, bmp_sel_kiwaku_ex_eex,
    bmp_sel_kiwaku_ex_jex, bmp_sel_kiwaku_noise_l, bmp_sel_kiwaku_noise_s, bmp_sel_kiwaku_stage_l,
    bmp_sel_kiwaku_stage_s, bmp_sel_normal_level_ad_e, bmp_sel_normal_level_be_e,
    bmp_sel_normal_level_ex_e, bmp_sel_stg_comp_num, bmp_sel_stg_comp_num_ex,
    bmp_sel_stg_comp_icon = 0x430, bmp_sel_kiwaku_noise_l2, bmp_sel_stg_comp_sel,
    bmp_sel_kiwaku_option, bmp_sel_kiwaku_rac_ad_e, bmp_sel_kiwaku_rac_ad_j,
    bmp_sel_kiwaku_rac_be_e, bmp_sel_kiwaku_rac_be_j, bmp_sel_kiwaku_rac_ex_e,
    bmp_sel_kiwaku_rac_ex_j, bmp_sel_playmode_golf,

    bmp_nml_icon_bombtimer = bank_nml << 8, bmp_nml_icon_lv1234_j, bmp_nml_game_rank,
    bmp_nml_game_result_e3, bmp_nml_game_goal, bmp_nml_asc_ball22x22, bmp_nml_asc_komo16x16,
    bmp_nml_asc_tama32x32, bmp_nml_asc_ball18x16, bmp_nml_asc_ball20x20, bmp_nml_fukidashi,
    bmp_nml_game_player, bmp_nml_asc_ball26x38, bmp_nml_asc_ball16x22,
    bmp_nml_icon_bomb_hibi = 0x510, bmp_nml_icon_bomb_part_a, bmp_nml_icon_bomb_part_b,
    bmp_nml_icon_bomb_part_c, bmp_nml_icon_bomb_part_d, bmp_nml_icon_bomb_part_e,
    bmp_nml_icon_bomb_part_f, bmp_nml_icon_bomb_part_g, bmp_nml_icon_bomb_part_h,
    bmp_nml_icon_bomb_part_i, bmp_nml_icon_bomb_part_j,

    bmp_bwl_curve_ball = bank_bwl << 8, bmp_bwl_kiwaku, bmp_bwl_pins_base, bmp_bwl_pins_num,
    bmp_bwl_power_gauge, bmp_bwl_power_waku, bmp_bwl_score_lr, bmp_bwl_score_num,
    bmp_bwl_score_waku, bmp_bwl_power_banana, bmp_bwl_curve_aiai, bmp_bwl_curve_arrow,
    bmp_bwl_score_waku_col, bmp_bwl_curve_base, bmp_bwl_cha_waku_r, bmp_bwl_score_spot,
    bmp_bwl_cha_waku_s = 0x610, bmp_bwl_result_line, bmp_bwl_result_mb, bmp_bwl_result_mode,
    bmp_bwl_curve_guide, bmp_bwl_curve_ball_blue, bmp_bwl_curve_ball_red, bmp_bwl_curve_ball_yer,
    bmp_bwl_curve_icon_aiai, bmp_bwl_curve_icon_baby, bmp_bwl_curve_icon_gongon,
    bmp_bwl_curve_icon_meemee,

    bmp_rac_item_mini_bomb = bank_rac << 8, bmp_rac_item_mini_cube, bmp_rac_item_mini_egg,
    bmp_rac_item_mini_gbanana, bmp_rac_item_mini_icosa, bmp_rac_item_mini_mbanana,
    bmp_rac_item_mini_ragby, bmp_rac_item_mini_slime, bmp_rac_item_mini_star, bmp_rac_asc18x16,
    bmp_rac_ghost, bmp_rac_item_bomb, bmp_rac_item_cube, bmp_rac_item_egg, bmp_rac_item_gbanana,
    bmp_rac_item_icosa, bmp_rac_item_mbanana = 0x710, bmp_rac_item_ragby, bmp_rac_item_slime,
    bmp_rac_item_star, bmp_rac_line, bmp_rac_player, bmp_rac_rank, bmp_rac_rap_mark,
    bmp_rac_rap_mark_num, bmp_rac_rap_num, bmp_rac_time_num, bmp_rac_time_waku, bmp_rac_rap_mark_b,
    bmp_rac_rap_mark_num_s, bmp_rac_rap_mark_t, bmp_rac_time_num_s, bmp_rac_kmh = 0x720,
    bmp_rac_mph, bmp_rac_reverse_j, bmp_rac_attention_a, bmp_rac_attention_b, bmp_rac_attention_c,
    bmp_rac_attention_d, bmp_rac_attention_a2, bmp_rac_attention_b2, bmp_rac_attention_c2,
    bmp_rac_attention_e, bmp_rac_item_crystal, bmp_rac_item_mini_crystal, bmp_rac_goal,
    bmp_rac_asc14x16, bmp_rac_result_rank, bmp_rac_extension = 0x730, bmp_rac_reverse_e,

    bmp_bil_kiwaku_mini = bank_bil << 8, bmp_bil_kiwaku_sight, bmp_bil_miniball, bmp_bil_moji,
    bmp_bil_nextball, bmp_bil_power_gauge_banana, bmp_bil_power_gauge_hrd, bmp_bil_power_gauge_nml,
    bmp_bil_power_kiwaku = 0x809, bmp_bil_moji2 = 0x80b, bmp_bil_num, bmp_bil_player,

    bmp_fgt_banana = bank_fgt << 8, bmp_fgt_banana_bar, bmp_fgt_banana_point, bmp_fgt_face_a,
    bmp_fgt_face_b, bmp_fgt_face_g, bmp_fgt_face_m, bmp_fgt_ko, bmp_fgt_player, bmp_fgt_score_num,
    bmp_fgt_shine,

    bmp_glf_player = bank_glf << 8, bmp_glf_power_banana, bmp_glf_power_gauge, bmp_glf_power_kyori,
    bmp_glf_power_waku, bmp_glf_power_gauge_a, bmp_glf_face_base, bmp_glf_face_a,
    bmp_glf_power_gauge_b, bmp_glf_power_gauge_c, bmp_glf_power_gauge_d, bmp_glf_sheet_1st,
    bmp_glf_sheet_2nd, bmp_glf_sheet_3rd, bmp_glf_sheet_4th, bmp_glf_sheet_banana,
    bmp_glf_sheet_color = 0xa10, bmp_glf_sheet_holes, bmp_glf_sheet_line, bmp_glf_sheet_lose,
    bmp_glf_sheet_mg, bmp_glf_sheet_mode, bmp_glf_sheet_num, bmp_glf_sheet_num2, bmp_glf_sheet_ox,
    bmp_glf_sheet_result, bmp_glf_sheet_total, bmp_glf_sheet_waku, bmp_glf_sheet_waku_r,
    bmp_glf_sheet_win, bmp_glf_icon_kyori, bmp_glf_icon_num, bmp_glf_icon_updown = 0xa20,
    bmp_glf_sheet_waku_col, bmp_glf_radar_hole, bmp_glf_radar_num, bmp_glf_radar_waku_a,
    bmp_glf_radar_waku_b, bmp_glf_score_num, bmp_glf_score_par, bmp_glf_score_pat,
    bmp_glf_score_waku, bmp_glf_miniflag, bmp_glf_power_a, bmp_glf_power_b, bmp_glf_power_c,
    bmp_glf_power_d, bmp_glf_sheet_draw, bmp_glf_score_shot = 0xa30, bmp_glf_icon_ft,
    bmp_glf_power_kyori_e, bmp_glf_icon_yd,

    bmp_tgt_item_big = bank_tgt << 8, bmp_tgt_item_bomb, bmp_tgt_item_kumo, bmp_tgt_item_question,
    bmp_tgt_item_selector, bmp_tgt_item_stop, bmp_tgt_item_toge, bmp_tgt_item_wind, bmp_tgt_kmh,
    bmp_tgt_mainscore_moji, bmp_tgt_mainscore_num, bmp_tgt_mph, bmp_tgt_player, bmp_tgt_round_moji,
    bmp_tgt_round_num, bmp_tgt_round_waku, bmp_tgt_score_num = 0xb10, bmp_tgt_score_waku,
    bmp_tgt_speed_num, bmp_tgt_wind_num, bmp_tgt_wind_waku, bmp_tgt_altimeter_bar,
    bmp_tgt_altimeter_arrow, bmp_tgt_altimeter_num, bmp_tgt_altimeter, bmp_tgt_radar,
    bmp_tgt_result_waku, bmp_tgt_result_waku_b, bmp_tgt_result_waku_g, bmp_tgt_result_waku_r,
    bmp_tgt_result_waku_y, bmp_tgt_roulette_frame24, bmp_tgt_roulette_frame30 = 0xb20,
    bmp_tgt_roulette_frame36, bmp_tgt_roulette_waku, bmp_tgt_altimeter_capsule_b,
    bmp_tgt_altimeter_capsule_g, bmp_tgt_altimeter_capsule_r, bmp_tgt_altimeter_capsule_y,
    bmp_tgt_roulette_ball, bmp_tgt_roulette_bar, bmp_tgt_item_double, bmp_tgt_item_heavy,
    bmp_tgt_item_jama_bomb, bmp_tgt_item_jama_kumo, bmp_tgt_item_jama_toge, bmp_tgt_item_triple,
    bmp_tgt_radar_arrow, bmp_tgt_radar_target = 0xb30, bmp_tgt_result_line, bmp_tgt_result_mt,
    bmp_tgt_result_round, bmp_tgt_result_num, bmp_tgt_fukidashi, bmp_tgt_pts, bmp_tgt_pt,
    bmp_tgt_fukidashi2, bmp_tgt_fukidashi_e, bmp_tgt_wind_waku_e, bmp_tgt_item_wind_e,

    bmp_how_kiwaku = bank_how << 8, bmp_how_bar, bmp_how_bar_circle, bmp_how_item_fgt_big,
    bmp_how_item_fgt_box, bmp_how_item_fgt_lng, bmp_how_item_fgt_vor, bmp_how_item_rac_bnn,
    bmp_how_item_rac_bom, bmp_how_item_rac_box, bmp_how_item_rac_ice, bmp_how_item_rac_pol,
    bmp_how_item_rac_spd, bmp_how_item_tgt_bom, bmp_how_item_tgt_bomb, bmp_how_item_tgt_double,
    bmp_how_item_tgt_heavy = 0xc10, bmp_how_item_tgt_kum, bmp_how_item_tgt_kumo,
    bmp_how_item_tgt_saf, bmp_how_item_tgt_stop, bmp_how_item_tgt_tog, bmp_how_item_tgt_toge,
    bmp_how_item_tgt_triple, bmp_how_item_tgt_wind, bmp_how_waku2_g, bmp_how_waku2_r,
    bmp_how_waku3_g, bmp_how_waku3_m, bmp_how_waku3_o, bmp_how_waku3_r, bmp_how_waku4_b,
    bmp_how_waku4_g = 0xc20, bmp_how_waku5_b, bmp_how_waku_b, bmp_how_waku_g, bmp_how_waku_m,
    bmp_how_waku_o, bmp_how_waku_r, bmp_how_arrow, bmp_how_cont, bmp_how_waku3_b,
    bmp_how_cont_arrow, bmp_how_cont_bar,

    bmp_cmd_flower = bank_cmd << 8,

    // game 2's
    bmp2_adv_logo = (bank_adv2 << 8) + 0x1a,
    bmp2_com_wood = (bank_com2 << 8) + 0x5f, // as bmp_com_menu_kiwaku_l2, brown
    bmp2_sel_plank = (bank_sel2 << 8) + 0x2, // a page's title on it, as bmp_sel_kiwaku_s
    bmp2_sel_wreath = (bank_sel2 << 8) + 0x7, // sunflowers, four colours
    bmp2_sel_coin = (bank_sel2 << 8) + 0xe, // the party games' gold
    bmp2_sel_cross = (bank_sel2 << 8) + 0x37, bmp2_sel_hand = (bank_sel2 << 8) + 0x3b,
    bmp2_sel_icons = (bank_sel2 << 8) + 0x32, // white, 56x48 cells: note, replay, 1234, crown, list, pad, ?pt, gift
    bmp2_sel_pads = (bank_sel2 << 8) + 0x3e, // pads numbered 1 to 4
    bmp2_sel_picture = (bank_sel2 << 8) + 0x4e, // a framed picture of a stage
    bmp2_sel_games = (bank_sel2 << 8) + 0x31, // a sign for every party game, 88x88 cells, 7 x 2
    bmp2_sel_faces = (bank_sel2 << 8) + 0x3, // the four monkeys', flat
    bmp2_sel_aiai = (bank_sel2 << 8) + 0xd, bmp2_sel_disc, // a wooden AiAi, a wooden disc
    bmp2_sel_sign = (bank_sel2 << 8) + 0x11, bmp2_sel_crown = (bank_sel2 << 8) + 0x25,
    bmp2_sel_party_games = (bank_sel2 << 8) + 0x33, bmp2_sel_expert, bmp2_sel_beginner,
    bmp2_sel_advanced, bmp2_sel_master = (bank_sel2 << 8) + 0x4c,

    bmp2_nml_bubble = bank_nml2 << 8, // the minimap's speech bubble (0x500)
    bmp2_nml_banana = (bank_nml2 << 8) + 1, bmp2_nml_plate, bmp2_nml_disc, bmp2_nml_plate_s,
    bmp2_nml_stage, bmp2_nml_num_20x24, bmp2_nml_score, bmp2_nml_num_16x20, bmp2_nml_mph,
    bmp2_nml_num_16x16, bmp2_nml_time, bmp2_nml_ball, bmp2_nml_num_28x40, bmp2_nml_num_16x24,
    bmp2_nml_clock, bmp2_nml_ring, bmp2_nml_goal, bmp2_nml_story, bmp2_nml_advanced,
    bmp2_nml_beginner, bmp2_nml_expert, bmp2_nml_players, bmp2_nml_master,

    bmp2_stm_banana = bank_stm2 << 8, bmp2_stm_bar = (bank_stm2 << 8) + 3,
    bmp2_stm_disc = (bank_stm2 << 8) + 5, bmp2_stm_board = (bank_stm2 << 8) + 8, bmp2_stm_numbers,
    bmp2_stm_title, bmp2_stm_plank, bmp2_stm_world,

    bmp_badge_big = bank_badges << 8, bmp_badge_small,
    bmp_glyphs = bank_glyphs << 8,
    // clang-format on
};
