# Game 1 party games against Dolphin (party6, 2026-12-18)

The SMB1 party game picture sweep's verdicts, one section a game. Dolphin is the USA disc in the headless
harness (`../the SMB1 decomp/docs/dolphin.md`); ours is `scripts/capture.sh ... --game 1 --aspect 4:3`. The
scripts and pictures named live in scratch (`the scratchpad's party6/`) and are
not kept. The earlier game 1 rows (party1, fuse) stay in `audit.md`'s party rows.

## Monkey Golf

### The aim arrow (fixed)

Dolphin: `smb1-golf-18.sav` run to golfState 8 (AIM) at field 4149 (saved as `smb1-golf-aim.sav`), then
`rel_mini_golf:shownType` poked to 3, 2, 1, 0 with eight shots in a row each. What it shows: a small flat
arrowhead (m_golf.gma model 30, GUIDE_ARROW_HEAD, one opaque untextured shape, alpha 255) ahead of the
ball at the ball's height, sliding out along the aim and jumping back: red 1.5 over 30 steps for club 3,
orange (1, 0.7, 0) 0.8 over 40 for 2, green (0.4, 1, 0.4) 0.6 over 50 for 1, blue (0.6, 0.6, 1) 0.4 over
60 for 0. The alpha golf_draw hands avdisp_set_alpha, (u32)(32768 x phase) as a float, would make the
material alpha byte (255 x that) & 0xFF jump about every frame (222, 154, ... 0 at the wrap), but none of
the 32 shots shows any see-through: the arrow is solid every frame. So it is ported solid.

Ours had none. Now `draw_golf_aim_arrow` (src/view/golf_view.cpp) draws it while the watched golfer aims
with the camera behind (ours has the turn's 180-step name slide as its own ready state, so `aim` is the
original's AIM with turnIntro cleared), by `golfer.club`, from `world.tick`. Matched by picture: place,
size, shape, the four colours and the slide (Dolphin `arrow/c*_*.png`, ours `ours/clubs_*.png`). One
difference left: when the club changes the original's arrow follows the picker's rolling shownType, which
can lag the club by a few steps while the picker turns; ours follows the club at once.

### Holing and the score card (not compared)

Dolphin (`smb1-golf-aim.sav`, one real shot, then the ball put 0.5 over cupPos (15.19, -0.80, -15.41) at
rest): a hole in one. HOLE IN ONE in two lines of white letters edged blue at the top, the ball bobbing
over the cup (golfState 0x40), then the replay (0x10000) with REPLAY at the bottom right in cyan and the
split views (0x8000); the run ended before the score card. Ours: `--place 1110,15.19,-0.3,-15.41,0,0` after a
real shot does not hole (the ball goes OB and comes back beside the cup at stroke 3), so ours' holing was
not seen. Needs a holing hook in ours (as audit7's local g1c hook) to compare.

## Monkey Bowling

### The spin dial (fixed)

Dolphin (`smb1-bowl-ready.sav`, the 10th frame poked (bowlPlayers frame 10, rollIdx 18, 9-pin frames),
A A A): through the run-up (bowlState 0x20) and the roll (0x40) the bottom left shows game 1's dial
(bowl_draw_aim, BOWL_FLAG_SPIN_HUD): the ring (bmp_bwl 0x60D in two halves meeting at 71, 420), the
ball's colour icon and the monkey's face icon in the middle, and the guide arcs (0x614) pulsing. Ours drew
game 2's dial (curve_base whole with the arrow turned 90 x spin) at 64, 300, above the help line, with no
face. Now `draw_spin1` (src/screens/bowling_hud.cpp) draws game 1's: the ring halves, the bar (0x60B,
flipped halves) going round by -65536 x spin in front of one half or behind it, the ball (0x615-0x617,
0x600 by colour) and face (0x618-0x61B by monkey) turned by the spin, the five arcs a side with t^2 alpha
over 32 steps. Matched by picture at spin 0 (Dolphin `d/bowl_3463_s20.png`, ours `o/bowlb_510.png`); the
spinning bar is the decomp's rules, not seen in Dolphin (the run used no trigger). The icons' turn is
-4810 x spin a step counted from the state's start (the original adds it up each frame from the turn's
start; the same while the spin is held, a jump at the roll's start when it is not 0).

Other differences seen, not changed: ours' ball is the chosen colour where a lone player's is green
(already the owner's call under Target); the camera (ranked world state, as noted before); the help line
(ours' prompts, owner's).

### Roll, result banner, results (in part)

Dolphin: the 10th frame's first ball left 3 pins; the result (0x80) reads 3 PINS in orange-yellow font 9
over the pit, the camera at the pins' end, the 1P plate under it. Ours' run (`--bowling` with A A A)
fell out (FALL OUT in red on the starfield, then START): no like moment to compare. The game end and
results board: Dolphin exited (the silent exit) before the second ball's end. Not compared.

## Monkey Target

Results (Dolphin `smb1-target-1p.sav`, pilotRound 10, the flight into the sea): FALL OUT, then the results
board (pilotState 24): the green MONKEY TARGET - 10 ROUND FLIGHT - header, one score plate with the face
and 1P (SCORE 0), the yellow chevrons on the floor; then the rankings (28, nothing entered at 0) and the
settings. Ours' `--end-at` goes straight to the commend (CONGRATULATIONS! RANK IN), past the board, so
the board was not compared (ours has it in screens/target_panels.cpp; a 10-round run is needed). The
landing score and round end were not reached (the flight fell in the sea again).

## Monkey Fight

Dolphin (`p1-fight-2900.sav`, fightWork.koToWin 1 and the clock 90): the round end shows COM WINS in
green font 9 at the top with the winner's face and its crown over a blue fill; then the prize-giving
podium, the plate COM in green and 45 PTS. Ours (`--fight --end-at 600`) goes to the prize-giving: the
plates (1P red, COM in their colours) and the points under them match in place and look. The round end's
COM WINS was not compared (ours' --end-at skips it).

## Monkey Billiards

### A retail start (found)

`smb1-menu-bonus.sav` and A six times 150 fields apart: Mini Game Select (Billiards is the first) -> VS
mode -> 1 player (Play against the COM) -> AiAi -> the COM's monkey -> Gameplay Settings (sets 3, COM level
3) -> Game Start; 300 fields on is the lag, saved as `smb1-billiards-1p.sav` (field about 3440), and 20
shots in as `smb1-billiards-1p-b.sav` (both in ../gc-tools/dolphin/states/).

### The lag, the break, the HUD (owner's call)

Dolphin, A every 150 fields: the retail match starts with a lag. Both balls on the table with 1P (red) and
COM (blue) labels and a white pointer, the camera low and following; a tie reads DRAW in light blue over
the ball and the lag goes again; the COM won the second, COM BREAK SHOT in light blue at the bottom; on the
break a pot calls the ball's number disc and POCKET in yellow. The play HUD: the next ball's disc with
NEXT, the set pips, SET over 1P COM over 0 - 0, the table's minimap at the top right.

Ours (`--billiards --game 1`, no input to 2000 frames): no lag (ours lags only with the ladder or lag
first rules), 1P BREAK SHOT under a far top-down table, and '1P 0 - 0 COM / Race to 1' where the original
has SET 1P COM 0 - 0 and 3 sets. Starting a retail match with a lag is a rules change in the online sim
(wire bump), and the set count is a setting: both for the owner, not changed (wire stays 109). The
foul, the rack won and the results were not reached in either.

## Monkey Race

Not done in this pass: a real finish needs a driven lap (or a poke near the line); the time-out results
were compared in party1.
