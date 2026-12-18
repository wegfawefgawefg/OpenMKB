# Party games against Dolphin, second sweep (party7, 2026-12-18)

Verdicts from the party picture sweep's second pass: Golf 1's map, Billiards 2's lag, and a first look at
Soccer, Tennis, Baseball, Dogfight and Shot (game 2). Dolphin is the USA disc in the headless harness
(`../the SMB1 decomp/docs/dolphin.md`), each game started by pokes as its `sel_ngc` `menu_start_*` does
(gameType, submode: Shot 9 0xAF, Soccer 12 0xC5, Dogfight 13 0xC7, Baseball 15 0xC9, Tennis 16 0xCB);
ours is `scripts/capture.sh ... --aspect 4:3`. The scripts and pictures live in scratch
(`the scratchpad's party7/`) and are not kept.

## Golf 1: the hole map (fixed)

Dolphin (party6's `smb1-golf-aim.sav` shots): the map at the top right is the hole alone over the
player's view, which is not cleared under it: the view's sky and vine show round the fairway. Ours drew
the stage's background (a ground picture) behind the hole. The decomp's golf_draw_views runs
background_draw for the map's camera too (GOLF_CAM_TOP_VIEW: 0.4 up over the hole drawn at 1/2250),
but from there it puts nothing on the screen, as Dolphin shows. Now game 1's map is drawn as game 2's
(view/golf_view.cpp draw_golf_map: the background's models dropped, no clear). Matched by picture
(`sbs_golf1_map.png`). Still different, in both games: Dolphin's view under the map is darker (about 0.6)
than the view itself; nothing found in mini_golf.c that darkens it.

## Billiards 2: the lag (fixed)

Dolphin (party4's 1P against COM lag, field 600) against ours `--billiards2` at 400:

- The lag's box (bil_kiwaku_sight) shows the side's ape in its ball, seen from behind, the ball half
  clear (bil_draw's 'spin ball': for each lag ball not yet shot, the ape and m_bill2's ball 4 in model
  69's picture at 0.008 a unit, 0.2 in front of the eye at (-0.0458, 0.0315) and (0.0065, 0.0315): 24
  pixels a half ball at x 44 and 360, y 51). Ours drew the cue ball's 2D picture. Now
  view/billiards_view.cpp draw_lag_spin_balls draws the side's pool ape and the cue ball model there, in
  front of the camera; the HUD keeps the box only (game 1's lag keeps its picture).
- The 1P / COM labels with a white arrow at each lag ball (bil_draw's players' marks: model 0, the arrow,
  narrowing and widening by bilMarkAngle, 0x400 a step from -0x4000 to 0x4000; then 34-37 for 1P-4P or
  38 for COM at (-0.866, -0.866) or (-1.136, -0.866); 40 pixels a unit at any distance, 5 units toward the
  eye). Ours had none; now draw_lag_marks. Players 5-8 (ours) get the arrow and no label.
- The lag's second ball is a cue ball (white in Dolphin); ours drew the 1 ball. Fixed.

Matched by picture (`sbs_bil_lag2.png`: the labels, arrows and balls in place, size and colour). Still
different: the ape in the box is ours' lag pose (standing), Dolphin's looks seated and higher in the ball;
the help texts (bilAuto, for the owner, party4); ours' COM side has no box (ours: a lone player lags
alone, by design).

## Soccer

Dolphin: fields 200-1600 after the start (exhibition, 1P against COM, no input): EXHIBITION MATCH over
the line-up, the kick-off, play, a goal. Ours `--soccer`, frames 100-1500.

Matched: the title, the line-up, the score digits and team balls, the clock and 1ST/2ND, the team arrows on
the plates, the tactics plates, the radar's place, the 1P and COM arrows over the men.

Fixed: each team's mark over its man (futsal_draw: m_fut2's model 30 or 31, the red or blue arrow beside
the head, 0.8 to the side away from the team's half and 0.5 up, as big on the screen at any distance,
turned the way the man faces as u_math_unk14 takes the turn). Ours had none; now
view/soccer_overlay.cpp draw_team_mark, for every person's man and a computer team's man (ours has more
than one person a side).

Different, not changed:
- Dolphin's sprites sit about 6.5 per cent wider about the middle than the decomp's places: the left
  score digits at 58 (futsal_score_create puts 72), the tactics plates from 56 to 192 (ours 72 to 200),
  the right ones out the same; the clock in the middle is the same. Nothing in mini_futsal.c scales them;
  not settled.
- The radar: Dolphin's pitch is clear with bright white lines and bright balls; ours' has a grey wash at
  half alpha over the view and dimmer balls. The same models; the blend of RADAR_FIELD (model 5 at 0.5)
  differs.

## Tennis

Dolphin: fields 300-2700, singles, 1P against COM on court 0, no input: the tour, then the players'
plates over the court from above (AIAI 1P, COM MEEMEE: tn_hud_players_show's plates, faces and names),
then the serve: 1P waits to serve with no score board on the screen, the common 1P and COM arrows over the
players.

Ours: the score board is ours' own (wood with words, "Sets Games" and the points), on from the match's
start; the original's HUD is tn_sprite.c's sprites (bmp_tennis: points, games, players, statistics,
win), shown only between points. Ours' players plates are missing (noted before). Porting tn_sprite.c's
HUD whole is the fix; not done in this pass (it is most of tn_sprite.c). Also missing in ours: the 1P and
COM arrows over the players through the serve (red 1P, blue COM, as the common ARROW models); not found in
tn_*.c in this pass (no commonGma use there; maybe drawn by the ape or a shared routine). Ours' help line
("Walk / Fast serve / Slow serve") is ours. The court, the camera on the serve and the players' balls
match.

## Baseball

Dolphin: fields 300-2700 with A every 150 (the poke leaves baseballSettings[0] at 0, so the board reads 1P
against 2P, the computer playing 2P): the lot wheel with its help box, then the first at-bat: the
batter's plate (face and 1 AIAI) at the left, the B S O lamps under it, 1 INNING TOP at the right, the
score 00-00 under 1P and 2P, the field map at the top right, STRIKE in the middle.

Ours (`--baseball`, A every 150): the HUD is ours' own: a wood line score (innings 1-9, R) at the top
left, a B S O box with Top 1 at the top right, the field map at the bottom right, "1P At bat / COM
Pitching" and the help line at the bottom left. None of the original's sprites (bb_hud.c, bb_sprite.c:
the batter's plate and face, the lamps, the INNING plate, the big score, the map at the top right) are
used. The batting camera differs too: Dolphin's is higher and further back (the mound in the middle of
the view, the HOMERUN wall over it); ours is lower and nearer the batter. STRIKE: the same picture, ours
seen bigger at the moments caught (not at a like moment). The lot wheel and its help box match in kind
(ours' run reached the wheel's pockets view, not the wheel itself at a like moment). Porting bb_hud.c's
HUD is the fix; not done in this pass.

## Dogfight

Dolphin: fields 200-1800 (Normal, 1P against three COM, no input): the stage's fly-in, GO over the
sight, then play. Ours `--dogfight`, frames 300-1800 (`sbs_dogfight.png`, Dolphin 1200 against ours 1300).

Matched: the face, 1P, LIFE bar and score at the top left, the clock and the three COM rows at the top
right, the radar at the left, the altimeter with the faces at the right, the bananas and mph at the bottom.

Different, not changed (not at like moments, so not settled):
- Dolphin draws the big green sight (a rounded frame round the middle with a small circle) with no plane
  in it; ours showed only its red lock box on a computer plane at the moments caught.
- Dolphin shows coloured 3D arrowheads (blue, green, yellow) round the player's plane pointing to the
  other planes; ours none at those moments. Wants a look in dogfight_draw.c.
- Ours' help line under the top left (Gun / Missile / Speed / Brake) is ours.

## Shot

Dolphin's run was captured (fields 200-2100); ours' and the comparison were not reached in this pass.

## Not done

Every game's results board, Soccer's half time and game over, Tennis' points between rallies and its
results, Baseball's later innings, the Shot comparison. Rules options and ranked changes: none found
that needed writing up beyond the billiards help texts already with the owner.

## Tennis and Baseball HUDs (tennishud, 2026-12-18)

Dolphin as above (Tennis 16 0xCB, singles 1P against COM): A at 1200 and 1240 to serve, and a second run
with the score poked at field 1900 (`tn->match.points` = 0-40, its shown points 0-40) so that the next
point ends the game. Ours `--tennis --aspect 4:3` with the same presses, and a short match (2 games, 1 set,
a capture-only change not committed) for GAME SET & MATCH and the statistics.

Tennis's HUD is now tn_sprite.c's (src/screens/tennis_hud.cpp follows the match as tn_seq.c does,
tennis_hud_show.cpp is each message's show and main). Matched side by side, by place and size:
- The players' plates over the court from above after the tour (AIAI 1P at the top right, COM at the left;
  four in doubles), in one at a time, held 128, out.
- PLAY in from the right, a flash, out to the left.
- The point's word (RETURN ACE, SERVICE ACE; OUT, NET, FAULT, DOUBLE FAULT by the code), then the points
  dropping into the middle (1P 00-15 COM, the changed side flashing), into the top left or right corner,
  held there until the next toss sends them up.
- BREAK POINT (and GAME, SET, MATCH POINT) at the bottom right or left as a point starts.
- GAME with COM and the character's name; CHANGE COURT turning round (seen mirrored first) with the
  games and sets board (0 SETS 00-01 GAMES 0 SETS) coming up under it.
- The 1P and COM tags over the players while a point is served (common.gma 1-9; COM blue in singles),
  fading in, and out once the serve is hit. Same size and height over the ball.
- No offset like Bowling 2's or Soccer's: Tennis's sprites sit where the decomp puts them in both.

Ours only (no Dolphin run reached them): GAME & SET & MATCH, then the statistics board (return, service
and smash aces, double faults, the sets) with COM WIN over it, at the decomp's places. TIE BREAK is
ported but not seen.

Different, not changed: Dolphin replays each point (REPLAY, its cameras, the word over the replay); ours
has no replays, so the word and points come over the play view. Dolphin's computer was MeeMee; ours'
computer plays the seat's monkey (AiAi), so its plate reads AIAI. Ours' help line under the play is ours.

Baseball: the view's field of view was 50 degrees; the original's is 60 (bb_camera_set_viewport_rect,
0x2AAA on the whole screen). At 60 the batting view matches Dolphin's in width and the mound's and the
plate's height on the screen. Still different (world state, written up in docs/backlog.md): ours looks
9.2 degrees down, the original 9.8; ours' batter stands in the box right of the plate as seen, Dolphin's
left. Baseball's HUD (bb_hud.c, bb_sprite.c) is not ported yet: still ours' line score, B S O box and map.

## Baseball's HUD (bbhud, 2026-12-18)

Dolphin as above (Baseball 15 0xC9, A every 150), and a second run with pokes at field 1000 (bbInfo.score:
2 strikes, 2 outs, 1P 1 run, innings 1) and the outs set to 2 again at 2700 and 3300 in the bottom half, so
that one run reached the third out, CHANGE, the scoreboard, the bottom half, a hit by COM, GAME SET and the
result. Ours `--baseball --aspect 4:3` with the same presses, and a run with the calls scripted and one
inning (a capture-only change, not committed) for every call: the hits, the runners going round the map,
HOME RUN and the runs coming in, BALL FOUR, FOUL, OUT and CHANGE, the scoreboard, GAME SET, the result.

The HUD is now bb_hud.c's and bb_sprite.c's (src/screens/baseball_hud.cpp follows the game as the match
states do; baseball_hud_show.cpp, baseball_hud_score.cpp and baseball_hud_board.cpp are the calls).
Ours' line score, B S O box, map at the bottom right, at-bat rows and results words are gone. Matched side
by side, by place, size and order:
- The title (BANANA STADIUM, VS, the two name boards) in and out; ours only (Dolphin's run started after it).
- The draw's panel at the bottom with its three lines ("1P - Press the A Button...", "2P - ...", then the
  shift's name and words with its picture at the left), rising and going.
- PLAY BALL rising and growing, flashing, fading. The batter's plate with the face and the order's number
  (1 AIAI, then 2 AIAI after an out), the B S O lamps (balls green, strikes red, outs yellow), 1 INNING TOP
  or BOTTOM at the right, the score under 1P and 2P (or COM) with the side at bat's bigger, the map at the
  top right with the ball and the fielders.
- STRIKE growing at the top, the new lamp blinking, then lit; the third strike going on into OUT, and the
  third out into CHANGE. OUT alone after a fielded out (the rest cleared).
- A hit: ten steps on only the map stays, following the ball.
- The scoreboard at the change (1P and 2P or COM, the innings played, hyphens past the last inning).
- GAME SET dropping in as the lamps slide off; 1P WIN dropping in and flashing, the final score rising.

Ours only (no Dolphin run reached them): 1BASE, 2BASE, 3BASE HIT, the map growing to the middle with the
runners going round a base at a time, HOME RUN rising then going up to the middle, the runs large in the
middle counting up, FOUL, BALL FOUR.

Different, not changed: the world now waits for each call as long as the original's states wait for its
pictures (STRIKE 96 steps, a hit 176 and then the runners or the runs, a home run 372 and the runs);
ours has no runners, so the runs come in 60 steps apart. A skips a call after 30 steps (ours). Dolphin's
camera moves for a strikeout and the change (to the batter, to the sky); ours keeps the batting view.
Dolphin's 2P is the computer's side read as 2P (the poke); ours reads COM. Dolphin's COM side has its
own team (GONGON); ours' computer plays the seat's monkey. Ours' help line at the top left is ours.
Ours' computer stops the wheel before the panel comes, so its panel shows the result at once.

## Baseball's draw wheel (bbwheel, 2026-12-18)

Dolphin: party7's first run (field 600: the first draw stopped, Left Shift) and bbhud's second run (fields
1600-2240: the scoreboard at the change, the draw for the bottom half coming down, turning, stopped, the
flight over the stadium, the fade). Ours `--baseball --aspect 4:3`, A every 150 (`sbs_wheel_after.png`,
`sbs_change.png` in `the scratchpad's bbwheel/`), and a capture-only build that
ended the top half after its draw, to reach the second draw.

The wheel is now the original's (bb_obj.c bb_wheel_*, bb_intro.c bb_lot_*): bball_obj.gma's disc (15),
arrow (2) and field pictures (3-10) 5 in front of the camera, coming down from 5.5 to 0.6 up at 0.1 a step,
facing the eye, with the batter's monkey in its ball in the middle (motion 1, 4). Matched by picture: the
flower's place and size (the same rows, 20 to 321 of 448, in both), the ten pictures round it, the arrow,
the monkey's pose, the panel coming 45 steps in while the wheel is still dropping, the result's panel when
the arrow stops, the wheel rising after A, the flight over the outfield signs and boards, the fade to black
and back. The change's camera is bb_camera_change's (0, 7.3, -23 looking a little up at the sky): the
scoreboard and the second draw now sit over the same view as Dolphin's (HOMERUN and the sky).

The computer stops the arrow 11 steps after A is allowed (the original's comTimer), so its panel says who
stops it ("COM stops the wheel") for the whole turn and the result comes when the arrow stops, as Dolphin's.
The arrow slows onto a field picked at the press and turns two more times first, as bb_wheel_arrow_stop's.

Different, not changed: Dolphin's ball glass in the middle is lighter; ours' monkey turns a little as it
drops. The other balls (pitcher, fielders) are hidden through the draw, as Dolphin shows none in its
flight. Ours goes on by itself 600 steps after the result if nobody presses A. Dolphin's 2P plate and 2P
panel are the poke's (no COM); ours says COM.
