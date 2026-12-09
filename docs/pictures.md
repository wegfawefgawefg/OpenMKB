# The discs' pictures

What there is to build screens from. Game 1's are drawn by name (`src/screens/bitmaps.hpp`, `draw_bitmap`), fonts by
`draw_text` (`src/screens/text.hpp`). Game 2's aren't in the kit yet; their numbers below are its .tpl files' own.

To look at one: `../gc-tools/bin/dtk vfs cp "IMAGE:files/test/bmp/bmp_sel.tpl" SCRATCH` (game 2: `files/bmp/`), and
decode it. Never commit it.

## What to use for what

| For | Game 1 | Game 2 |
|---|---|---|
| A panel | dark green wood with a gold edge: `bmp_com_menu_kiwaku` 416x128, `_l` 416x176, `_l2` 416x208, `bmp_sel_kiwaku_s` 416x64, `_s2` 544x88, `_l2` 336x176, `bmp_how_kiwaku` 416x56 | the same in plain brown: `com` 05 44 5f, `stm2` 0a 0b. Bright yellow wood: `save` 00 (list with a round badge) 01 02 (grid) 03 |
| A split panel | `bmp_sel_kiwaku_option` (wide + narrow), `_rac` (2x3 cells + one), `_fight` (3 cells, a foot) | `stm2` 0a (narrow + wide) |
| A row of a list | `bmp_rnk_mini_kiwaku` 416x48, `_l` 488x48; `bmp_rnk_mini_bar_bg` green or `_bar_w` white, see-through and soft at the ends | `rnk` 14 19 1a 26; `nml` 02 04 yellow plates |
| A card, white with a coloured head | `bmp_how_waku*`: blue, green, red, orange, gray; 152 wide, 48 to 144 high | `how` 19-26, also purple 30 34 and up to 344 high |
| A text box | `bmp_com_mes_waku24x24` round, `_mes_sake24x24` spiky: 24x24 pieces, `Font::box_round`, `box_spiky`. The originals lay them out in `textbox.c` | `com` 49 4a, shaded |
| A speech bubble | `bmp_nml_fukidashi` (round, a tail up), `bmp_adv_fukidashi_h` (cloud) | `bbl` 1f (yellow), `tgt` 1c |
| A name over a ball | `bmp_nml_fukidashi` under a face | |
| A plate, a badge | `bmp_sel_plate` (gold oval), `bmp_sel_normal_level_be_e` `_ad_e` `_ex_e` (course discs), `bmp_tgt_roulette_waku` (big wood disc) | `sel2` 34-36 49-4c (wood discs for the courses and Master), 0b-0f 11 (menu plates) |
| A cursor, a selection | `bmp_sel_stg_comp_sel` (rounded outline 48x56), `bmp_tgt_item_selector` (48x32), `bmp_com_arrow` (mouse), `bmp_how_arrow` (round button, points left; flip it) | `sel2` 3b (a pointing hand), wreaths 07-0a |
| A wreath round what is picked | `bmp_sel_flower1` to `4`: red, blue, yellow, purple flowers | `sel2` 07-0a sunflowers |
| A tick or cross | `bmp_sel_player_x` (red cross), `bmp_glf_sheet_ox` (o, -, x) | `sel2` 37 (white x) |
| A gauge | `bmp_glf_power_gauge_*` + `_power_waku`; `bmp_bil_power_kiwaku` + `_power_gauge_*` | `gun2` 01 0e, `dog2` 18 (LIFE) |
| A grid (score table) | `bmp_glf_sheet_waku_col` (four players' colours), `bmp_tgt_score_waku`, `bmp_tgt_result_waku_*` | `bbl` 87 7f (green chalk scoreboard), `tennis` 0e 4f |
| A backdrop | `bmp_sel_bg_sel`, `bmp_rnk_mini_bg` (pale garden), `bmp_adv_title_bg` (sky; has the 2001 copyright on it) | `rnk` 15, `adv` 1b 1c (title, logo baked in) |
| A border | `bmp_cmd_flower` (both sides' flowers, 256x480) | same file |
| Plain white to tint | `bmp_com_white_mask8x8` | `com` 4b, round 60 |
| A monkey's face | `bmp_com_icon_ape_*`, `gal`, `kid`, `gol` = AiAi, MeeMee, Baby, GonGon, 128x128: `_00` plain, `afraid`, `angry`, `blink`, `booing`, `smile`. AiAi's smiles are `bmp_com_icon_smile01`-`04`. `_wakka` is the halo. The HUD squashes them to 0.5 x 0.325 | the same; flat cartoon ones `sel2` 03-06 |
| A small face | `bmp_fgt_face_a` `b` `g` `m` 48x32 | `fgt2` 05-08, `bwl2` 0a-0d |
| A ball in a colour | `bmp_bwl_curve_ball`, `_blue`, `_red`, `_yer`; plain glassy ones `bmp_tgt_roulette_ball`, `bmp_adv_title_mnk_gawa` (green), `_spr_gawa` (blue) | `bwl2` 04-07, `nml` 0c |
| A button | `bmp_com_icon_button`; in text `p/BUTTON_A/a/` | same |
| A controller | `bmp_how_cont` 272x208, `bmp_sel_chara` has small ones | `sel2` 3e |
| A player's number | `bmp_rac_player`, `bmp_rnk_mini_player`: 1P to 4P in green, blue, red, yellow (28x16 cells), `bmp_fgt_player` also COM; `bmp_nml_game_player` small and pale. All the big ones are one picture. 1P to 8P and COM in every ball colour: `draw_player_badge` (`src/screens/player_badge.hpp`), built from these | `sel2` 3d (1P-4P COM MY VS), `tennis` 00-03 38-3b |
| A place | to 5th: `Font::mini_places`, `race_places`, `rank_places`; big `bmp_nml_game_rank` 1st 2nd 3rd, `bmp_rac_result_rank` to 4th | **to 8th**: big `boa` 18-1f, small `boa` 16; the same in `rac` 28-2f, 17 |
| GOAL!! | `bmp_nml_game_goal` | `nml` 11, `boa` 17 |
| RESULT | `bmp_nml_game_result_e3` (on wood) | |
| A new high score | no NEW RECORD picture exists. Closest: `bmp_rnk_mini_icon_best` (BEST LAP), `bmp_rnk_mini_icon_star` (star in a red disc). Use `Font::asc_72x64` | `sel2` 3c (CHECK!!) |
| WIN, LOSE, DRAW | `bmp_glf_sheet_win` `_lose` `_draw` (small), 1st to 4th to match | big: `bbl` 73-75 09, `tennis` 1a 1c; FINAL ROUND FIRST: `tennis` 5f-65, `bbl` 6a-70 |
| Banana | `bmp_com_banana_01` 128x128, `_10` the bunch, `bmp_fgt_banana` 20x28 | `nml` 01 24x24 |
| A clock | `bmp_nml_icon_bombtimer` + `Font::num_26x38`; cracks `_bomb_hibi`, pieces `_bomb_part_a`-`j` | `nml` 0f 0d 0e 0b; `boa` 15 (a small plate with a clock) |
| A spark, shine | `bmp_fgt_shine`, `bmp_sel_shine` 16x16 | `boa` 11 |
| Confetti | none; the originals' is 3D (game 1 `effect.c`, ET_PAPERFRAG) | |
| Ranking sign posts | `bmp_rnk_lines` (swooshes), `bmp_rnk_ball_*` (R A N K I N G balls) | `rnk` 29 (wood swoosh), 2f (RANKING) |

## The fonts worth knowing

| Font | Looks | Good for |
|---|---|---|
| `text` | white rounded, 24x24, everything + buttons + colours | sentences, names, settings |
| `asc_72x64` | shiny blue-white capitals with a dark edge; take any colour well | banners |
| `asc_32x32` | white capitals, dark purple edge | titles |
| `asc_20x20`, `num_22x22` | wide white capitals with a black edge | the HUD |
| `asc_16x16` | small, with lower case, purple edge | HUD lines, small print on the game |
| `rank_32x32`, `score_num` | plain white round capitals, thin digits | tables |
| `asc_30x31`, `num_26x31` | steel | rankings |
| `num_26x38`, `num_16x22` | flat orange digits | clocks |

Scaled text stays sharp to about twice its size at 1080p; above that `asc_72x64` is the only one that does.
No font has accents or anything beyond ASCII but Japanese kana and some kanji in `text`'s picture.

## The banks, game 1

| Bank | Holds |
|---|---|
| `com` | fonts, buttons, faces, bananas, three wood panels, text boxes |
| `adv` | the title: sky, the logo's letters and their balls one by one, speech clouds, SEGA and AV logos |
| `end` | logos |
| `rnk` | the rankings: steel fonts, coloured mode bars, places, list rows, the round RANKING letters, the garden, the logo |
| `sel` | the menus: wood panels, course tabs (`kiwaku_be_e` ...) and discs, mode words in blue script (`playmode`), monkey names (`chara`), wreaths, TV noise |
| `nml` | the stage HUD: bomb, course squares, GOAL, RESULT, 1st 2nd 3rd, fonts |
| `bwl` `rac` `bil` `fgt` `glf` `tgt` | each party game's HUD; `rac` also item icons and road signs, `bil` the numbered balls, `tgt` item icons, radar, altimeter |
| `how` | how to play: cards, item icons 40x40, the controller |
| `cmd` | the side flowers |

## The banks, game 2

`com`, `rnk`, `bil`, `fgt`, `glf`, `tgt`, `rac`, `how`, `adv` are game 1's again with other pictures mixed in, so a
number is not the same thing in both. New or different:

| File | Holds |
|---|---|
| `nml` | its stage HUD: wood round frames, orange TIME digits, half-ring, ball, banana, story marks |
| `sel2` | its menus: icons in gray-white for every mode of every party game (14-32), wood plates and discs, the hand, sunflower wreaths, race tracks as outlines |
| `stm2` | the story's stage select: the world's triangle, big blue 1 to 10, WORLD |
| `save` | file select and name entry in yellow wood |
| `bbl` | baseball: its own cartoon words and digits, scoreboard, fields, special icons |
| `tennis` | its own words, digits, names, wood score boards |
| `boa` | boat: places to 8th, LIVE, TIME ATTACK, REPLAY, TIME BONUS, items |
| `dog2` `gun2` | dogfight, shooting: life bars, alerts, WARNING, RELOAD, sights |
| `fut2` `bwl2` `fgt2` `glf2` | soccer's score frame, the lanes, fight, golf (clubs, wind, power) |
