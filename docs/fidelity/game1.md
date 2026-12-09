# Game 1 stage backgrounds: audit

Truth: `the SMB1 decomp's src/bg_*.c`, `background.c` (night, ice, default), `effect.c` (the background effects). Ours:
`src/view/background.cpp`, `background_air.cpp`, `background_heat.cpp`, `pilot_sea.cpp`, `paradise_water.cpp`,
`water_light.cpp`, `effects*.cpp`, `target_view.cpp`. Checked with
captures of floors 1, 5, 10, 21, 31, 61, 71, 81, 91, 101, 116, 125 and Target (2026-12-08, scratch `game1bg/audit`).

Which stages use what (stage.h STAGE_LIST): jungle 35, water 21, space 21, master 16, night 15, ice 11, sand 11,
sunset 10, storm 10, blue sky (the arcade floors 10, 19, 20, 30, 49, 50, 60, 70, 80, 96) 10, pilot (Target) 5, bonus 6,
ending 1. The other old arcade backgrounds (bg_old_night, _sunset, _water, _storm, _ice, _sand, _space, _cave, _bonus,
_extramaster) have no stage: only the test menu's background picker reaches them. Not ported, on purpose.

Game 1's stage files have no texture scroll; mt_effect.c only flips mesh flags for the old arcade models. Nothing to do
there.

Order below: most visible gaps first.

## Left (2026-12-08, second pass)
1. Sand fountain's ring timing; the arcade sea's far fade (below).
2. The ending's water is ported with the master's but not seen: nothing here reaches the ending stage.

The GPU parts the second pass added: `SurfaceKind::three_waves`, `pilot_sea` and `paradise_water` (model.frag; the
paradise water is flattened in model.vert so its normals stay the model's), and `screen_whole` with `Quad::depth_fade`
(quad.frag, built twice, `quad_samples.frag` for a depth of many samples): a whole-size copy of the scenes and their
depth made between the scene passes, for quads drawn after it.

Physics check for the ports so far: a scripted run (`--stage 10`, `1`, `5`, 600 steps, rolling) logged the ball's
position each step with this branch's view code and with main's: identical, bit for bit (both passes).

## Blue sky (the arcade floors), bg_old_bluesky.c
- [x] Kites (effect_bird_kite_*): 16 kites over a spot three quarters of the first ring out, 5 apart in height,
  wheeling (harder when flying at the camera), sinking, then climbing back above the leader's ball.
  `src/view/background_sky.cpp`.
- [x] The cloud rings (effect_rotate_bg): six rings each tilted a random ±11 degrees and turning 0..15 a frame.
- [x] Sky, sea and rings follow the eye, as far below it as the eye is above level ground (userWork->matrices[1]).
- [ ] The sea's far fade (bg_old_bluesky_color_vtx: vertex colour by distance 750..4000 to white). Check.
- [x] The sky and sea models drawn.

## Pilot (Target), bg_pilot.c
- [~] The sea (PIL_SEA_*): the scene mirrored in the sea's plane (Frame::reflections), bent by three wave layers of
  PIL_IND_MAP_A sliding over PIL_SEA_MASK (drawn from the eye into a 256x256 picture), plus 7/8 of the sun's glint
  (PIL_WATER_SPEC) projected from where the light is mirrored. `src/view/pilot_sea.cpp`.
- [x] Its colour from high up (checked 2026-12-08): the sea's own colour at about half alpha over the deep floor,
  plus 3/4 of the mirror. Looking straight down the mirror shows the top of PIL_BLUESKY_A, which is deep blue,
  so the sea reads dark navy there, as in the original; it turns turquoise towards the horizon, where the
  mirror shows the sky's pale lower band. The swap tables (gxcache.c: SWAP1 is RGB with alpha from red) match.
- [x] Nothing in the mirror is cut at the sea: GX has no clip plane, so under-sea things show whole (the thin
  wavy line at the horizon was our clip's edge). Effects are still left out below it, as effect.c does.
- [x] The ball's ripples (rend_efc_pilot_sea_main, draw_pilot_sea_ripples): a pool of 256, one more when the
  ball's speed times 4/(1+height) adds up past 1, PIL_HAMON_* and PIL_IND_MAP_B/C drawn over the waves at
  0.8 of their brightness, growing, turning and fading. Every flying ball makes them, not just the watched one.
- [x] The wings in the mirror (pilotDrawHook = pilot_queue_wings) while the watched ball is above the sea.
- [x] Islands and reef (PIL_ISLAND_A..C, PIL_SANGOSYO_A) drawn with the stage.

## Sand, bg_sand.c
- [x] Heat shimmer (bg_sand_heat_*): after all the 3D, the view and its depth are copied and the copy drawn back
  over it, bent by SND_KAGE_LOW_MAP_A (6x4 over the view, drifting, moved with the camera's turn), alpha 5/8 times
  the depth's middle 8 bits of GX's 24 (so it bands up close, as the original). Only in a view that fills the
  window: the original leaves it out with two or more players. `src/view/background_heat.cpp`.
- [~] Fountain (bg_sand_draw_fountain_node): sheets and rings drawn; the ring timing per section (6 per fountain,
  speed from the water's slide) simplified. **Partial.**
- [x] Pyramid haze sliding.

## Master, bg_master.c
- [x] Paradise water (effect_bgmst_water: MST_YOUSAI_WATER_C flattened 20 below MST_PARADISE_A/B, its normals
  looking up a sparkle picture warped by the cloud picture, the bend turning a full circle every 256 steps): the
  pools on the islands. `src/view/paradise_water.cpp`.
- [x] Cloud layers (MST_BOTTOMCLOUD_, MST_PARADISE_CLOUD_, up to 8): direction random within ±22 degrees, a new one
  at twice the speed at 11 s left, eased at 5% a frame.
- [~] Cloud makers' sprays: picture slides 1/240 a frame ×(1..1.2) with a small random drift and a 0.9..1.1 size; the
  back one mirrored. Ours: plain slide. **Partial.**
- [x] Mini clouds puffed out of the makers.

## Ending, bg_end.c
- [~] END_PARADISE_ water (effect_bgend_water), as master's with the ending's numbers (12x, 0.5 bend). Ported,
  not seen: the ending stage isn't reached.

## Jungle, bg_jungle.c
- [x] Clouds (JUN_FIG_CLOUD_, the first two slide, others stand): direction random over half a turn, at half time
  a new direction at twice the speed, eased at 5% a frame.
- [x] Lens flare.
- [x] Grey wash on continue/game over (not reached by us).

## Sunset, bg_sunset.c
- [x] Ground and cloud layers (SUN_GROUND, SUN_CLOUD_, up to 8): direction random over half a turn; at 11 s left a
  new one at twice the speed, eased at 5% a frame.

## Storm, bg_storm.c
- [x] Rain: 64 drops in a 6×9×6 box tiled 7 ways, drawn within 6 of the eye, each streak from where it is to where
  the camera saw it a step before (the step cameras the sparks use), so a turning camera stretches it.
  `draw_storm_rain` in `src/view/background_air.cpp`, drawn by the view, never in mirrors.
- [x] Ripples on the stage under the camera, fires.

## Water, bg_water.c
- [x] Caustics, the sea top from below, bubbles from the subs, lights on chains.

## Space, bg_space.c
- [x] Meteors, the saturn's wobble, lens flare, fortress core.

## Night, ice, bonus
- [x] Night windows; ice is the default background; bonus star points pulsing.

# Game 1 menus and screens: audit

Truth: the SMB1 decomp's src adv.c, hud.c, sel.c, sel_ngc_rel*.c, sel_stage_rel*.c, course.c, pause_menu.c, name_entry.c,
ending*.c, bmp_list_sel.c, camera.c (camera_func_52, the menus' camera). Ours: src/screens (title.cpp, menus*.cpp,
pages*.cpp, page_monkey.cpp, banners*.cpp, stage_hud*.cpp, pause_menu.cpp, fade.cpp), src/view/menu_stage.cpp.
After (g1menus): scratch g1menus/after: monkey_sheet.png (walking in, the sheet sliding), monkey_pick_sheet.png
(MeeMee picked: cheers), settings_sheet.png, video_sheet.png (sliding in), monkey_wide_ui150.png (1280x720, UI 150%),
monkey_43_ui50.png. Captures before (2026-12-08, lavapipe, 640x480, --fps 60) in the scratchpad's g1menus/before:
title_sheet.png, first_sheet.png, main_sheet.png, monkey_sheet.png (the first 120-240 frames of each),
intro_sheet.png (`--stage 1`, frames 0-420), goal_sheet.png, fall_sheet.png.

Status: **done**, **partial**, **missing**, **wrong**, **ours** (the owner's design: one set of menus for both games,
no lives, continues or GAME OVER; docs/features.md), with what of game 1's look still applies. Job: small, medium,
large. Most visible gaps first.

## Gaps, most visible first
1. Character select's four 3D monkeys (sel_ngc_ape_thread): **done** (g1menus) on the Monkey page in game 1's look
   (screens/page_monkey.cpp draw_monkey_row): the four stand under the sheet at the original's spacing and size
   (smaller where the sheet leaves less room), walk in from far off over 15 steps, picked one ready (select motion 4),
   the others waiting (5), one just picked cheers (1) for 30 steps; own shirts (colorId 0). They are in a scene lifted
   over the backdrop picture (which is 2D here), so that scene draws the backdrop and its dim again behind them.
   Left: they don't walk back out on leaving (the page closes at once); the original's y (about 200 of 480, where our
   sheet is) is moved down under it.
2. The menu windows' slide: **done** (g1menus) in game 1's look: the Monkey sheet eases in from the left 0.075 of the
   way a step (sel_ngc_window_main, from x -544); the settings pages (Options, Video, Sound, Controls, Stick, pad and
   key binding, Enhancements, Leaderboards, game options) come in from the right over 30 steps, 2 x the steps left a
   step, and from the left when coming back to one (option_menu_slide). The footer stays. Left: the page going away
   doesn't slide out (ours draws one page at a time).
8. The Extra intro (game.c submode_game_extra_init/_wait_func, hud.c hud_show_extra_stage_scroller): **done**
   (g1extra). A World phase, StageEnd::extra_intro (world/extra_intro.cpp; wire 62): after the course's last goal,
   600 steps over the last floor with every ball held 10 over the start, still, the monkey facing the start's way
   (ball_func_13; a party's in a row 1.5 apart, ours), the stage moving. The leader's A between 120 and 540 jumps it
   to 540 (World::end_skip keeps when, so what moves keeps its real steps). view/extra_view.cpp: camera_func_51
   circling the seat's own ball. screens/extra_intro.cpp: the five huge faint EXTRA STAGE / MASTER STAGE lines
   (extraStageScrollLines) made every 120 steps until a skip, scrolling left; the character's speech
   (extraIntroSpeech, expertExIntroSpeech, masterIntroSpeech) in game 1's text box (screens/speech_box.cpp, a port of
   textbox.c's draw_textbox for TEXTBOX_STYLE_CENTER_DOWN: growing in over 30, typed two letters a step, the tail
   fading in over 15, swapped at 300, closed at 540); fades in from black over 120, out over 60 with the music, Extra's
   first floor in over 30. Song: the background's + 1. Game 2's GO TO THE EXTRA STAGE (menus2.md 3) uses the same
   phase. Seen: scratch g1extra/sheet1.png (the whole 600, `--course beginner --floor 10` with that floor swapped for
   stage 1 in a throwaway build so a straight script reaches the goal), skipsheet.png (A at about 250: the box closes,
   the fade, Extra 1), final_sheet.png (after merging main, 960x540), twosheet.png (game 2's).
3. The ending (ending.c, ending_camera.c, ending_dialogue.c): **partial** (g1ending). A World phase,
   StageEnd::ending (world/ending.cpp, ending_scenes.cpp, ending_actors.cpp; World::ending, plain bytes): where
   game 1's course would show its results with no Extra to go to, the party goes to stage 198 and plays the
   original's states on modeCtrl's timer. The monkeys' motions are numbers in the world (stage/ending_data.cpp
   reads their frames and rates from motdat/motinfo, group 7 mapped as mot_ape_8008BAA8 does), so the states
   that wait on a motion's frame (Advanced's three ball breaks, its end) wait the same on every machine. The
   leader's A turns the speech's pages (30 steps apart, as modeCtrl.unk18); nothing else skips, as in the
   original. The talker is the leader's monkey; its lines are the party's lines by difficulty
   (characterDialogues[0..2]: there are no play points, so the solo play-point speeches never come). View
   (view/ending_view.cpp): the monkeys posed at the world's frames, the camera following the aims
   (ending_camera_place/_move, eye and look eased, on a joint, or held drifting), the bananas (the Beginner's
   floating down with the camera on it, Advanced's and Expert's falling round the camera and riding down in
   front of it), sparkles while one floats. HUD (screens/ending_screen.cpp): the lines in game 1's text box,
   under the monkey at Beginner and Expert (CENTER_UP at 320,322), over it at Advanced (CENTER_DOWN at
   320,160); in from black over 30, out to white over the last 30. Song 68, the ending's sounds by number.
   Then our results (until name entry). Seen: scratch g1ending/beg_sheet.png (the whole Beginner ending),
   adv_sheet.png (Advanced: the rise, three breaks, the speech). g1ending2 added Expert's rest, states 19-30
   (world/ending_house.cpp, view/ending_house.cpp): the house is bg_ending's STONE_GATE with its door WALL_PARTS
   (ending_hgate_*: dropped, shaking, the door swinging open for the walk-in and knocked off at the end), the
   bananas piled in it (the stage file's list at 0x8C/0x90, Stage::house_bananas, HOUSE_BANANA/SEAL_BANANA, with
   INSIDE_BANANA) shaking and then tumbling out (ending_banana_main's kinds 1-3, their bumping and the floor),
   the three walking in (charaSpawnPos2), GonGon walking up and knocking the door in (his chain of motions and
   their sounds by frame), the three sitting in the house with AIAI_BNN and GAL_BNN in hand, and the ape and
   gorilla cameras with the white fade over 120. Camera moves that need what only the view knows (the camera's
   own look and eye, a joint) are EndingAim::glide. The smaller gaps: the face close-up over Advanced's end is a
   second scene over the view (draw_ending_face, the face showing through at 1 - face, its approximation of the
   original's screen copy laid back over what is far); the ball breaks into its two halves (ET_ENDING_BALLFRAG,
   view/ending_pieces.cpp); the Beginner's banana is OBJ_BANANA_ENDING from common's Naomi models; the
   monkeys turn their heads to the camera or a point (ape_face_dir via turn_monkey_head), blend into each new
   motion over motinfo's blend frames, and cast their joint shadows (polyshadow01 under 14 joints, the
   charaJointShadows tables). The START sign no longer shows over the ending. Seen: scratch g1ending2/
   exp_sheet*.png. The staff roll after it: **done** (g1roll), see 9. Left: the face close-up's near-pixel rule (the original keeps the face
   solid over what is nearer than 10). g1names looked again (scratch g1names/beg_a.png, adv_a.png, exp_a.png,
   gor_a.png): Beginner whole, Advanced with the pages turned every 150 (the face close-up over its end shows),
   Expert with no START sign and the fades in, and with `--monkey 4` (captures only) the gorilla camera on
   GonGon. The START sign showed under the results after an ending; hidden there now.
   bugs1 (2026-12-09): the ending is framed at the original's 60 degrees whatever the Field of view setting (at the
   owner's 110 the Beginner speech's close-up, the eye a unit from the monkey at (0, 20.75, -61), showed the stone
   ring under the giant OBJ_BANANA_ENDING, which sits at the monkey's (0.15, 20.07, -60) at 0.4 as in
   ending_banana_main). On the ending's first step stage 198's anim groups are reset and posed at its clock's 0
   (ev_stage_init, ev_stage_main); they had been the last floor's.
   ending3 (2026-12-09) looked at what bugs1 left, on lavapipe, `--fps 60 --movie` (scratch ending3/):
   - Stage 198's parts: its model list names BASE, null, null1725, POLE, STAGE_FLOOR and WALL; only STAGE_FLOOR is
     in st198.gma (there is no st198_p.lz), so the others are drawn by neither game. STAGE_FLOOR is the round floor
     at the middle: a disc of radius 6.27 at y -0.4..-0.9, sunk inside a low ring (3.4..3.9). It is a plain GMA
     model (no mirror: the stage has no mirror list or wavy mirrors, so rend_efc_mirror_enable adds nothing), lit,
     vertex coloured, with a view-specular layer; its pictures are whole (no alpha 0). Around it lies the paradise
     (END_PARADISE_A, a background object at 0.0408 scale, -2.27 down) with a flat pit floor under the middle at
     y -2.27, and the ending's water (END_YOUSAI_WATER_C flattened 20 below the island, y -3.09) under both.
     Ours draws all of it: Expert's opening orbit shows the ring and the sunk disc with the three balls rolling
     round it (exp1_sheet.png 61-181); without STAGE_FLOOR (a throwaway build) the paradise's pit floor shows
     instead (nofloor.png), so neither shot is "nothing". The owner's floorless ring wasn't reproduced here; it may
     be the real GPU only (captures run on lavapipe and may not use --gpu).
   - Expert's falling gate is seen: state 18 starts about frame 300 of the tapped movie, the camera cut to (0, 0, 6.5)
     under the gate at 9.6 and following it down for 60 steps (ending_state_expert_fallbanana_main copies the
     gate's place to the look each step from 478 to 421), the gate landing in the ring by 354 (exp1_fall.png).
     540-720 is after the 360 and 300 cuts: the look rises to 40 over the falling bananas, where the gate isn't.
   - The Beginner banana: OBJ_BANANA_ENDING's two meshes test depth LEQUAL and write it (the mesh word at 4: compare
     4, bit 0x4000000 clear), back faces culled as ours, drawn opaque once taken (opacity 1, nlObjPut), so the
     original draws it as we do. Late in the speech the stone ring, 20 below, runs exactly along the banana's lower
     edge; drawn without the background objects, the banana's pixels are the same (68 of thousands differ, none
     where the ring is: beg1000_crop.png, begnobg_crop.png), so the ring isn't showing through it.
4. Name entry (name_entry.c, game.c submode_game_nameentry_*, camera.c camera_func_31-37): **done**
   (g1names, g1rank). StageEnd::name_entry (world/name_entry.cpp, World::names, plain bytes). As the ending starts each
   player is asked for a place (Player::record); their own machine answers from its table (records.cpp
   course1, game 1's three by difficulty, Master in Expert's, s_defaultNames' defaults, kept as "---" until
   named; appended to records.txt as "course1" lines, game 2's lines load as before). After the ending those
   with a place go to stage 199: dropped from 10 over the start, the camera at the start's swapped place
   (31/32), then round the ball (33/34) from 180, GO at 0; the 48 buttons (44 with letters) are pushed by the
   ball (stobj_nameent_btn_coli: in past 1 lights it, a letter, 0x33, the ball thrown back), spring back,
   light up in turn and flash by globalAnimTimer as the original; three letters, then the camera from the
   goal (37) and the back arrow flashing; the goal or the 60-second clock ends it (empty: "A.V"). Then the
   ball rolls to the camera under the ranking (330, A closes it from 97), then GAME OVER's white over 120 and
   the menus. Everyone with a place rolls at once, each on their own letters. HUD
   (screens/name_entry_screen.cpp): ENTER YOUR NAME! at 320,144, the row being entered sliding in at 120
   (rank, letters, floor, score, the monkey's face at the cursor), PLEASE ENTER YOUR NAME, GO, the table.
   View (view/name_entry_view.cpp): the BUTTON lit by its colour, the FONT_ letters over each standing up,
   stretched away when taken and back after 15. With no place: our results, as before. Not yet (before g1rank): the table's
   RANKING letter balls, title bars and slides (ranking_screen.c's entries come in one by one; ours fade);
   the taken letter flying to the ball (ET_GET_NAMEENT_CODE); the button's glow disc (circle_white); the
   censored names; our clock over the entry row's middle (not checked against the original's layout).
   Seen: scratch g1names/nam_*.png. g1roll: the letter sounds are 0xC83C and 0x503D, the original's numbers
   with SoundReq's loudness in bits 11-17 (25 and 10 over the usual); the ending's, the roll's and name
   entry's sound cues carry those bits now (stage_sounds.cpp). The GAME OVER banner (hud_show_game_over_banner:
   red 255,0,32, 72x64 letters at 320,240, in over 30, in front of the white) shows over the ranking's fade.
   With nobody taking a place, the original goes from the roll's white to submode_game_over: the white held
   120 steps (its fade is already done, so no new one), GAME OVER over it, song 0x2A, 0x240 at 90 left, then
   the title. Ours: NameState::gone, the same, then the menus (in place of our results). Name entry after a
   game over without an ending can't happen here: there is no game over (features.md).
   g1rank finished the presentation. The ranking is screens/ranking_screen.cpp, a port of ranking_screen.c:
   the title bars wiping across 21 a step in a white flash easing to the difficulty's colour (0.045 a step;
   shaded left to right in 32 strips), the difficulty's word from rnk_obiword riding them, the RANKING letter
   balls dropping from random heights, bouncing and settling upright, the lines and heads fading in over 30, the
   rows sliding in 12 steps apart, and all of it going out at the close (A, or the counter's 96). The row being
   entered (draw_name_entry_hud) slides in at GO, the monkey's face eases to the next letter and swings on its
   pin (unk38/unk3C), flies off to 736 at the goal, and the row and heads move down to their place in the table.
   NAME ENTRY (hud_show_name_entry_banner: NAME over ENTRY, green, READY's motion, sounds 4 and 5) and the bar
   along the bottom from 120 (hud_show_name_entry_info: NAME ENTRY, YOU ARE THE GREATEST! and so on, the
   difficulty square, the clock in 72x64 letters at 600,456 going blue, yellow, red, TIME LIMIT; each sliding
   in from 320 off at 10 a step); the normal HUD isn't drawn in name entry, as the original. The taken letter
   flies to the ball (ET_GET_NAMEENT_CODE: view/name_entry_view.cpp, rising over 60, turning, shrinking
   away), the buttons' glow discs (circle_white pulled 1.179 towards the eye, sized and tinted by the button's
   light), and the censored names (SEX, XXX, XX and so on become ---, world/name_entry.cpp). Seen: scratch
   g1rank/nam_sheet.png (the banner, the bar, the row, letters taken and flying), rank_sheet.png (the clock
   running out, the ranking in and out, GAME OVER). On a wide window the rows' slides are stretched by the
   window's width so they start and end past its edges (ranking_slide); the bars stretch to the window, the
   difficulty's word on them keeps its 4:3 place.
5. Attract loop (adv.c): the warning and logo (submode_adv_logo_*, update_av_logo_pos_and_sound,
   hud.c sega_logo_sprite_main, logo_plus_sprite_draw), the opening demo with the monkeys and its text boxes
   (submode_adv_demo_*, run_cutscene_script, adv_ape_thread, eieipu_sprite), the how-to (submode_adv_info_*),
   built-in replays and rankings (submode_adv_game_*, submode_adv_ranking_*). **Partial** (g1rank, attract,
   attract2, attract3, attract4): the how-to, the replay and rankings, the opening demo, then the title; the logo scene (below) only when the
   disc has no replays. After 1200 steps on the title (Game Start's up and down leave at least 300, as the
   original) it fades to black over the last 30.
   The how-to (attract3: screens/attract_howto.cpp, submode_adv_info_*): 4380 steps on ST_150_TUTORIAL in a World
   of its own, run by the stage's own parts (groups, ball, bananas, goals, camera, monkey; never step_world, never
   the party's World). The stage leans to world.c's tutorialStickInputs splines as seen from the camera
   (world_sub_input_main's tutorial path), so the ball really rolls, climbs, falls off and is set down at
   (14.5, 2.5, -13.5) for the second go (ball_func_16 at 585, the black dip 600-585, 820 jumping to 600), then
   reaches the goal and rises at 90. The camera follows without turning to the monkey's heading (camera flag 2),
   watches the fall (camera_func_4) and the goal (14). infoScript's 18 English lines come in text box 1 (320, 210;
   200 and 180 for the last two; "Make sure not to fall off!" spiky): a box closes and the next grows in (state
   21), one row high, so a two-line text types its first line for 16 steps while it scrolls up and fades, then
   types the second. "Control description!" (orange, plain box at 320, 60) between two monkey faces at 142 and 498
   that drop in at 4320 and swing (monkey_sprite_draw's adv path), slide away at the end. The pad
   (u_draw_tutorial_button_and_joystick): common.gma's lever_analogue on its base, at -0.0055, -0.003, -0.718
   through a 1 degree lens, leaning with the recorded stick and the stage, turning over to the button and its base
   for the map lines (state 1; state 2 the A button pressed down to a quarter). The copyright line and SEGA's at
   the bottom (hud_show_adv_copyright_info) and the blinking "Press Start" in a thin-bordered box at 320, 410
   (hud_show_press_start_textbox(0)), again under the first replay; ours closes as the rankings open, where the
   original doesn't close it (it would cover their fifth row). Out to black over 31 with the song at 30, then READY. `--attract 4`
   starts on it. The minimap opens at its start, 24 higher than in play, and the script's lines zoom it (polish18). Missing: the faces' moods, the
   ghost stick following the player's own pad, the how-to's own song. Seen: scratch attract3/sheet_h2a.png,
   sheet_h2b.png, sheet_h3*.png.
   After the rankings, the opening demo (attract4: screens/attract_demo.cpp, adv.c submode_adv_demo_*): a World of its
   own for 2602 of its 2902 steps, in from black over 60, run by introCutsceneScript in the original's order: stage
   99's jungle, 71's snow, 61's desert and 101's space with only what is round the stage drawn
   (ADV_FLAG_SHOW_STAGE clear), the monkeys at their demoApe* splines in pose motions (new_ape_stat_motion(ape, 6,
   0, n)) with no ball round them, the white fades at 404/434 and 1276/1306; then Repulse, Exam-A, Choice and Bonus
   Hunting, the balls put where ball_func_demo_init puts them and rolled by the stage's own parts on
   lbl_801B8688's recorded leans (each ball's own, a fifth of the way a step). The camera is
   camera_func_attract_cutscene's splines, then camera_func_attract_level's, by the followed ape or on its own for
   the fly-bys; it cuts (no blending between steps) where its splines and the scenes do. PRESS START and the
   copyright as under the how-to. `--attract 5` starts on it. It waits for its song first (ours: 3 seconds at most);
   the bananas' text boxes at 165/220/275 with a banana in each, the blimp under AiAi and the apes' shadows are drawn
   (attract7, screens/attract_demo_draw.cpp), the level apes' look points, the space scene's turned joints and the title
   banner coming down over its end at 2602 for 100 steps (polish13). Missing: the banner's sound 0xA022. Seen: scratch
   attract4/demo_sheet1.png, demo_sheet2.png.
   Then a built-in replay
   (screens/attract_replay.cpp, recplay.c): the disc's recdata folder holds files of 15 `struct Replay` (0x6578
   bytes: a header with flags, stage, difficulty, floor, monkey and grade, then 720 ball frames of position,
   rotation and flags and 720 stage leans, a ring by time left). recdata.bin fills the seven slots once
   (recplay_init), then each loop reads 1-6 of a random file over the weakest (recplay_find_new_index's grade and
   floor counts), puts the best goal in the seventh, and takes 8% off every grade; u_choose_some_replay_index_1
   picks one that reached the goal (after the last one), _2 the next of five seconds or more that ended. It plays
   in a World of its own that the view draws (never step_world): in from black over 30, READY (120 steps, the
   camera_func_ready_init/main fly-in of 90 round the stage's sphere and down behind the start, the ball dropping
   in from 24), then GO (60) and the ball following the frames (ball_func_replay_main), the stage leaning as
   recorded (world_sub_9, a quarter a step), its groups at the recorded clock, its bananas taken as it rolls
   through them, the goal's clock showing the time left as it was (recplay_get_info_timer), camera 0 then 1
   behind the ball. At the goal (or time + 30) camera 14 watches it and the rankings come: submode_adv_ranking_main_func's
   2520 steps, Beginner's, Advanced's and Expert's tables (this machine's records) in turn on its timer (open at
   2520, 1620, 720; out at 2160, 1260, 360; closed at 2100, 1200, 300), raised 32 and without the white flash as
   gameMode 5 makes them, the game's logo at 8,8 rolled off left by the top bar (show_rank_title_logo). Under
   them, 180 steps after one ends (150 after the next, 180 again as each table opens, on a 32-step beat for goal
   replays) the next replay starts on a fresh stage, flat (world_sub_7), at most half the time left, with
   camera_func_44's pick: 5 (from a little off its path, drifting to where it ends) or 46/47 (chasing a point
   behind it on its path, then 14 at the last second), a new pick when the ball is lost or after 360. The stage's
   song plays (submode_adv_game_ready_init_func) and fades with the white over the last 30, then the title from
   white. Start goes straight back to the title. Faked: camera_func_44's 7, 16 and 48 are played by 5's drift.
   Missing: the later replays' focus blur, the minimap, the REPLAY banner, the
   goal's sounds and party ball. The copyright line along the bottom, slid by the bars under the rankings
   (copyright_sprite_draw). `--attract 1` starts on it. Seen: scratch
   attract2/sheet1.jpg (READY to the rankings), sheet3.jpg (the later replays).
   The logo scene (attract: screens/attract_logo.cpp, submode_adv_logo_*, update_av_logo_pos_and_sound,
   draw_intro_av_logo, sega_logo_sprite_main, logo_plus_sprite_draw): 840 steps after the rankings' white. On
   white, "PRESENTED BY" over the 512 SEGA logo; from 180 the NL model av_ball (common_p.lz, model 0x2C) rolls in
   from behind the camera (eye z 280, 1 degree high, s_bgLightInfos[0]'s light), z = 280(1 - sin), x turning
   -546 a step, sways right 120-240 of its roll and knocks SEGA away (squash 378-408, the slide left, sound 500
   at 380), PRESENTED BY fading; the 2D logos swap to the AV logo and the fifth strip of logo_plus256x40
   ("Created by") at 480, the ball rolls up close (z += 1.35, x turning +546) and the AV logo fades in over it
   600-630 while the backdrop goes white to (255,192,0) (sounds 498/499 left and right at 600); the rolling
   sound follows the ball (audio_roll from its speed, pan from x). In from the colour before over 30, out to
   black over 30; Start between 150 and 810 cuts to the fade out. No music. Drawn between steps. The memory
   card check is left out (no cards). Seen: scratch attract/logo_sheet.png, skip_sheet.png (Start at 300).
   At boot the title is game 2's (its first logo, menus2.md 7.2), so game 1's scene plays in the loop only;
   `--attract 2` starts on it. Missing: the opening demo (backlog: "The attract loops"), so the loop is title,
   how-to, replay and rankings, title, where the original's is title, how-to, replay and rankings, demo, title.
6. Course results: game 1 has no results screen of its own after a course (ending, roll, then name entry or
   GAME OVER). Game 1's courses always reach the ending now, so stage_hud_end.cpp's words show only for game 2
   and practice.
9. The staff roll (credits.c, game.c submode_game_roll_*): **done** (g1roll). A World phase,
   StageEnd::staff_roll (world/staff_roll.cpp, staff_roll_data.cpp; World::roll, plain bytes; wire 72): after
   the ending, on stage 197 (the bonus background), each player rolls their own, as the original's one
   player: the ROLL_FLOOR tiles slide under the ball (rollPos from -90 to 2900, 0.08 easing to 0.22 a step:
   about four minutes), the stick steers (0.01 a step past 60, else stick/6000, 0.98 drag, bouncing off
   x 9.35), 36 pages of the staff's lines in the stage's FONT_ letters fly in from z -99, drop one by one and
   land; 200 bananas a page at random x (OBJ_BANANA_01_LOD150 at its own size, as credits_draw_bananas) fly
   to the count when taken; a letter hit throws the roll back (credits_hit_*_letters, the check going on from
   the 7th letter as the original's reused counter makes it), spins the letter away, -10. FLOOR_TERMINAL at
   2900, GOAL, then by steps since the goal: Your Monkey Level and its name (60 levels by score) 20-400, the
   ball carried up with the camera looking up at it 300-540, the AV logo 540-800, SEGA and the copyright
   800-1070, white from 1040; the party goes on when every roll has ended. The ball turns as credits_turn
   does (in Ball::transform); the monkey's motions are our ball monkey's from the roll's speed, a hit, the
   goal and the rise. HUD (screens/staff_roll_screen.cpp): SUPER MONKEY BALL STAFF dropping in, READY, GO,
   the banana count with its shadow (cyan below 0), GOAL, the level, the logos; in from white over 27. Song
   0x46, the original's sounds, the rolling sound by the roll's speed. A skips once this machine has seen a
   roll to its end (progressFlags bit 1: records.txt's roll_seen, sent with the record answer). Split views
   show only their own ball. `--roll-from N` (captures, with --end-at) starts it at N. Seen: scratch g1roll/
   start_sheet.png (title, READY, GO, page 1 flying in), hit_sheet.png (two players steering into letters,
   split), goal_sheet.png (the finish, the level, the rise, the logos, white), gone_sheet.png (nobody ranked:
   GAME OVER over white, then the menus). Left: the hit's sparks and stars (ET 0x13, 0x2F) and the rising
   ball's (ET 0xA) are our goal sparkles; no shadow under each banana (BALL_SHADOW); the bonus background's
   lift and tilt (matrices[1] up 200, -0x900) and its reaction to a banana (background_interact); everyone at
   a machine hears every player's roll sounds.
7. The menus' title plank: game 1's title (sel_ngc_title_draw) is the wood plank with yellow text and a (32,32,0)
   shadow at +3,+3; ours matches. The plank does not move in game 1 (the swap is game 2's). Done.

## Logo, title, attract
| Original | Shows and moves | Ours | Status | Job |
|---|---|---|---|---|
| hud.c hud_show_title_banner, title_sprite_main/_draw | Letter balls fall in, bounce, then bob | title.cpp, over both games' logos | done (ours: the words) | none |
| hud.c hud_show_title_menu, gamestart/options_sprite_main | GAME START / OPTIONS | title.cpp's Game Start box | done | none |
| hud.c hud_show_adv_copyright_info, copyright_sprite_main | The copyright lines, fading on skip | title.cpp draw_title_backdrop | done | none |
| hud.c hud_show_title_screen_monkey_sprite | The ape icon (monkey_sprite_draw) at (142,60). Not the title's: only adv.c submode_adv_info_main_func calls it, at 4320 of the how-to | none | with the how-to (5) | small |
| adv.c submode_adv_logo_*, hud.c sega_logo_sprite_main | SEGA, AV logos with their sounds | attract_logo.cpp, after the rankings (the demo's place till it exists) | done (5) | none |
| adv.c submode_adv_demo_*, run_cutscene_script | The opening: the monkeys on the island stage, text boxes, bananas | none | missing (5) | large |
| adv.c submode_adv_game_*, _ranking_*, recplay.c | Built-in replays, rankings over them | attract_replay.cpp, title_attract.cpp after the title's 1200 | partial (5): cameras 7, 16, 48, focus blur, minimap, REPLAY banner | small |
| adv.c submode_adv_info_* | How-to on stage 70 | none | missing (5) | large |

## Main menu and mode select (sel.c, sel_ngc_rel_2/3/4.c)
| Original | Shows and moves | Ours | Status | Job |
|---|---|---|---|---|
| sel_ngc_start_menus | Stage 0xBE behind, camera_func_52 (eye 0,0,42 at the origin), song 4 (6 once all are unlocked) | menu_stage.cpp's garden, theme.cpp's songs | done | none |
| sel_ngc_create_plate, sel_ngc_plate_main/_draw | The picture plates, pulse when picked, flash when taken | menus_front.cpp, menus.cpp | done | none |
| sel_ngc_ape_thread, sel_ngc_main (unkBC, unkC0, apeStandX) | On character select the four monkeys stand in a row at x -1.59, -0.53, 0.53, 1.59, y 0.25, 2.75 in front of the eye, facing it; they walk forward 3 a frame over 15 frames, back the same way on leaving. Picked: motion 4; nobody's: 5; just picked: 1 for 30 frames (select motions) | page_monkey.cpp draw_monkey_row (1) | done (no walk out) | none |
| sel_ngc_pick_chara | The character's voice (0x4F with its bank) and 0x65 | sound_monkey_picked and ui_value's sound_change (0x65) | done | none |
| sel_ngc_window_main, windowPos | Windows slide 0.075 of the way a frame: description (320,392)-(320,608), number (320,194) from x 1180, course (218,366) from x -336, settings (320,234) from x -544 | pages.cpp page_slide: the Monkey sheet as the settings window (2) | done (Monkey page) | none |
| option_2.c option_menu_slide | Options screens slide in from ±930 over 30 frames, out the same way | pages.cpp option_slide for the settings pages (2) | partial (no slide out) | medium |
| sel_ngc_char_bar_*, sel_ngc_flower_ring_main | The players' bars with the flower rings, fading in 15 | the Monkey page's rows | ours | none |
| sel_ngc_monitor_*, floor/race/fight_preview | The preview monitor, closed ones as noise | practice_menu.cpp | partial (noise unchecked) | small |
| sel_ngc_level_button_main | Level buttons tilt while sliding, pulse | menus' plates | partial | small |
| sel_ngc_play_points_* | Play points box | none (no play points, backlog) | ours | none |

## Stage select (sel_stage_rel*.c)
The debug stage select (course icon and stage name sprites): a test menu, not reached in the original's play. Not
ported, on purpose. Our Practice menu stands for it.

## Stage intro (course.c, hud.c)
| Original | Shows and moves | Ours | Status | Job |
|---|---|---|---|---|
| camera_func_ready_main | The fly-in round the stage | view.cpp | done (intro_sheet) | none |
| hud_show_stage_name_banner, floor_intro_sprite_*, final/bonus_floor_sprite_main | FLOOR n letters come in one by one, FINAL FLOOR, BONUS FLOOR | banners.cpp | done | none |
| hud_show_ready_banner, hud_show_go_banner | READY, GO | banners.cpp | done | none |
| hud_show_normal_mode_info | Score, clock, bananas, speed, floor | stage_hud*.cpp | done | none |
| course.c show_play_points_textbox | Play points text box after a course | none (no play points) | ours | none |

## Goal, fall-out, time-over, continue
| Original | Shows and moves | Ours | Status | Job |
|---|---|---|---|---|
| hud_show_goal_banner, goal_sprite_draw, warp_sprite_main | GOAL, the warp's JUMP and echoes | banners.cpp | done | none |
| hud_show_goal_score_info | The score tally | banners.cpp draw_goal_score | done | none |
| hud_show_fallout_banner, hud_show_time_over_banner | FALL OUT, TIME OVER | banners.cpp | done | none |
| hud_show_perfect_banner, bonus_finish_sprite_main | PERFECT, BONUS FINISH | banners.cpp | done | none |
| hud_show_replay_text | REPLAY during the goal replay (game.c submode_game_goal_replay_init) and the fall-out's | banners.cpp draw_replay_text (FONT_ASC_20x20, 760 to 624 at 460); the replays themselves: world/stage_end.cpp StageEnd::goal_replay and the fall-out's 270, view/goal_replay.cpp (recplay's ring, cameras 5, 7, 16-20). See menus2.md section 3 for what is left | done | none |
| hud_show_continue_interface, hud_show_game_over_banner | Continue? and GAME OVER | dropped (features.md); the sad monkey joke only | ours | none |
| hud_show_1up_banner, hud_show_hurry_up_banner | 1UP, HURRY UP | banners.cpp | done | none |
| hud_show_extra_stage_scroller, submode_game_extra_* | The Extra intro (gap 8) | world/extra_intro.cpp, screens/extra_intro.cpp, view/extra_view.cpp | done | none |
| hud_show_competition_result | Competition's results | none (Competition is our party race on courses) | ours | none |
| u_show_practice_mode_score_info | Practice's BEST SCORE (20x20P at 98,66, 0.8, (255,192,0); the floor's best under it at 96,92 in 22x22; the letters flash red when beaten, with sound 0xA11D and a song change) under the score, when the floor has a best | none | missing (needs a practice best per floor) | small |

## Pause (pause_menu.c, hud.c pause_menu_sprite_*)
pause_menu.cpp ports the drop-in, the face cursor, the sounds (0x70, 0x6F, 0x6E), the frames by item count; the page
is ours (more items). Done.

## Name entry, ranking, ending
Name entry (4): partial; ranking in adv and options: missing; ending (3): partial; staff roll (9): done.

## Party games' intros and results (game 1)
Covered by docs/fidelity/party.md (Race, Fight, Target, Billiards, Bowling, Golf: intros, banners, results). Game 1's
Race still shows its results over its podium (no prize-giving; that is game 2's). Nothing new found here.

## bmp_list_sel.c
The sel bank's 59 pictures are all named in src/screens/bitmaps.hpp (bmp_sel_*). Unused by ours: the flower
rings (sel_flower1-4), the character bar (sel_chara_bar), sel_player/_x and the noise frames; they belong to the
character select layout, which is ours.
