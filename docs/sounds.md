# Sounds and music

What the discs have to play. The names are the original programmers' own, from the tables in the two games' programs;
the sense of them in the first section is from where the code plays them. Nobody has listened to them all: where a name
says little (`etc_0_43`), it is a guess or left alone.

- `audio_play(audio, sound_ready)`: the ones with a name in `src/audio/sound_ids.hpp`.
- `audio_play(audio, sound1(510))`: game 1's by the number in its code. `sound2(880)`: game 2's.
- `audio_play(audio, sound_fx1(757))`: a recording no number plays, by its place in the banks.
- The banks of both games are in memory once the discs have been read, so any screen can play any sound.
- Game 2's Monkey Baseball and Monkey Tennis have banks of their own (`snd/mkb/bball`, `tennis`), numbered from 0 on
  their own: `sound_bball(95)`, `sound_tennis(131)`, at the effect's own volume. Their songs are DTK `.adp` streams
  (`snd/adp/bbl_*`, `tns_*`), game 2's tracks from `music2_adp_first` (music.hpp).
- Game 2's party games (`src/audio/party2_sounds.cpp` and one file each) follow the decomp's calls; what they share
  (`sound_place.hpp`): sound_get_pos_pan's volume and pan from the player's camera, loops kept on or off, lines said
  a while later.

A few ids are in the tables but their recordings were left off the disc (the "SEGA" and title calls, "Player 1 wins" in
game 1); they play nothing and are not listed (the full list: "Sounds asked for that play nothing" below). Seconds follow each name. `loop` goes on until `audio_stop`.

## The useful ones

Monkey sounds need `args.monkey`: 0 AiAi, 1 MeeMee, 2 Baby, 3 GonGon.

| Sound | Id | Where the original plays it |
|---|---|---|
| banana, bunch | 3, 57 | picked up; the monkey then says 31 or 32 |
| extra life | 14 | the 1UP banner |
| goal tape, party ball | 295, 22 | the tape breaks; the ball opens |
| flying off | 294 | the ball goes up out of the stage after a goal |
| falling | 21 | off the edge, under the announcer's "fall out" (12) |
| landings | 105, 47, 20, 19, 18 | hardest to softest |
| bumps | 23, 24, 26 | the monkey, harder each time |
| rolling | `audio_roll` | three loops mixed by speed |
| score counting | 103, 46 | a tick a step |
| cursor, accept, back | 108, 106, 107 | every menu |
| setting changed | 101, 102 | one up, one down or back |
| pause on and off, its cursor | 112, 111 | |
| ready, go | 4, 5 | race has others: 488, 487 |
| goal, fall out, time over, game over | 8, 12, 11, 13 | |
| hurry up | 7 | with 6, the clock's ticking |
| zero to nine | 35 to 44 | the countdown; ten to twenty are fx 757 to 767 |
| bonus finish, congratulations, perfect | 69, 70, 72 | 489 is a longer "congratulations" |
| finish, result, draw | 510, 480, 465 | |
| player one to four | 490 to 493 | |
| new record, best record, rank in | 485, 483, 494 | for the scoreboard |
| you win, you lose, win | 497, 496, 495 | |
| round one to twenty | 390 to 409 | 388 is "final round" |
| sudden death, ring out, fight | 410, 389, 387 | |
| too bad | 474, 475 | |
| crowds | 193, 194, 198 | applause, a lot of it, a cheer; 197 boos; billiards has more: 333 to 335, 344 |
| fireworks | 171, 172 | |
| race lights | 222, 223 | red, green |
| rain, thunder | 76 loop, 77, 78 | the storm stages |
| jungle | 503 loop | and 502, one bird; golf has the same two |
| machinery | 65, 66, 67 | on the stages Spiky, Twin Attacker and Factory, in time with what moves |
| monkey cheers | 27, 88, 89 | a goal |
| monkey in trouble | 28, 29 | time over, falling |
| monkey about to fall | 58, 59, 63, 83 to 87 | wobbling; `ochisou` in the names |
| monkey laughs | 82 | |
| monkey chosen | 79 | the character select |

Game 2's, as `sound2()`. Its ids below 576 are game 1's own with the same meaning, so use game 1's for those.

| Sound | Id |
|---|---|
| player 1 wins, player 2 wins | 880, 881 |
| nice, good, great, fantastic, wonderful | 888, 889, 890, 886, 887 (the last is "wonderful goal") |
| almost, so close, oh no | 883, 884, 894 |
| goal, sung | 891, 892 |
| time up, game set, half time, kick off | 882, 878, 877, 873 |
| first match to final match, champion | 940 to 943, 947 |
| let's go, let's start | 747, 748 |
| success, bonus, bonus score, speed up | 766, 760, 761, 762 |
| story, challenge, practice, master | 826, 827, 828, 841 |
| the twelve party games | 829 to 840 |
| button, warp, menu spin | 790, 791, 792 |

## Music

`audio_music(audio, Game::one, 20, 0.5f)`. Game 1's songs start at even numbers; the odd one after skips the opening.

| Track | Song | Track | Song |
|---|---|---|---|
| 0 | theme | 38 | Master |
| 2 | the attract mode | 40 | continue? |
| 4, 6 | the menus | 42 | game over, once |
| 8, 10, 12 | race, fight, target select | 44, 46, 50 | race, fight, target |
| 14, 16, 18 | billiards, bowling, golf select | 52, 54, 56 | billiards, bowling, golf |
| 20 | jungle | 48, 58 | `omk`, `omk2`: extras, where is a guess |
| 22 | water | 60 | `grep`: golf or replays, a guess |
| 24 | night | 62 | results |
| 26 | sunset | 64 | `hyo`: the prize giving |
| 28 | space | 66 | name entry |
| 30 | sand | 68 | ending |
| 32 | ice | 70 | credits |
| 34 | storm | 72 | options |
| 36 | bonus stages | | |

Game 2's, by file. The stages' are 1 cave, 4 water, 6 nabe (the pot), 7 jungle, 16 colony, 42 bonus, 58 sf, 61 yuenchi
(the amusement park), 63 sentaku (the washing), 64 kujira (the whale), 70 clocktower.

0 sel_world, 1 cave, 2 sel_futsal, 3 futsal, 4 water, 5 sel_def, 6 nabe, 7 jungle, 8 boat, 9 bili, 10 sel_bowling2,
11 sel_golf2, 12 continue, 13 over, 14 fight, 15 sel_fight, 16 colony, 17 bili_foul, 18 bili_lose, 19 bili_senkou,
20 bili_win, 21 bowl_miss, 22 bowl_normal, 23 bowl_perfect, 24 bowl_spare, 25 bowl_strike, 26 bowl_turkey,
27 fight_win, 28 golf_birdie, 29 golf_bogie, 30 golf_giveup1, 31 golf_holein1, 32 golf_ob, 33 golf_par, 34 race_lose,
35 race_win, 36 target_miss, 37 target_score_hi, 38 target_score_normal, 39 target_score_super, 40 avlogo, 41 10min1,
42 bonus, 43 bowling, 44 10min2, 45 sel_baseball, 46 sel_boat, 47 sel_target2, 48 entry, 49 hyosho, 50 roll,
51 s1a_sng1, 52 s1a_sng2, 53 s1a_sng3, 54 title, 55 s1a_sng4, 56 fight_view, 57 golf_view, 58 sf, 59 sel_tennis,
60 target, 61 yuenchi, 62 sel_race, 63 sentaku, 64 kujira, 65 race, 66 golf, 67 sel_bili, 68 grep, 69 race_advan,
70 clocktower, 71 boat_advan, 72 sel_shot, 73 race_expert, 74 sel_dog, 75 boat_expert, 76 boat_retire, 77 boat_win,
78 shot, 79 shot_clear, 80 shot_lose, 81 dog, 82 shot_advan, 83 shot_boss, 84 dog_win, 85 dog_lose, 86 futsal_goal,
87 point, 88 shot_expert, 89 golf_eagle, 90 sel_clear, 91 ending, 92 s3_sng1, 93 s3_sng2, 94 s3_sng3, 95 adv,
96 s3_sng4, 97 s3_sng5, 98 s3_sng6, 99 s3_sng7, 100 s3_sng8, 101 ending4, 102 s1b_sng1, 103 s1b_sng2, 104 s1b_sng3,
105 s2_sng1, 106 s2_sng2, 107 s2_sng3, 108 s2_sng4, 109 s2_sng5, 110 s2_sng6, 111 s2_sng7, 112 s2_sng8, 113 s4_sng1,
114 s4_sng2, 115 s4_sng3, 116 s4_sng4, 117 s4_sng5, 118 s4_sng6, 119 s4_sng7, 120 s6_sng1, 121 s6_sng2, 122 s6_sng3,
123 s5_sng1, 124 s5_sng2, 125 s5_sng3, 126 s5_sng4, 127 s5_sng5, 128 s5_sng6, 129 s5_sng7, 130 s7_sng1, 131 s7_sng2,
132 s7_sng3, 133 s7_sng4, 134 s7_sng5, 135 s7_sng6, 136 slast_sng1, 137 slast_sng2, 138 s8_sng1, 139 s8_sng2,
140 s9_sng1, 141 s9_sng2, 142 s10_sng1, 143 s10_sng2, 144 s10_sng3, 145 s10_sng4, 146 s10_sng5

## Sounds asked for that play nothing (audit11, 2026-12-17)

The audio log now has a line for every request that comes to nothing: `sound N plays nothing: no row in game G's
table` or `sound N plays nothing: effect F has no recording`. Swept by loading both tables and banks and listing every
row whose effect has no recording (a local hook, not committed), then every id our code asks for against that list
(sound1/sound2 numbers, the party games' tables, the cues).

Rows whose effects have no recording (their MusyX macros have no start-sample command: a placeholder whose recording
was taken out), by id:

- Game 1: 0, 1, 33, 34, 73, 120, 125, 126, 129, 134, 135, 137, 192, 212, 216, 218-220, 224, 225, 227, 228, 233, 235,
  237, 251, 261, 265, 266, 270, 271, 275, 279, 280, 283, 291, 292, 299, 315, 324, 325, 332, 453, 476-479, 571, 574.
- Game 2: the same less 120-137, 216, plus 159-170, 242, 311-332, 336-343, 348-363, 498, 499, 585, 589, 594.

What our code asks for out of those, and what the original does:

| Id | Where | The original | Ours now |
|---|---|---|---|
| 0x21 (33) SND_SED_NAR_SEGA | both logos (adv.c submode_adv_logo_init_func, submode_adv_first_logo_init_func) | sndFXStart of effect 251 in allse, whose macro is only a setup and END: silence on both discs | the same: `sound 33 plays nothing: effect 251 has no recording` |
| 0x22 (34) SND_SED_NAR_TITTLE1 | the title's banner (adv_skip_to_title, u_play_sound_0(0xA022)) | effect 256, the same empty macro: silence | the same |
| Game 2's jingle pairs: 0x9F-0xAA (Bowling), 0x139 (Fight), 0x13E-0x14B (Golf), 0x150-0x157 (Billiards), 0x15C-0x160, 0x163, 0x16A/0x16B (Target), 0x164-0x167 (Race), 0x1F2/0x1F3 (logo) | game 2's party games | fn_1_3061C(left, right): not the table at all. sound_1E660 maps the left id to a song, 17-40 (bili_foul ... target_score_super, avlogo), started at 100 on a port of its own (g_SoftStreamStart_with_some_defaults_2); the game's own song goes on, turned down by the game | was silent (game 2's rows are empty); now `audio_jingle2` (jingles2.cpp): the song's two sides, unpacked once at load, played as two voices panned hard left and right at the song's own level on the music bus; audio_play sends any game 2 request of a pair's left id there and drops the right one. bili_lose and bili_win repeat in their headers and nothing in Billiards 2 stops them: ours repeats them too, from the header's loop place, till Billiards is left (audit14) |
| 0xDC (220) | Race 2's item (mini_race_2.c u_play_sound_0(0xDC)) | an empty row in game 2 too: silence | the same |
| 0x105 and the ending's other numbers | world/ending_actors.cpp, ending.cpp, ending_scenes.cpp, ending_house.cpp | ending.c calls SoundReq(row) for its voices and the house's sounds (0xB3, 0xE8, 0x105, 0x12F, 0xFC, 0x16B, 0x17B, 0x181, 0x185, 0x186, 0x188, 0x199, 0xEE, 0x102, 0x16D and the voice tables): a row of g_soundDesc, played as that row whoever is playing (row 0xB3 is AiAi's START1, id 31; row 0x105 is MeeMee's COLI1, id 23) | fixed (audit12): `ending_row` sends the row, audio_play plays it by its place (`sound_row1`). Before: `sound 179 plays nothing: no row in game 1's table`, `sound 261 plays nothing: effect 651 has no recording`, ids 232, 257, 363 ... (other sounds); after: `sound 31 starts (row 179, monkey 0)`, `sound 23 starts (row 261, monkey 1)` |

### Rows sent as ids, and one game's sounds in the other (audit12, 2026-12-17)

Swept: every SoundReq/SoundReqDirect in both decomps (they take a row of g_soundDesc; u_play_sound_0/1 and
SoundReqID take an id, the row's last column, and pick the player's monkey's row among a voice's four), and every
number our code sends, checked against both decomps' sound calls (a local script, not committed: a number in a game 1
request that only game 2's code asks for, or the reverse, or that neither asks for). SoundReq is called only by game
1's ending.c and credits.c, game 2's staff_roll.c and ending.c, and both test menus.

| Where | The original | Ours was | Now |
|---|---|---|---|
| Game 1's ending, 26 calls | ending.c SoundReq(row) | the row asked as an id: nothing, or another sound | fixed: by row (table above) |
| Game 1's staff roll: 0x8C, 0x8D, 8 | credits.c SoundReq: rows 140 (READY, id 4), 141 (GO, 5), 8 (the ball's bump, 105, which play_hit plays) | fixed earlier (1acdd73) | ok |
| Game 2's staff roll: 8 on a letter hit (twice), 0x1F as a star is taken and at power 15 | staff_roll.c SoundReq(8), SoundReq(0x1F): row 8, the ball's bump (id 105); row 31, BALL_SEPCM_13 (no id) | ids 8 (the announcer's GOAL, 75 times in a 5000-step capture) and 31 (the monkey's START1 voice) | fixed: `roll2_row`; the log now has `sound 105 starts (row 8, monkey 0)`, `sound -1 starts (row 31, monkey 0)` |
| Game 2's ending.c | SoundReq rows as game 1's, one higher | not ported: game 2's courses end in the staff roll | none |
| Golf 2 and Billiards 2's gauge hum | game 1's gaugeSound/powerSound u_play_sound_1_dupe(0x115); game 2's mini_golf.c only ever stops gaugeSound, billiards 2 has none (its slidebar 0x38A at the stroke's start) | sound2(0x115) in game 2 | fixed: game 2 has none |
| The rolling sound | SoundIcsReq: game 1's and game 2's icsVoices rows both play effects 248, 273, 274 | game 1's bank in every game | fixed: game 2's stages and Race 2 play game 2's bank |
| The named ids (sound_ids.hpp) in game 2's stages | the same ids | game 1's rows | ok: every named id is the same row (name and effect) in both tables |

Left as is: the ending's 0x46 (CONGRATULATIONS) is louder by 15, not 16 (its cue now has 4 bits of loudness; the
original plays it at its usual, u_play_sound_0(0x46)). In a headless capture the game runs faster than 60 steps a
second, so the hold-offs (wall-clock, audio.cpp) refuse sounds the original would play ("not started: too soon after
the last of kind 16"): a capture's artifact, not the game's.

## Music sanity, 2026-12-09

`OPENMKB_AUDIO_LOG=file` writes a line, with the frame, for every song asked for, crossed to, dipped, opened (and
whether its header loops), looped and over, and every sound cut off, held off or out of voices. Captures run with it
(dummy audio) and the lines are checked against the originals' calls below.

What was wrong, and is fixed:

- Most of game 2's songs stopped after one play-through. Their `.dsp` ends in a block cut short in the file, the read
  of it failed, and the song was over instead of looping: sel_futsal futsal water jungle bili continue fight sel_fight
  colony bili_lose 10min1 bonus bowling sel_baseball entry hyosho roll title fight_view sf sel_tennis sel_race kujira
  race golf sel_bili grep boat_advan sel_shot race_expert sel_dog boat_expert dog shot_advan shot_boss point
  shot_expert sel_clear ending and many of Story's. That was Monkey Baseball's settings page playing once, and
  Master Extra going quiet: sf ended, and with the floor before's song still held on the other stream the mixer never
  let it be asked for again. Elsewhere the same ask started it from the top again (the "repeating").
- A song that plays once (a jingle, game 1's title theme, ovr) was set back to none at its end, and the next frame's
  same ask played it again and again. It now stays over while it is still the one asked for, as the original's freed
  port.
- Game 2's world song: a world not in `g_bgm_id_lookup_table` played the jungle. The original plays the song numbered
  as the world (g_fade_track_volume mode 0), stepped down past the jingles. Master's worlds are in the table: space
  (22) plays colony on Master 1-6, the base (23) sf on Master 7-10 and all of Master Extra. Nothing is picked until the
  stage is in (the jungle played for the first frame of every course).
- Dips were overwritten every frame by the pause's music level, so Target's jingle dip never held. A screen's own
  dip (`audio_music_duck`) is now apart from it and goes back to 1 with every new song.
- Monkey Baseball: the song dips out over 15 steps from a hit till its call is done, through runs and the game set,
  so the home run's cheer isn't on top of it; the wheel's crowd (0x7E) stops as the wheel goes up. It went on
  through the next half.
- Game 2's last ten seconds: 10min1 over the floor's song, 10min2 at time over, the floor's song back at a goal,
  fall or the next try. We had neither.
- The course's results screen plays 62 in both games.
- Sound cooldowns only for kinds other than 0, as both SoundReqs. The originals' overlap rules (once, restart, cut
  groups) are what ours do; 96 voices is more than the original's, and no run here ran out or stole one.

What the originals do, screen by screen, and ours:

| Screen, phase | Original | Ours |
|---|---|---|
| Game 2 title | `u_play_music(0x36, 0)`, title | title, crossed |
| Game 2 menus | sel_def (5); a party game's own once its row is picked, crossed over 60 | the same |
| Party game options page | the party game's song, looping | the same (sel_baseball looped once fixed) |
| Course: ready, retry, fall out | g_handle_world_bgm(100): the world's song, back up over 120 if it was down | the world's song, crossed back from 10min1 |
| Play, 10 s left (game 2) | every song to 1 over 60, 10min1 (0x29) | crossed to 10min1 over 1 s |
| Goal (game 2) | if 10min1 plays, the world's song back | the same |
| Goal replay | the song goes on; the last floor's fades out over 60 with the screen | the song goes on; the screen's fade takes the music down |
| Time over | game 2: 10min1 stopped, 10min2; competition's last floor fades out | the same, the floor's song again from its start after |
| Continue | game 1 40, game 2 continue (12), faded out over 60 | continue songs |
| Game over | game 1 0x2A once, then 0x3E for the points; game 2 point (0x57) over 180 | the same |
| Extra intro | game 1 the world's song past its opening, faded in over 120; game 2 the world's at 80 | the world's song |
| Ending, staff roll, name entry | game 1 68, 70, 66; game 2 roll (50), entry (48), point (87) | the same |
| Results | 62, faded in over 60, out over 60 on leaving | 62 |
| Story's board, scenes | sel_world; each scene's own songs, most once | the same |
| Baseball title | bbl_op, looping, stopped by A | none: we have no title (missing) |
| Baseball wheel | the song stopped, the crowd 0x7E from the wheel down to its going up | the same |
| Baseball play | bbl_main from the top after each wheel (the night's bbl_n1_a then n1_b) | bbl_main (no night stadium) |
| Baseball hit to call | bb_stream_fade(0, 15) at the hit, out, home run, runs, game set; back at the call's end | dipped over 15 steps |
| Baseball pause | to 0x80 over 32 | the pause's 0.5 |

Checked by capture, by the log: the Monkey Baseball options page loops sel_baseball at its loop point (frame 478);
a baseball game's wheel and halves (none, bbl_main from the top after each wheel); Master Extra 9 plays sf from its
first frame, 10min1 at ten seconds left, 10min2 at time over and sf again on the retry; Master floors' bonks and
voices with nothing cut but the originals' own rules. The title and attract loop: title, crossed in, then
the demo's st1 alone, looping. Not seen in a capture: a home run (no scripted hit got one), the goal replay's floor
change.

## Every sound: game 1

### In every mode

2 start 1.7, 3 jgl_3 2.0, 4 nar_ready 0.8, 5 nar_go 0.9, 6 nar_n4_es 0.9, 7 nar_hurry 1.0, 8 nar_goal 1.2,
9 etc_10 0.6, 10 etc_11 1.3, 11 nar_timeover 1.2, 12 nar_fallout 1.3, 13 nar_gameover 1.3, 15 etc_7 0.1,
16 etc_21 0.7, 17 nar_op_trn 0.9, 18 ball_8 0.4, 19 ball_4 0.4, 20 ball_9 0.4, 21 nar_fall00 1.5, 22 etc_5 1.9,
23 boym_coli5 0.3, 24 boym_coli3 0.5, 25 boym_coli4 0.7, 26 boym_coli7 0.8, 27 boyh_goal3 1.0, 28 boym_timeover2 1.0,
29 boyh_fall1l 1.5, 30 boyh_start1 1.0, 31 boym_start1 0.4, 32 boym_bbget2 0.7, 35 nar_0 0.8, 36 nar_1 0.7,
37 nar_2 0.7, 38 nar_3 0.7, 39 nar_4 0.7, 40 nar_5 0.7, 41 nar_6 1.0, 42 nar_7 0.8, 43 nar_8 0.7, 44 nar_9 0.8,
45 run01 0.1 loop, 46 ball_5 0.2, 47 ball_2 0.5, 48 etc_20 0.8, 49 nar_boym_start2 0.8, 50 ball_1 0.3, 52 etc_24 0.7,
53 ball 0.2, 54 ball_3 0.1, 55 ball_7 0.2, 56 ball_23 0.1, 57 jgl_se034up_1 1.5, 58 boyh_ochisou1 0.6,
59 boyh_ochisou2 0.5, 60 etc_0_56 0.4, 61 etc_0_52 1.1, 62 boym_timeover1 1.3, 63 boyh_ochisou3 0.7, 64 ball_6 0.5,
65 etc_0_35 0.5, 66 etc_0_34 0.8, 67 etc_0_36 0.5, 68 etc_24 0.7, 69 nar_bonusfin 1.3, 70 nar_congla 1.7,
71 nar_continue 1.1, 72 nar_perfect 0.9, 74 nar_sel_lv 1.2, 75 nar_sel_mk 1.4, 76 nar_rain2 1.7 loop, 77 etc_15 5.5,
78 etc_16 4.0, 79 nar_boym_start3 1.0, 80 boym_start3 1.0, 81 boyh_fall1l 1.5, 82 boyh_laugh2 0.7,
83 boyh_ochisou5 0.8, 84 boyh_ochisou7 0.4, 85 boyh_ochisou8 0.4, 86 boyh_ochisou9 0.4, 87 boyh_ochisou1 0.6,
88 boyh_goal2 1.0, 89 boyh_goal1 1.1, 90 boyh_ochisou1 0.6, 91 boyh_ochisou2 0.5, 92 boyh_ochisou3 0.7,
93 boyh_ochisou5 0.8, 94 boyh_ochisou7 0.4, 95 boyh_ochisou8 0.4, 96 boyh_ochisou9 0.4, 97 boyh_ochisou1 0.6,
98 yuka_5_3 1.7, 99 yuka_1_1 2.4, 100 yuka_3_2 2.6, 101 ball 0.2, 102 ball_3 0.1, 103 ball_5 0.2,
104 etc_5 1.9, 105 ball_1 0.3, 106 etc_21 0.7, 107 ball_1 0.3, 108 etc_7 0.1, 109 boym_cry 1.5, 110 etc_21 0.7,
111 etc_10 0.6, 112 etc_20 0.8, 209 etc_20 0.8, 285 jgl_jgl01a_aif_1 1.3, 300 boym_timeover2 1.0,
301 boyh_laugh2 0.7, 302 boyh_goal3 1.0, 303 boyh_goal2 1.0, 304 boyh_goal1 1.1, 354 jgl_3 2.0, 361 etc_7 0.1,
365 etc_5 1.9, 366 nar_goal 1.2, 498 se162 4.3, 499 se163 4.3, 500 se188 0.8, 511 se189 0.4, 556 boym_timeover1 1.3

### Announcer and party games

14 1up 1.8, 267 bomb 2.7, 268 camera_switch1 0.2, 269 camera_switch2 0.3, 272 powerscale1 1.4, 273 powerscale2 0.9,
274 shot_power 0.3, 276 ball_bumpbig 0.3, 277 power1 2.0 loop, 278 power2 1.0, 281 cancell 0.9, 282 comdecision 0.8,
284 gauge4 1.2 loop, 294 finishfly2 2.4, 295 tapecut 1.0, 296 bomb 2.7, 347 ball_bumpbig 0.3, 465 draw 0.9,
474 toobad_01 1.1, 475 toobad_02 0.8, 480 result_01 1.1, 489 congra_02 2.1, 490 player1 1.1, 491 player2 1.2,
492 player3 1.2, 493 player4 1.2, 494 rank_in 1.1, 495 win_01 1.0, 496 you_lose_03 1.5, 497 you_win_01 1.3,
501 start 1.1, 502 birdc 1.8, 503 birdc_loop 5.8 loop, 510 finish_01 1.1, 530 main_game 1.1, 531 normal_mode 1.1,
532 competition_mode 1.3, 533 practice_mode 1.0, 534 biginner 0.7, 535 advanced 1.0, 536 expert 1.0,
539 party_game 1.1, 540 monky_race 1.4, 541 monkey_fight 1.1, 542 monkey_target 1.2, 543 onecourse_race 1.6,
544 grandprix 1.1, 545 time_attack 1.0, 546 mini_game 1.1, 547 monkey_billiards 1.4, 548 monkey_bowling 1.2,
549 monkey_golf 1.3, 550 versus_mode 1.3, 551 tournament_mode 1.2, 552 standard_mode 1.3, 553 challenge_mode 1.2,
554 stroke_play 1.1, 555 match_play 1.1, 557 gamesettings 1.6, 569 select_course 1.1, 570 select_game 1.2,
572 select_mode 1.1, 573 select_stage 1.2, 575 how_many_players 1.4, 576 thanx_for_playn 1.4, 583 lose_02 1.4

### Billiards

113 cushion01 0.3, 114 cushion02 0.2, 115 cushion03 0.2, 116 hit01 0.6, 117 hit02 0.7, 118 hit03 0.5, 119 hit04 0.5,
121 hit06 0.4, 122 hit07 0.2, 123 hit08 0.4, 124 hit09 0.2, 127 poket01 0.6, 128 poket02 0.4, 130 shot01 1.3,
131 shot02 0.6, 132 shot03 0.2, 133 shot04 0.9, 136 applaudb 2.3, 138 toogoodb 1.7, 139 cushion04 0.2,
140 cushion05 0.2, 141 shot_moresoft 0.1, 142 shot_soft 0.3, 333 applaudbbig 4.3, 334 applaudbnocl 1.4,
335 applaudbnol 3.7, 336 bill_foul_l 2.9, 337 bill_foul_r 2.9, 338 bill_lose_l 7.0 loop, 339 bill_lose_r 7.0 loop,
340 bill_senkou_l 3.0, 341 bill_senkou_r 3.0, 342 bill_win_l 8.0 loop, 343 bill_win_r 8.0 loop, 344 boob 3.3,
345 cushion06 0.2, 346 shotshift 0.3, 367 1st_match 1.1, 368 2nd_match 1.2, 369 3rd_match 1.3, 370 break_ace_01 1.1,
371 break_ace_02 1.1, 372 break_ace_03 1.3, 373 break_shot 1.0, 374 canon_shot 1.1, 375 combination_shot 1.4,
376 final_match 1.3, 377 foul 0.7, 378 free_ball 0.9, 379 free_drop 1.0, 380 kiss_shot 1.1, 381 pocket_01 0.9,
382 pocket_02 1.0, 383 pocket_03 1.2, 384 pocket_04 0.7, 385 safety 0.9, 386 special_match 1.3

### Bowling

143 pinpin06 0.5, 144 pinpin04 0.4, 145 pinpin02 0.4, 146 ballpin_heavy 0.9, 147 ballpin_normal 0.9,
148 ballpin_light 0.6, 149 pinfloor_heavy 1.0, 150 pinfloor_normal02 0.4, 151 pinfloor_normal 0.4,
152 scorechange 0.4, 153 throw01 1.0, 154 roll 2.5 loop, 155 gutter 0.9, 156 nyuinyui 0.7, 157 tick 0.3,
158 tock 0.2, 159 bowl_miss_l 2.6, 160 bowl_miss_r 2.6, 161 bowl_spare_l 4.2, 162 bowl_spare_r 4.2,
163 bowl_strike_l 6.3, 164 bowl_strike_r 6.3, 165 bowl_normal_l 3.6, 166 bowl_normal_r 3.6, 167 bowl_perfect_l 9.1,
168 bowl_perfect_r 9.1, 169 bowl_turkey_l 4.5, 170 bowl_turkey_r 4.5, 171 firework1 2.9, 172 firework2 3.3,
454 double 0.9, 455 excellent 0.8, 456 gutter 0.8, 457 miss 0.8, 458 punch_out_02 1.4, 459 spare 1.0, 460 strike 1.1,
461 try_again 1.1, 462 turkey 0.8, 463 clear2 0.7, 464 perfect2 0.9

### Fight

250 boxdrop 0.4, 252 gong_bell_a 1.4, 253 itemboxbreak 1.0, 254 itemboxbroke 1.1, 255 punch04 0.3, 256 punch05 0.3,
257 punch06 0.3, 258 punch07 0.3, 259 punch08 0.3, 260 punch_longbig01 0.7, 262 swing01 0.3, 263 spinpunch 4.2 loop,
264 bigpunch 0.7, 297 spring02 1.2, 305 star 1.1, 313 fight_win_l 5.8, 314 fight_win_r 5.8, 387 fight_01 0.8,
388 final_round_01 1.4, 389 ringout_01 1.1, 390 round01 1.3, 391 round02 1.2, 392 round03 1.2, 393 round04 1.2,
394 round05 1.3, 395 round06 1.4, 396 round07 1.3, 397 round08 1.2, 398 round09 1.2, 399 round10 1.2,
400 round11 1.3, 401 round12 1.3, 402 round13 1.5, 403 round14 1.5, 404 round15 1.5, 405 round16 1.5,
406 round17 1.6, 407 round18 1.5, 408 round19 1.5, 409 round20 1.3, 410 sudden_death_01 1.1

### Golf

183 in1 0.5, 188 lawn_a 0.2, 189 lawn_b 0.2, 190 swisha_a 0.4, 191 swish_b 0.7, 193 applaud 3.1, 194 applaud_big 4.2,
195 bird 1.8, 196 bird_loop 5.8 loop, 197 boo 3.3, 198 cheer 7.2, 204 putter_normal 0.1, 205 putter_soft 0.2,
206 scorechange02 0.4, 207 toogood1 1.6, 208 toogood2 2.1, 316 flag 0.6, 317 afterob 2.1, 318 golf_birdie_l 6.4,
319 golf_birdie_r 6.4, 320 golf_bogie_l 3.7, 321 golf_bogie_r 3.7, 322 golf_giveup1_l 5.2, 323 golf_giveup1_r 5.2,
326 golf_holein1_l 9.1, 327 golf_holein1_r 9.1, 328 golf_ob_l 3.5, 329 golf_ob_r 3.5, 330 golf_par_l 3.6,
331 golf_par_r 3.6, 466 birdie 0.8, 467 bogey 0.9, 468 give_up 1.0, 469 hole_in_one 1.2, 470 nice_on 1.0,
471 nice_touch 1.6, 472 ob 0.9, 473 par 0.7

### Race

210 dash_a 1.5, 211 dash_b 1.4, 215 banana 1.3, 217 hit 1.8, 221 reverse 1.2, 222 signal1 1.1, 223 signal2 1.5,
226 throw 0.8, 298 brake 0.6, 306 boxdrop_r 0.3, 307 drumcan 0.4, 308 signal_a 0.1, 356 racelast_l 3.3,
357 racelast_r 3.3, 358 racetop_l 6.3, 359 racetop_r 6.3, 360 cure 0.5, 481 alright_02 1.4, 482 best_lap 1.2,
483 best_record_01 1.4, 484 final_lap_01 1.2, 485 new_record_01 1.2, 486 time_extension 1.4, 487 go_001 1.1,
488 ready_001 0.9, 504 round01 1.3, 505 round02 1.2, 506 round03 1.2, 507 round04 1.2, 508 round05 1.3,
509 round06 1.4

### Target

229 blow1 1.3, 230 blow2 1.3, 231 blow3 2.2, 232 blow4 1.5, 234 bubble_baby02 1.3, 236 bubble_boy02 1.7,
238 bubble_girl02 2.0, 239 fly 4.4 loop, 240 open_a 0.5, 241 open_b 0.6, 242 touchdown02 2.7, 243 alart 0.2 loop,
245 splash_ball 2.0, 246 splash_open 1.4, 248 cloud 6.3 loop, 249 wave_small 8.3 loop, 286 aid 2.0, 287 barbball 0.2,
288 hindrance 2.4 loop, 289 hindrance2 1.9, 290 markbig 2.2, 309 bond 0.2, 310 roulette 0.1, 311 target_score_hi 4.9,
312 heavydrop 1.4, 348 target_score_hi_r 4.9, 349 target_score_normal_l 4.1, 350 target_score_normal_r 4.1,
351 target_score_super_l 8.4, 352 target_score_super_r 8.4, 353 bubble_goli 2.7, 355 target_score_hi_l 4.9,
362 target_miss_l 4.1, 363 target_miss_r 4.1, 364 kurukuru 2.8, 411 alright 1.1, 412 bomb 0.8, 413 brake_ball 1.0,
414 clowd 0.8, 415 double_score 1.3, 416 good 0.9, 417 magnet_ball 1.1, 418 no_wind 1.1, 419 oh_no_01 0.9,
420 oh_no_02 1.1, 421 out_jp 0.9, 422 out_us 0.7, 423 safe_jp 1.0, 424 safe_us 0.8, 425 spike_ball_jp 1.3,
426 spike_ball_us 1.2, 427 strong_wind 1.3, 428 triple_score 1.2, 429 very_good 1.2, 430 excellent2 1.0,
431 miss2 0.9, 432 alright 1.1, 433 bomb 0.8, 434 brake_ball 1.0, 435 clowd 0.8, 436 double_score 1.3, 437 good 0.9,
438 magnet_ball 1.1, 439 no_wind 1.1, 440 oh_no_01 0.9, 441 oh_no_02 1.1, 442 out_jp 0.9, 443 out_us 0.7,
444 safe_jp 1.0, 445 safe_us 0.8, 446 spike_ball_jp 1.3, 447 spike_ball_us 1.2, 448 strong_wind 1.3,
449 triple_score 1.2, 450 very_good 1.2, 451 excellent2 1.0, 452 miss2 0.9, 512 round01 1.3, 513 round02 1.2,
514 round03 1.2, 515 round04 1.2, 516 round05 1.3, 517 round06 1.4, 518 round07 1.3, 519 round08 1.2,
520 round09 1.2, 521 round10 1.2, 522 round11 1.3, 523 round12 1.3, 524 round13 1.5, 525 round14 1.5,
526 round15 1.5, 527 final_round_01 1.4, 528 final_round_03 1.5, 529 final_round_04 1.1

### Ending

558 dropstone 1.0, 559 bananadorop 0.3, 560 fly1 2.6, 561 sit 1.0, 562 fly2 3.0, 563 open_c 0.5, 564 heavydrope 1.1,
565 dooropen 1.0, 566 doorclose 0.6, 567 knock1 0.4, 568 charge 1.3

### By fx number only

Other takes of the announcer and monkeys. `girl` is MeeMee, `goli` GonGon, `boy` AiAi; `nar` the announcer; `coli` a bump,
`bget` a banana, `bbget` a bunch, `ochisou` about to fall, `husaget` a bunch too.

186 ball_10 0.1, 273 run02 0.3, 274 run03 0.4, 159 nar_go2 2.2, 172 nar_ringout 1.1, 100 nar_clear 1.6,
173 nar_rst5 1.2, 147 nar_girlm_goal3 1.2, 50 nar_babym_start3 1.1, 97 boym_start4 0.9, 92 boym_quest1 0.6,
67 boym_angly 0.6, 88 boym_laugh 0.4, 87 boym_hello 0.6, 71 boym_bye 1.0, 93 boym_seeyou 0.7,
157 vo2_girlm_timeover 1.6, 126 vo2_girlm_bget3 0.4, 120 vo2_girlm_bbget1 1.3, 121 vo2_girlm_bbget2 0.7,
122 vo2_girlm_bbget3 0.9, 131 vo2_girlm_coli1 0.3, 134 vo2_girlm_coli4 0.6, 136 vo2_girlm_coli6 0.4,
137 vo2_girlm_coli7 0.5, 153 vo2_girlm_quest1 0.4, 154 vo2_girlm_quest2 0.7, 118 vo2_girlm_angly1 0.4,
119 vo2_girlm_angly2 0.9, 140 vo2_girlm_cry1 1.1, 145 vo2_girlm_goal1 1.2, 147 vo2_girlm_goal3 1.2,
149 vo2_girlm_hello 0.4, 129 vo2_girlm_bye1 1.0, 130 vo2_girlm_bye2 1.0, 155 vo2_girlm_seeyou 0.5,
117 vo2_girlh_start1 1.1, 112 vo2_girlh_ochisou1 0.2, 113 vo2_girlh_ochisou2 0.3, 114 vo2_girlh_ochisou3 0.2,
115 vo2_girlh_ochisou5 0.2, 116 vo2_girlh_ochisou8 0.4, 111 vo2_girlh_fall2l 1.8, 50 vo3_babym_start3 1.1,
27 vo3_babym_bget1 0.5, 25 vo3_babym_bbget2 1.4, 26 vo3_babym_bbget3 1.3, 31 vo3_babym_coli2 0.5,
32 vo3_babym_coli4 0.3, 47 vo3_babym_quest1 0.7, 48 vo3_babym_quest2 0.3, 23 vo3_babym_angly 0.9,
43 vo3_babym_laugh 0.9, 35 vo3_babym_cry1 1.2, 36 vo3_babym_cry2 1.2, 41 vo3_babym_goal1 1.1, 42 vo3_babym_goal2 1.5,
21 vo3_babyh_start1 1.5, 22 vo3_babyh_timeover3 1.1, 15 vo3_babyh_ochisou1 0.4, 16 vo3_babyh_ochisou2 0.4,
17 vo3_babyh_ochisou3 0.5, 18 vo3_babyh_ochisou4 0.4, 19 vo3_babyh_ochisou6 0.3, 20 vo3_babyh_ochisou7 0.5,
10 vo3_babyh_bget4 0.3, 11 vo3_babyh_coli4 0.9, 14 vo3_babyh_laugh1 0.7, 12 vo3_babyh_fall1 1.3,
13 vo3_babyh_fall1l 1.7, 275 goli_1up 0.8, 276 goli_bumper1 0.9, 277 goli_bumper2 0.5, 278 goli_bumper3 0.5,
279 goli_bumper4 0.5, 280 goli_bumper5 0.9, 281 goli_bumper6 0.7, 282 goli_conte 0.8, 283 goli_fall1 1.3,
284 goli_fall2 1.5, 285 goli_gameover 1.0, 286 goli_get1 0.5, 287 goli_goal 1.6, 288 goli_goal2 1.1,
289 goli_goal3 1.4, 290 goli_goal4 1.6, 291 goli_husaget1 0.8, 292 goli_select 0.5, 293 goli_shock1 0.5,
294 goli_shock2 0.5, 295 goli_shock3 0.5, 296 goli_shock4 0.6, 297 goli_start 0.7, 298 goli_timeover 0.6,
368 pinfloor_light 0.3, 371 pinpin01 0.6, 373 pinpin03 0.4, 375 pinpin05 0.5, 408 pinpinhigh 0.7,
417 punch_out_01 1.0, 663 fight_02 1.0, 666 final_round_03 1.5, 667 final_round_04 1.1, 669 ringout_02 1.2,
691 sudden_death_02 1.3, 692 fight_01 0.8, 693 fight_02 1.0, 694 final_round_01 1.4, 696 final_round_03 1.5,
697 final_round_04 1.1, 698 ringout_01 1.1, 699 ringout_02 1.2, 700 round01 1.3, 701 round02 1.2, 702 round03 1.2,
703 round04 1.2, 704 round05 1.3, 705 round06 1.4, 706 round07 1.3, 707 round08 1.2, 708 round09 1.2,
709 round10 1.2, 710 round11 1.3, 711 round12 1.3, 712 round13 1.5, 713 round14 1.5, 714 round15 1.5,
715 round16 1.5, 716 round17 1.6, 717 round18 1.5, 718 round19 1.5, 719 round20 1.3, 720 sudden_death_01 1.1,
721 sudden_death_02 1.3, 471 double_bogey 1.3, 507 alright_01 1.1, 509 alright_03 1.4, 512 best_record_02 1.4,
513 fastest_lap 1.4, 515 final_lap_02 1.0, 516 keep_on_01 1.2, 517 keep_on_02 1.2, 518 keep_on_03 1.3,
520 new_record_02 1.3, 523 go_002 1.2, 524 go_003 1.6, 526 ready_002 0.9, 533 final_round_01 1.4,
534 final_round_03 1.5, 535 final_round_04 1.1, 757 count_10 0.7, 758 count_11 0.8, 759 count_12 0.8,
760 count_13 1.0, 761 count_14 1.0, 762 count_15 1.0, 763 count_16 1.1, 764 count_17 1.1, 765 count_18 1.0,
766 count_19 1.0, 767 count_20 0.8, 769 fallout_02 1.1, 770 fallout_03 1.2, 771 floor_clear 1.4, 772 game_clear 1.5,
774 go_01 0.9, 776 go_03 1.1, 777 go_04 1.6, 778 goal_01 0.8, 780 goal_03 1.1, 781 goal_04 1.2, 783 ready_01 0.8,
784 ready_02 0.9, 788 enter_your_name 1.3, 789 see_you_again 1.4, 802 extra 0.8, 804 master 0.8, 825 champ_01 1.2,
832 finish_02 1.3, 834 lose_01 1.2, 846 result_02 1.0, 851 winner_01 1.1, 860 ringout_03 1.1,
10 strm_sel_fight_int 0.3, 11 strm_sel_fight_lp 0.9, 12 strm_sel_target_int 1.3, 13 strm_sel_target_lp 1.7,
14 strm_sel_bill_int 0.7, 15 strm_sel_bill_lp 0.4, 16 strm_sel_bowl_int 0.4, 17 strm_sel_bowl_lp 0.5,
18 strm_sel_golf_int 0.4, 19 strm_sel_golf_lp 0.3, 20 strm_st1_int 0.5, 21 strm_st1_lp 1.5, 22 strm_st2_int 1.1,
23 strm_st2_lp 0.9, 25 strm_st3_lp 1.4, 26 strm_st4_int 1.3, 27 strm_st4_lp 0.5, 31 strm_st6_lp 0.5,
32 strm_st7_int 0.3, 35 strm_st8_lp 1.2, 36 strm_stb_int 1.2, 41 strm_cnt_lp 1.1, 42 strm_ovr_int 1.5,
43 strm_ovr_lp 0.9, 47 strm_fight_lp 0.7, 48 strm_omk_int 0.3, 50 strm_pilot_int 1.1, 67 strm_ent_lp 0.6,
71 strm_roll_lp 1.0

## Every sound: game 2

Only what game 1 doesn't have. Its longer effects and the story's voices are separate streams (`snd/stream_se`), which
nothing plays yet.

### In every mode

917 jgl_3 2.0

### Announcer

604 lose_02 1.4

### Stages

790 button 0.4, 791 warp 1.3, 792 selectspin 1.2, 793 open_ball 0.5, 957 gacya 0.4

### Menus, announcer

826 na_002_story 1.3, 827 na_003_challenge 1.3, 828 na_006_practice 1.2, 829 na_007_race2 1.4, 830 na_008_fight2 1.4,
831 na_009_target2 1.5, 832 na_010_billiard2 1.5, 833 na_011_bowling2 1.5, 834 na_012_golf2 1.5, 835 na_013_boat 0.9,
836 na_014_dogfight 1.3, 837 na_015_shot 1.0, 838 na_016_fusal 1.1, 839 na_017_baseball 1.3, 840 na_018_tennis 1.3,
841 master 0.8, 842 na_041_8ball 0.9, 843 na_042_jp9 1.6, 844 na_043_us9 1.5, 845 na_044_rotation 1.4,
846 na_045_basic 1.2, 847 na_021_special 1.4, 848 na_022_normal 1.3, 849 na_023_9pins 1.4, 850 na_024_strike 1.2,
851 na_025_level1 1.1, 852 na_026_level2 1.2, 853 na_027_level3 1.3, 854 na_057_normal 1.4, 855 na_058_survival 1.4,
856 na_060_exibition 1.6, 857 na_061_tornament 1.3, 858 na_095_versusmode 1.1, 908 na2_049_singlesmode 1.1,
909 na2_050_doublesmode 1.0, 910 na2_051_selectstadium 1.3, 911 na2_053_selectcourt 1.1,
912 na2_054_winningpoint 1.0, 913 na2_055_selectavsmode 1.6, 914 na2_057_selectrule 1.2, 915 na2_016_selectteam 1.1,
916 na2_add_option 0.7, 938 na_pkmode 1.5, 966 na2_056_selectapairmode 1.5

### Billiards

895 na_030_solid 0.9, 896 na_031_stripe 0.9, 897 na_032_lowball 0.9, 898 na_033_highball 0.9, 899 na_034_banking 0.9,
900 na_035_break_and_run 1.3, 901 na_036_call 0.9, 902 na_037_open_bake 0.9, 903 na_038_scratch 0.9,
904 na_039_table_open 1.0, 905 na_040_draw 0.8, 906 slidebar_bil 0.1, 932 excellent_bil 1.0,
933 na2_058_theballis 2.3, 934 na2_059_placetheball 2.4, 935 na2_060_placetheballhead 1.9

### Fight

859 big_p 3.2, 860 golden_punch 0.8

### Golf

743 na_019_albatross 1.3, 744 na_020_eagle 1.0, 825 slidebar 0.1, 869 fairground 0.7, 870 rough 0.3,
871 sandtouchdown 0.2, 872 shot_pass 1.7, 907 niceshot 1.2, 1003 double_bogey 1.3

### Race

216 bigball_race 1.6, 509 final_round_04 1.1, 713 na_059_time_bounus 1.5, 714 na_090_goal_race_good 1.1,
715 na2_031_goal 1.4

### Target

758 na_048_score_multiply 1.6, 759 na_049_lucky_star 1.3, 760 na_050_bounus 1.2, 761 na_051_bounus_score 1.3,
762 na_052_speed_up 1.1, 763 na_053_speed_down 1.3, 764 na_054_wind 0.8, 765 na_055_smoke 0.9,
766 na_056_success 1.3, 767 gate_open 2.6, 768 gate_stop 1.7, 769 gate_up 1.3

### Soccer

583 br1 0.1, 584 br2 0.1, 586 head1 0.2, 587 kpr_punch 0.2, 588 kpr_slide 0.5, 590 net1 0.6, 591 net2 0.4,
592 obj_kanban2 0.2, 593 obj_kanban3 0.2, 595 pass1_inside 0.2, 596 pass3 0.3, 597 shoot1 0.1, 598 shoot2 0.3,
599 shoot4_corner 0.2, 600 sliding2 0.6, 601 sliding4 0.2, 602 whistle4 3.2, 603 whistle5 0.1,
873 na_062_kickoff 0.6, 874 na_063_pk 0.8, 875 na_066_v_goal 0.9, 876 na_067_golden_goal 1.2,
877 na_068_half_time 1.0, 878 na_069_gameset 0.9, 879 na_070_congratulations 2.1, 880 na_071_player1wins 1.8,
881 na_072_player2wins 1.7, 882 na_073_timeup 1.0, 883 na_075_almost 0.9, 884 na_076_soclose 1.1,
885 na_077_today_bestgoal 1.3, 886 na_078_fantastic 1.7, 887 na_079_wonderful_goal 1.7, 888 na_080_nice 1.2,
889 na_081_good 0.8, 890 na_082_great 0.8, 891 na_083_goal_normal 2.1, 892 na_083_goal_vgoal 2.5,
893 na_084_owngoal 1.8, 894 na_085_oh_no 1.6, 940 na2_002_firstmatch 1.0, 941 na2_003_secondmatch 1.1,
942 na2_004_semifinal 1.5, 943 na2_005_finalmatch 1.2, 944 na2_006_testmatch 1.0, 945 na2_007_exhibition 1.3,
946 na2_007_frendlymatch 1.1, 947 na2_008_champion 0.8, 948 na2_009_gotothenextmatch 1.5, 949 na2_010_p1takes 1.7,
950 na2_010_player1kicks 1.6, 951 na2_011_p2takes 1.7, 952 na2_011_player2kicks 1.6, 953 na2_012_nicesave 0.9,
954 na2_013_courtchange 1.1, 955 na2_014_switchside 1.2, 956 na2_015_overtime 0.9

### Boat

605 paddle_1 0.8, 606 paddle_2 0.9, 607 stream_mono 3.8 loop, 608 dive 1.3, 609 item_broach 0.9, 610 percussion 0.6,
611 sink 1.0, 612 torpedo02 1.6, 613 na_090_goal 1.1, 614 na_091_goal 0.8, 615 na_059_time_bounus_boat 1.5,
616 round01_boat 1.3, 617 round02_boat 1.2, 618 round03_boat 1.2, 619 final_round_04_boat 1.1,
620 final_lap_boat 1.2, 621 explosion01 1.7, 622 signal1_boat 1.1, 623 signal2_boat 1.5, 624 signal_a_boat 0.1,
625 new_record_01_boat 1.2, 626 best_record_01_boat 1.4, 627 waterfall_loop 3.0 loop, 628 waterfall_loop 3.0 loop,
629 submarine_start 0.7, 630 submarine_end 1.3, 632 whirlpool 3.1 loop, 633 whirlpool 3.1 loop,
634 whirlpool 3.1 loop, 635 whirlpool 3.1 loop, 636 whirlpool 3.1 loop, 637 whirlpool 3.1 loop,
638 whirlpool 3.1 loop, 639 whirlpool 3.1 loop, 640 slippery_loop 0.7, 643 fountain_loop 3.3 loop,
644 fountain_loop 3.3 loop, 645 fountain_loop 3.3 loop, 646 fountain_loop 3.3 loop,
647 submarine_engine_loop 3.1 loop, 648 submarine_engine_loop 3.1 loop, 649 submarine_engine_loop 3.1 loop,
650 submarine_engine_loop 3.1 loop, 651 submarine_engine_loop 3.1 loop, 652 submarine_engine_loop 3.1 loop,
653 submarine_engine_loop 3.1 loop, 654 submarine_engine_loop 3.1 loop, 993 power_bar03_loop_softrelease 0.4 loop,
994 power_bar03_loop_softrelease 0.4 loop, 995 power_bar03_loop_softrelease 0.4 loop,
996 power_bar03_loop_softrelease 0.4 loop, 997 power_bar03_loop_softrelease 0.4 loop,
998 power_bar03_loop_softrelease 0.4 loop, 999 power_bar03_loop_softrelease 0.4 loop,
1000 power_bar03_loop_softrelease 0.4 loop

### Dogfight

655 lock_on01 0.2 loop, 656 lock_on02 0.2 loop, 657 missile_hit01 1.4, 658 missile_hit02 1.3, 659 pine_missile01 2.1,
660 pine_missile02 2.3, 661 vulcan_01 3.0 loop, 662 vulcan_01 3.0 loop, 663 vulcan_01 3.0 loop,
664 vulcan_01 3.0 loop, 665 na_104_lockon 0.9, 666 na_105_fire 0.7, 667 na_106_approaching 1.2,
668 na_106_warnig 0.7, 669 na_107_bingo 1.0, 670 na_108_miss 0.8, 671 na_109_caution 0.6, 672 na_109_life_low 1.0,
673 na_110_crash 0.8, 674 na_110_destroyed 0.9, 675 acceleration 6.3 loop, 676 acceleration 6.3 loop,
677 acceleration 6.3 loop, 678 acceleration 6.3 loop, 679 flight 3.7 loop, 680 flight 3.7 loop, 681 flight 3.7 loop,
682 flight 3.7 loop, 683 missile_hit03 0.6, 684 missile_meet01 1.1, 685 nearmiss01 1.9, 686 nearmiss02 2.0,
687 rockon_alart 0.2 loop, 688 missile_alart 0.7 loop, 689 missile_alart 0.7 loop, 690 missile_alart 0.7 loop,
691 missile_alart 0.7 loop, 692 blow1_dog 1.3, 693 blow2_dog 1.3, 694 blow3_dog 2.2, 695 blow4_dog 1.5,
696 fly_dog 4.4 loop, 697 cloud_dog 6.3 loop, 698 explosion02 1.7, 699 bubble_baby02 1.3, 700 bubble_boy02 1.7,
701 bubble_girl02 2.0, 702 bubble_goli 2.7, 703 na2_018_shotdown 1.6, 704 na2_020_missilealert 1.3,
705 na2_022_lifelow 1.2, 706 na2_023_win 1.0, 707 na2_024_lose 1.3, 708 na2_025_draw 1.1, 709 ska02 0.4,
710 splash_ball_dog 2.0, 711 splash_open_dog 1.4, 712 wave_small_dog 8.3 loop, 967 lock_on01 0.2 loop,
968 lock_on01 0.2 loop, 969 lock_on01 0.2 loop, 970 lock_on02 0.2 loop, 971 lock_on02 0.2 loop,
972 lock_on02 0.2 loop

### Shot

747 na_096_letsgo 1.0, 748 na_096_letsstart 1.0, 749 na_097_reload 0.8, 750 na_098_empty 0.7, 751 na_099_shoot 0.7,
752 na_100_gratshot 1.0, 753 na_100_greathit 0.8, 754 na_100_hit 0.6, 755 na_101_freeze 0.8, 861 bomb01 0.7,
862 bomb02 0.7, 863 bomb03 1.3, 864 gun1 0.8, 865 gun2 0.8, 866 gun3 0.4, 867 gun4 0.6, 868 gun5 0.9,
918 hajiku01 0.7, 919 hidan 1.0, 920 lion01 2.5, 921 lion02 1.6, 922 octopus 3.3, 923 reload 0.2,
924 boss_attack01 1.9, 925 bigball 1.6, 926 boss_attack02 1.5, 927 boss_attack03 1.0, 928 clock 2.2 loop,
929 enemy_shot 1.4, 930 freeze_end 1.2, 931 freeze_start 1.0, 936 bomb04 1.3, 937 bomb05 1.4, 939 bigball_end 1.9,
958 bigbang 6.9, 959 bomb06 1.0, 960 bomb07 0.8, 961 bomb08 1.0, 962 bomb09 2.1, 963 bomb10 1.2, 964 bomb11 1.7,
965 bomb12 2.0

### Story scenes, speech

796 aiai_2 4.1, 797 aiai_3 11.0, 798 baby_1 11.8, 799 lastjump 4.3, 800 meemee_1 11.2, 801 question 0.7,
802 vm01 0.5, 803 vm02 0.5, 804 vm03 0.3, 805 vm04 0.7, 806 vm05 0.8, 807 vm06 1.2, 808 vm07 1.2, 809 vm08 0.9,
810 vm10 1.6, 811 vm11 0.9, 812 vm12 0.8, 813 vm13 1.4, 814 vm14 1.3, 815 vm15 1.7, 816 vm16 1.2, 817 vm17 1.1,
818 vm18 1.7, 819 vm19 1.0, 820 aiai_1 5.1, 821 gongon5p1 12.0
