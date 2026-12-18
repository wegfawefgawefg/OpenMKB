# Party game finishes against Dolphin (party8, 2026-12-18)

The party-game moments the earlier picture sweeps (party1, party6: `party1-pictures.md`) could not reach: holing,
landings, round ends, result banners and results boards. Game 1 only in this pass; game 2's are not compared.
Dolphin is the USA disc in the headless harness (`../the SMB1 decomp/docs/dolphin.md`), poked nearer each moment from
the saved states; ours is `scripts/capture.sh ... --game 1 --aspect 4:3` with the new capture hook
`--moment NAME,FRAME` (src/capture_moments.cpp: hole1-9, tenth, knock, last-round, land, fight-end, finish). The
scripts and pictures named live in scratch (`the scratchpad's party8/`) and are not
kept. New Dolphin states in `../gc-tools/dolphin/states/`: smb1-golf-holed2.sav, smb1-golf-holed3.sav (holed
on stroke 2 and 3, golfState 0x40), smb1-bowl-10th-end1.sav (10th frame, first ball's result).

## Monkey Golf

### Holing (fixed in part)

Dolphin: `smb1-golf-aim.sav`, one real shot, the ball put 0.5 over the cup at rest and `strokes` poked to 1, 2 or
3: HOLE IN ONE (two lines), BIRDIE, PAR, white letters edged blue, the ball bobbing well above the cup, the camera
low in front of it. Nothing else on the screen: no stroke panel, no map, no hole plate (golf_draw_hud draws
golf_draw_hole_number and golf_draw_stroke_number only outside GOLF_STATE_HOLED and _GIVE_UP).

Ours (`--golf 18 --moment holeN,700`) kept the stroke panel top left and the map with its HOLE plate top right,
and drew the words at 0.9 centred, BIRDIE bouncing down. Now game 1's holed or given-up view shows only the
words, and the words are golf_draw_result_banner's: font 9 at its own size (the 2.0 scale set before the call is
undone by its reset_text_draw_settings), top left at HOLE 104,48 / IN 428,48 / ONE 212,112, BIRDIE 155,80 still,
PAR sliding in from the left to 212,80, BOGEY 140 and CUP IN n 104 / 464 bouncing down to 80. Matched by
picture (`sbs_golf_holeinone.png`, `sbs_golf_birdie_par.png`). Game 2's banners are unchanged.

Left, for the owner (stage play, so the stage hash): the ball. Dolphin's holed ball floats about a ball's height
over the cup (golf_ball_holed turns gravity round), ours rests on the rim; and Dolphin's camera is lower and
nearer, the cup large at the bottom of the picture. Both are src/world (golf_ball.cpp, golf_camera.cpp).

### After holing, the score card (compared, no change)

Dolphin (BIRDIE): the ball flies up into a white glow over a dark sky, then the card on a white fade (golfState
0x1000): MONKEY GOLF / STROKEPLAY -1ROUND 18 HOLES-, both halves (1-9 OUT, 10-18 IN TOTAL), the 1P row with the
face, the strokes in red. Ours: the ball goes up into a blue sky, then the card over the hole. Ours' run started
at hole 18 (a nine-hole round), so it shows one half and "1ROUND 9 HOLES": the card's half, rows and colours are
the same; a like 18-hole round was not run. The sky the ball flies into differs (dark with a glow against ours'
blue); not looked into.

## Monkey Target

### The landing score (compared)

Ours (`--target --moment last-round,60 --moment land,1520`): straight down onto the middle target, the ball
bounces to the 20 ring, "20 pts." in big white letters over the ball, the SCORE counting up top left. Dolphin's
poke during the flight left the ball in the sea (the drop came too late: y -6.8 at z 104); a second poke on the
ramp (`target2` in d1.py) ran, but its pictures were not looked at in this pass.

### The results board (fixed)

Dolphin (party6's `target_5457_s18.png`, one player, ten rounds): the plate top left at 200, 190; 1P in green
under the face (font 0x52 at +44, +66). Ours put the plate 36 lower (278 - 52 a row) and the 1P badge at the
plate's top left corner. Now the plate is at the decomp's 190 for one or two players and 160 for three or four
(pilot_draw_results; ours' 5 to 8 players keep their own rows), and the badge at +44, +66 under the face
(`sbs_target_results2.png`). The badge stays ours' coloured one (red 1P) where game 1 draws font 0x52's green
digit glyph: ours' badges are the party colours across every game, so left.

## Monkey Fight

### The round end (compared, not fixed)

Dolphin (party6, `p1-fight-2900.sav`, koToWin 1, the clock 90): the clock runs out with a COM on 45 points: COM
WINS, both words in big green letters at the top, the winner's crown over them and its face under them, then a
blue fill behind, then the podium (COM in green, 45 PTS). Ours (`--fight --moment fight-end,1100`, scores 0 25 5
45 as Dolphin's, one win the match): COM WINS at the top, but COM is ours' small green badge before a big WINS,
with no crown and no face, the ring still behind, then a white fade to the podium (COM, 1, its points). The
crown, the face and the blue fill are missing; not fixed in this pass (screens/fight_hud.cpp draw_round_end).
The first hook runs went to SUDDEN DEATH because the hook set the scores without Fight::rank_again; fixed in the
hook.

## Monkey Bowling

### STRIKE, SPARE, n PINS (Dolphin found, ours not compared)

Dolphin (`smb1-bowl-ready.sav`, the 10th frame poked, every live pin's state | BOWL_PIN_HIT during the roll): the
pins stay standing but count as down; the replay (0x4000) shows them with REPLAY in white bottom right, then the
result (0x80): STRIKE!! in yellow at the top, the camera flying back over the ball, the pin triangle empty bottom
right, no card. Without the poke the first ball left 3 pins (3 PINS, party6). Dolphin exits about 1400 fields
after a state loads, so the spare, third ball, game end and results were to be chained from saved states (bowl2,
bowl3 in d1.py); both failed, not reached.

Ours (`--bowling --script bowl1.txt --moment tenth,150 --moment knock,560`): the tenth hook fills frames 1-9
(9 and a miss, 72 81 on the card as in Dolphin); the roll went off the lane's left edge (FALL OUT on the
starfield) before the knock could count, and again with the knock putting the ball back in the middle: not
compared. A like run wants the throw scripted straight (or the knock nearer the pins).

## Monkey Race

### The finish (Dolphin found)

Dolphin (`p1-race-2240.sav`, every racer's lap poked to 4 of 5 and rawLapDist to just short of 100): GOAL!! in
rainbow letters with LAP 5/5, the times list top left and the course map bottom left; the ball flies up into a
blue sky, comes down onto the gold 1st coin (1st, TOTAL TIME 00'15"48), the camera round it, then the podium
with the time table (PLAYER1, COM2-4) and CONGRATULATIONS! YOU WIN. (raceMode went 6, 8, 9, 10; no state saved.)
Ours' `--race 1 --moment finish,900` is not a like run: player 1 had no input, so its lap distance never
reached the line; the COMs finished, player 1 timed out (RETIRE, YOU LOSE). The hook needs player 1 moving
(a scripted stick) to compare; not compared.

## Not done

Game 2's moments (states c2-golf-*, c2-bowl-*, c2-tg-*, smb2-bowl2-roll are there to start from). Game 1: ours'
fight round end, bowling banners, game end and results board, race finish, compared; Dolphin's target landing,
bowling spare and game end.

# Party finishes, second pass (party9, 2026-12-18)

Same harness and hook as party8. Ours' runs: `scripts/capture.sh ... --aspect 4:3` with `--moment` and, new here, a
scripted stick (`--script`): Bowling `300 idle, A, 6 idle, A, 26 idle, A` per ball (the second A lands the aim
meter on 0.5, straight down the lane), Race `4000 0 60 0` (stick forward from the start). Scratch:
`the scratchpad's party9/` (not kept).

## Monkey Fight: the round end (fixed)

Dolphin (party6 `fight_51xx-55xx`): COM WINS whole in font 9 in the winner's colour lightened, standing on 320, 120,
growing in from nothing; under it the monkey's face (bmp_com icon, 1.0 x 0.65) swinging about the words' place
and smiling from about step 333-394 of the round end, when the monkey cheers; the winner's crowned marker stays
over its ball to the white fade. Ours drew its COM badge before a big WINS from step 60, no face, and faded the
markers out at 60. Now `step_win_cards` / `draw_winners` (screens/fight_hud.cpp) port fight_hud_show_winners,
fight_hud_win_card_main and fight_hud_kachi_zaru_main: winCardLayouts' places for one to four winners (game 2's
bigger sizes, "COM WIN"/"nP WIN" and no face, from decomp2), ours' five to eight in two columns of four rows at
0.45; the face's smile starts at step 360 (the original waits for the cheer's ball flag 0x200, which ours' world
does not have). The markers stay through the round end (fight_round_end_init's fight_marker_show). Matched by
picture (`sbs_fight_round_end.png`, `sbs_fight_round_end2.png`); Fight 2's COM WIN looked at, not compared.

Left, for the owner: the crown in Dolphin is the 3D marker, big because the winner camera is close; ours'
markers are drawn small in front of the camera (ours, 400e6d7). The blue fill is not a HUD fill: after the
cheer the winner's ball flies up out of the ring and the camera looks up after it into the empty sky (blue
clear colour); ours' ball stays in the ring. Both are src/world (the winner ball and FIGHT_CAM_WINNER).

## Monkey Bowling (fixed in part)

Ours' tenth-frame run (`--bowling --script bowl2.txt --moment tenth,150 --moment knock,560`): STRIKE!!, then
6 PINS, MISS, the game end card (97), RESULTS. Dolphin (party8's `strike_*`, `bowl2_*`): STRIKE!!, 3 PINS, FALL
OUT, the card (84) under MONKEY BOWLING / STANDARD MODE, then CONGRATULATIONS! RANK IN on the podium and the
rankings. Differences fixed: ours kept the score card top left over a roll's result; game 1 drops it there
(bowl_show_roll_result sets bowlFlags without BOWL_FLAG_CARD). Game 2 keeps it (its 0x61 has the card; Dolphin's
Bowling 2 FALL OUT shows it, `d2/bowl-1000.png`), so only game 1 changed. The game end's bar was red; Dolphin's is
blue: bowlSprBar's 0xFF0000FF is A, R, G, B (as the split mark's 0xFF734A22 already read in ours). Matched by
picture: the STRIKE!! letters' place and size, the card's place (`sbs_bowl1_after.png`).

Left: the result camera (Dolphin close at the pins' end with the ball, ours far back; src/world bowling_camera).
After the card ours shows its RESULTS list over the lane where Dolphin goes to the rank-in podium and the
rankings: ours' party results, not compared further (the whole ranking flow is the commend row's job).

## Monkey Race: the finish (fixed in part)

Ours' `--race 1 --script race.txt --moment finish,900` now finishes (eight racers, ours' COM fill). Dolphin
(party8 `race_*`): GOAL!! stays up while the ball slows and floats up into the blue; the 1st coin plate with
TOTAL TIME comes when the ball lands on its podium (race_ball_podium_init; race_ball_unplaced_init for the
last) and stays over the results (raceMode 8). Ours took GOAL down after 120 steps and put the plate up during
the float, and dropped it in the results phase; the plate sat at 340 with the words left-aligned beside it.
Now GOAL stays to the podium, the plate comes there and stays over the results, alone at 320, 375 with TOTAL
TIME and the time centred 20 right of it, 2 + 25 x size under (race_hud_place_result). Matched by picture
(`sbs_race1.png`). Left: the results camera (Dolphin orbits close round the winner on its coin; ours shows all
eight on their coins from far: src/world race_camera, and ours' eight); Dolphin's held-item slot stays bottom
right after the line, ours hides it (not looked into). The podium visits and CONGRATULATIONS! YOU WIN were
seen, not compared (ours with eight is a lineup, the owner's).

## Monkey Target: the landing (Dolphin looked at, nothing to compare)

party8's `target2` run: the poke moved the ball from the ramp (pilotState 0xC, before the launch) to 147 over
the middle target; it fell onto the 100 and sat there at 0 mph to the end of the run, SCORE 0, the state still
0xC. The game only scores a landing after the flight states, so this is not a landing. A like run wants the
poke during the flight (0xE) with the wings closed (A).

## Game 2 (not done)

Only Fight 2's round end (COM WIN, ported with game 1's, looked at in ours) and one Bowling 2 Dolphin run
(boot by party5.py: a gutter, FALL OUT with the card kept; it exited at field 2500 before a second ball). Golf 2
holing and card, Target 2 landing and results, Fight 2 results, Bowling 2 banners and results and Race 2's
finish were not compared, and no game 2 moments were added to --moment.

# Party finishes, third pass (party10, 2026-12-18)

Same harness. Game 2 in Dolphin by party7.py's pokes (module rel_mini_bowling is 5; bowlState is
`rel_mini_bowling:lbl_5_data_488`, pins `bowlPins` 0x10C apart with 3 standing, | 4 hit), then from a saved state
(`smb2-bowl2-replay.sav`, new: a strike's replay). Ours `--bowling2 --script party9/bowl2.txt --moment tenth,150
--moment knock,560`. Scratch: `the scratchpad's party10/` (not kept).

## Monkey Bowling (game 1): the end (fixed in part)

Dolphin (party8 `bowl2_5059-6323`): the card, then the podium (CONGRATULATIONS! / RANK IN for one player), then
the ranking table "Bowling -Normal Mode-" on its own jungle-framed screen with "Please enter your name." and the
letters typed into the new row, then the menus. Ours showed the card, then its own RESULTS list for 1800 steps,
then the podium, then the menus. Now the podium comes straight after the card (bowl_game_end; started from
commend_games.cpp's step_party_commend, as bowling_turns.cpp is stage play), and both Bowlings' podium camera
is bowl_camera_results' 40 degrees (0x1C71; ours had camera_func_71's 60, everything a third smaller), and game 1
Bowling's A skips the visits past 10 as its own camera does. Wire 110. Matched by picture
(`sbs_bowl1_podium_after.png`; before `sbs_bowl1_podium.png`).

Missing, a job of its own: game 1's party ranking (mini_ranking.c, 2240 lines; audit.md's row 180 calls it a
debug REL, but bowl_game_end and bowl_results open it: mini_ranking_open(9 or 10, enter)). It serves Race's time
attack (6 courses), Target (5/10/15 rounds), Bowling (normal, challenge) and Golf: records tables with the disc's
defaults (rankBowling: Y.M 50, MA2 40, MC1 30, MIC 20 ...), mini_ranking_check_place before the podium (alone
with no place: the ranking at once, no podium), mini_ranking_enter_records after it, the table screen
(mini_ranking_draw_bg, _draw_bowling: RANK NAME SCORE MONKEY, 1ST-5TH), its three-letter name entry
(mini_ranking_sprite_main, rankingCharset, banned names) and the A out to the menus. Ours goes to the menus after
the podium, and alone it always gets the podium at first place (no game 1 records to ask).

Left (stage play, bowling_turns.cpp): the card waits 3600 steps with A from 60 in game 1 (bowlTimer 0xE10, A
under 0xDD4); ours 1200 with A from 120.

## Monkey Bowling 2: STRIKE!!, the replay (fixed in part)

Dolphin (ball held straight by pokes, every pin hit as it reached them): the replay first, REPLAY bottom right in
game 2's own yellow picture with blue arrows coming one by one, then STRIKE!! (bowlState 0x80) with the card and no
pin triangle. Ours drew game 1's white REPLAY letters and the empty triangle. Now the replay draws
bowlSprReplay0-3 (game 2's bmp_bwl.tpl pictures 2 and 20, right edges at 515 + 32 n, on 446; an arrow more every
32 steps of the clock), and game 2 draws no triangle with every pin down (bowlStandingCount > 0). Matched by
picture (`sbs_bowl2_replay.png`, `sbs_bowl2_strike.png`). Left: STRIKE!! stands about 30 lower than Dolphin's (y
120): ours' own "a little lower so it never crosses the card" in draw_popup, kept; ours shows "Change view" over
the replay's ride view where Dolphin's frames show none (not looked into); the replay's and the result's cameras
(src/world). n PINS, SPARE, the game end and the results were not reached in Dolphin (it exits about 1300 fields
after a game starts; the next step is a state saved at bowlState 0x2 or 0x100).

## Not done (game 2)

Golf 2's holing and card, Target 2's landing, round end and results, Fight 2's results, Race 2's finish: not
compared in this pass, and no game 2 moments were added to --moment (game 1's hole, tenth, knock and finish work
on game 2's worlds too). The new `from_state.py` in scratch loads an SMB2 state and shoots by field, with WATCH
printing a symbol: the way to chain past Dolphin's exit.

# Game 1's party ranking (ranking1, 2026-12-18)

Dolphin: party8's `bowl2_5059-6323` frames (game 1 Bowling alone, 84 points): the podium, A, then at once the
ranking "Bowling -Normal Mode-" over bg_bwl's castle-and-bananas backdrop, rows 2-5 grey and the new first row
green with the 1P tag, the letter box on the letter being chosen, "Please enter your name." in its bar; after the
name the bar drops away, the rows widen apart and brighten and the new row pulses; A to white, then the menus.
Ours went from the podium to the menus. Ours now (`--bowling --aspect 4:3 --script explore.txt --moment tenth,150
--moment knock,560`, A every 150 steps after the game; 97 points):

- the records: game 1's tables (Race's six courses with their best-lap row, Target's three, Bowling Normal and
  Challenge, Golf) kept in records.txt as `party1 MODE ROW ...` lines; their defaults are read from the disc's
  program at boot (rankJungleCircuit to rankGolf, 0x801D5A20); old records.txt files load with the defaults.
  Everyone's Bowling result is answered by their own machine at the card's end (mini_ranking_check_place before
  the podium, the row put in at once with no name, as mini_ranking_enter_records). Two runs in one user folder:
  the second run's 97 goes in under the first's (a tie doesn't go above).
- alone with no place: the ranking at once, no podium (bowl_game_end); with a place the podium, then on A after
  its 480 the ranking at once (bowl_results; ours had faded the podium to white for the menus).
- the screen: the backdrop (test/spr_bg/bg_bwl.gct, bare 640x480 CMPR), the frame, title and mode in font 0xB3,
  the headings (bmp_rnk_mini_sort parts), the rows (bar_bg, or bar_w in the player's colour, green alone), places,
  names in 0x20 with their shadows, scores in 0x23 with "pts.", the faces rocking and fading frame to frame; the
  bar from 412 to 500, rows 118/60 to 122/68 at 0.2 a step; the grey of the other rows by enterFade.
- the name entry: rankingCharset, left/right with get_key_repeats' 20 then every 4, A a letter (0x65), the back
  mark or B back (0x66), the END mark done (0x6A), moves 0x6C, banned names to "---"; A from 8 steps; A out
  from 60 steps after the last name with 0xD1, white over 60, the menus; the song 0x42 (mini_ranking_open).
- online: everyone with a place types at once on their own machine's table (the original takes turns); the table
  is each machine's own, so others' rows aren't on it.

Matched by picture (`sbs_ranking1_after.png`, `sbs_ranking1_after2.png`: typing, done, and the second run's
table). Left: the letter box's colour is drawn white, as Dolphin shows it (rankLetterCursor's 0xFF0000FF);
Challenge's table, the END mark, the sounds and the leave fade not compared with Dolphin; Target, Golf and Race's
time attack still have no ranking (backlog).
