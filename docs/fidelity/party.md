# Party games: sanity pass (batch 1, 2026-12-08)

Each game played start to finish in captures (`--race N`, `--race2 N`, `--target`, `--target2` with scripts) and
compared with its decomp: the SMB1 decomp (mini_race*, mini_pilot*, stobj.c, obj_collision.c) and the SMB2 decomp
(mini_race*, mini_pilot*, mini_pilot_draw.c, bg_pil2.c).

## Monkey Target

Checked: game 1's three stages (151-153) and game 2's (155-157, decomp2 pilot2StageIds 0x9B-0x9D); the roulette,
prize, USE ITEM, READY, the ramp, opening and shutting the wings, flight, landing, FALL OUT, the next round.

Fixed:
- Game 2's targets were never drawn: "no island to land on". They were loaded (the stage GMA's
  NOCOLI_MOT_MATO_LV1Z..LV5Z) and collided (anim groups MOT_COLI_MATO_LV*Z at z -500, -1000, -1500 on stage 155),
  but the original draws them by hand, not as stage models: mini_pilot_draw.c pilot2_draw_targets, each in the
  most detail its size on screen calls for (100 / 40 / 0 of 480 lines; LV4 150; LV5 300), stage 157's riding anim
  group 1. Now view/target_view.cpp draw_islands2. Landing on one counts its ring (seen: 50 pts on stage 155).
- Game 1's targets were drawn and collided all along (stage 151's MOT_BGN_LV* groups).

Still wrong or unchecked:
- The camera behind the ramp and the controls in Mouse look: left for the `mouselook` agent (noted in
  owner-notes.md).
- (batch 3: checked, the original's rule) Nothing pushes a player who never touches the stick on the ramp.
- Game 2's results panel (pilot2_show_results) is still game 1's port (menus2.md row for Target 2).
- Effects and sounds were looked at only as far as the captures show (splash, FALL OUT, bubbles); not compared
  one by one.

## Monkey Race

Checked: game 1's six tracks and game 2's six (stage ids from race_courses*.cpp); the start, the computer
racers, items, laps, the clock, the map, the results.

Fixed:
- The stage's bumpers hit nobody, in both games. The originals run do_object_collision in the race
  (mini_race.c starts EVENT_STOBJ and EVENT_OBJ_COLLISION), so stobj_bumper_coli pushes racers off them with
  its sound 0x11 and a monkey voice 0x5A-0x61. Bumpers per track: game 1 3, 5, 5, 3, 3, 3; game 2 3, 40, 9,
  3, 23, 8. Now world/race.cpp calls collide_stage_things (things.cpp) for every racer after the racers' own
  bumps. Seen in a log of --race2 2: eight computer racers bounced off bumpers in the first 1460 steps, none
  before. A scripted race changes from the first bumper touched on; stage captures don't change.
- Game 2's map arrows pointed backwards: race2_ball_heading adds a half turn (0x8000) to the move's angle, and
  uses the monkey's facing when the ball is nearly still. They now also sit between steps, and are 0.8 / 0.6 in a
  split screen (1.0 / 0.8 alone), as fn_10_1FFE4.
- Game 1's map markers turn by the step's move (pos - prevPos) and fall back to the monkey's facing, as
  race_draw_map; they used the velocity.

Both games (not only Race):
- Pause: looping effects kept looping (the rolling ball, engines, wind), because their levels are set in steps
  and the steps stop. The originals' ball_sound isn't called while paused (ball.c returns on debugFlags & 0xA).
  Now audio_hold_loops silences every looping effect where it is for the pause and lets it go on after; what plays
  once plays out, and the pause menu's own sounds are heard. Not checked by ear (a capture's --movie stops in a
  pause); whether a particular game's engine or wind loop is meant to go on in the original wasn't compared.

Still wrong or unchecked:
- Items, computer racers' lines and the results were watched in captures, not compared rule by rule.
- (batch 3: checked, the original's rule) The bumpers' scale from the stage file isn't used by the collision:
  game 2's stobj_bumper_init doesn't use it either (0.75 of the model's radius, draw scale forced to 1).

# Party games: sanity pass (batch 2, 2026-12-08)

Played in captures (`--fight`, `--fight2`, `--bowling`, `--bowling2`, `--billiards`, `--billiards2`, `--golf N`,
`--golf2 N`, `--host-bot 60`, 7000-9000 steps) and compared with the SMB1 decomp (mini_bowling.c, mini_golf.c) and
the SMB2 decomp (mot_ape_main_loop.c load_ape_gameplay, mini_bowling.c, mini_billiards*.c, mini_golf*.c). The host bot
doesn't play these games: the 1P sits still in Fight and takes a long time over each shot in Billiards, so the
computer players and the rules were watched, not played against.

## Monkey Fight

Fixed:
- Fight 2 drew game 1's monkeys. load_ape_gameplay has no case for Fight, so the original uses the "main" set;
  we asked for ape/*_fgt.mal, which isn't on the disc, and fell back to game 1's monkeys. Now scene 1
  (view/apes.cpp). Seen in crops: game 2's AiAi and Baby in the balls, before game 1's.

Still unchecked: the computer fighters' targets (they rarely went for the still 1P), the scoring, rounds and
results compared line by line; the off-screen markers.

## Monkey Bowling

Fixed:
- Bowling 2 drew game 1's monkey holding game 1's little bowling ball. Now game 2's ape in its "bowl" set, posed
  as bowl_ape_pick_anim: leaning as it's placed, the run-up by power, the throw, the roll's first 30 steps,
  then by the roll's result (strike by the run, spare, nine-or-fewer, gutter / miss, fell out) and the
  challenge's end (view/apes_party.cpp pose_bowling). Only the watched lane's ape is drawn.
- Game 2's roll and replay run out at 1020 steps (0x3FC), game 1's at 900 and 300; we used game 1's for
  both. A skips a replay after its first 60 steps in both, and game 2's replay ends when the ball is done and the
  pins settle (bowl_roll_over). A scripted Bowling 2 game changes only where a roll or replay ran past the old
  limit; game 1's is unchanged. Wire 55.

Still wrong or unchecked:
- The ape voices at the result's ticks (0x59, 0x58, 0x1B, 0x1C at 246 and 120 steps left) and the run-up's
  grunts by power (0x3B12D, 0x3B020, 0x3B01F) weren't compared with our cues.
- The SPECIAL MODE strike end (BOWL_STATE_STRIKE_END) poses aren't ported.
- Game 2's replay still also ends at y < -50 (the original: y < -5 when more replays follow).

## Monkey Billiards

Still wrong:
- Game 2 puts its own ape ("bill" set, "s" models, lod 2) in every ball, with its own picker (mini_billiards_6.c
  fn_6_2CA60: the balls you may hit stand ready, the cue ball's shot by power, rolling by spin, kept upright,
  facing the camera at fouls and wins) and its own choice of characters (mini_billiards.c around line 2400).
  We draw game 1's monkeys in the numbered balls and the cue ball. The biggest thing left in this batch.
- Game 1's room: in the low shots a white area shows above the walls behind the score line (2600-5000 in
  final/sheet_billiards.png); the ceiling or what the original draws there wasn't checked. The score line is
  hard to read over it.

## Monkey Golf

Fixed:
- No hole had a flag, in either game. The originals draw the hole's own flag model in the cup, turned to the
  camera, by hand (golf_draw): game 1's m_golf.gma models 10-27 while aiming, in flight, following and in the
  fly-over, and not within 10 of the cup, at 0.6 on holes 1, 3 and 16 and 0.5 on 9-11; game 2's m_golf.gma models
  2-19 in the same views, see-through while aiming on the green (DRAW_FLAG). view/golf_view.cpp draw_golf_flag.

Still wrong or unchecked:
- Game 2's ape holds no club. The original draws the club (m_golf.gma 0x25 woods, 0x1A irons, 0x1B putter by
  club) from the ape's bone with clubMtx, which mini_golf_6.c sets through the address, backswing and
  downswing by character.
- Game 2's aim camera sits low behind the ball: on hole 4 (175 yd, par 3) the green and flag are hidden behind
  the fairway's rise. Camera, so only noted.
- The tree and flower objects (GOLF_0x_KI, GOLF_HANA drawn as m_golf.gma 0x28 / 0x26 in game 2) weren't compared
  with what our stage draws for them.

# Batch 3: game 2's own party games (2026-12-08)

Played in captures with scripts (`--host-bot` only drives the main game's stages, so in a party game the player
sits idle without one): `--boat 1` rowing L and R by turns to the finish and results, `--shot 1` sweeping the
sight and hammering A to GAME OVER and the next ride, and `--dogfight`, `--soccer`, `--baseball`, `--tennis` with
an idle player to their results (Dogfight's TIME UP and RESULT, Soccer's half time and second half, Baseball's
first innings). Compared with the SMB2 decomp's boat_draw.c, boat_ape.c, boat_ball.c, shooting_effect.c,
shooting_gun.c, shooting_target.c, tn_etc.c, tn_help.c.

## Monkey Boat

Fixed:
- The markers over the other boats were never drawn (fn_14_4BA0, fn_14_5240): common.gma's ARROW_1P..4P over
  people's boats and ARROW_COM in the player's g_ballColors colour over the computer's, kept 20 to 70 lines of
  480 tall far away (fn_14_4FFC), a boat close by or behind the camera shown tilted at the view's bottom edge
  (fn_14_5100), blended between view depths 1 and 4; none over finished boats, none at all once the view's own
  boat is home. view/boat_view.cpp draw_markers. Ours use game 1's common.gma arrows (the fight's).
- The oar flying off at the finish (BOAT_FLAG_PDL_OFF, fn_14_A0E8): at frame 23 of the finish jump
  (fn_14_10B28) with a tenth of the boat's speed and 15 steps of gravity up, at once for the last or a retired
  boat (fn_14_10CE4) with the boat's speed; it falls with AIR RESIST and runs out in a second. The oar also
  shrinks away while the power-up grows the boat (splashScale), and stays in the monkey's hands up to the
  release instead of vanishing at the line. view/apes.cpp step_oar.
- The push-off: FORCE_FIRE's right stroke at 0.9 (fn_14_10DE0) is played as the race starts. Ours is the view's;
  in the original the stroke's oar dipping into the water is what pushes the boat off (fn_14_B420), ours pushes
  every boat at GO.

Still ours or missing: the splash, wake, particles and vortex water effects (boat_effect.c, boat_wake.c,
boat_particle.c), lens flare; the stage's per-group draw rules (group 3 only under water, the reflection cut);
the rest is in docs/backlog.md.

## Monkey Shot

Fixed:
- No effect was drawn though cues were sent. Now the hit burst (sh_effect_hit_draw: each course's 14 burst and
  6 glow frames by frames left, over everything, sized by depth) on every hit and kill, and the dark and light
  puff where an enemy fires (sh_effect_puff_draw). view/shot_effects.cpp, view-only from the cues.

Still missing: the sparks, dust, score pop-ups (SCORE, SCORE2 with sh_digit), sight rings, wave flash, rays,
gather, shock and the boss's sparks, fire, flash and smoke; the RESULT2 tally, commend and ranking; the camera's
shake.

## Monkey Dogfight, Soccer, Baseball, Tennis

No whole missing thing found in the captures beyond the backlog's lists. Tennis's C stick: tn_etc.c copies it
into tn->substickX/Y and nothing in play reads them; the only use is tn_help.c's how-to-play page (zoom and pan).
So the mouse doing nothing in Tennis is right. Not done this batch: Baseball's CPU scripts (bb_cpu.c), Soccer's
ceremony and tournament, Dogfight's effects and HUD pictures.

Seen in captures but not ours to fix: in long captures the screen sometimes stays dimmed for many seconds after a
menu fades out (Shot after GAME OVER); the menus' fades now go by the clock and captures run faster than real
time, so this is likely the capture, not the game.

# Party games: sanity pass (batch 3, 2026-12-08)

The batch 1 and 2 lists above, worst first. Before and after captures from the same scripts and seeds
(`--billiards`, `--billiards2`, `--golf2 1` and `4`, `--bowling2`, `--bowling-special 2`, `--host-bot 60`);
game 1 and game 2 stage captures came out byte-identical. Wire 56.

Fixed:
- Billiards 2 draws game 2's apes (view/billiards_apes.cpp): the "bill" set's "s" models, lod 2, in every
  ball, made again each turn as bil_make_apes does (the shooter's character in the cue ball and the rack's
  last ball, the rest spread over the other characters, skipping the two players' when two play; shirts by
  count). Posed as fn_6_2CA60: the balls the shooter may hit stand ready while aiming, the cue ball's shot by
  power (the cue in its right hand only then, as bil_draw: game 2 draws no cue behind the ball, so ours is
  gone in game 2), curled up after it, rolling by how fast the ball turns, cheering at a rack won (the shooter
  by racks won), sulking at a foul. Facing as fn_6_2D264: toward the ball to hit at a turn's start, turned
  with the ball and back upright (bil_ape_keep_upright), toward where it rolls, at the camera at fouls and
  wins. Game 1's monkeys aren't drawn in game 2's balls any more.
- Golf 2's club (view/apes.cpp club_place): m_golf.gma's WOOD, IRON or PUTTER by club, 0.1 big, on the right
  hand with mini_golf_6.c's clubMtx by character through the address, backswing (the putter's eased over 16
  and 17 steps), downswing and follow through; held while the ball is still (golf_draw's DRAW_CLUB). It is
  small: mostly hidden by the ape's body from behind.
- Golf 2's aim camera: game 2's golf_camera_play looks at the ball + 0.98 (LOOK_HEIGHT) and adds 0xF500 to
  the pitch; we used game 1's 0.5 and 0xF300. The eye is now higher and looks less down (world/golf_camera.cpp).
  On hole 4 the green and flag are still behind the fairway's rise from the tee: with the decomp's numbers
  that is what the camera sees, as far as our stage collision and drawing are right.
- Billiards 1's room: bil_draw draws m_bill.gma's BILL_CEIL while the eye is under 30, and BILL_PILLAR00-03
  and BILL_TANA (the banana shelf) by the camera's yaw. We drew none of them, so the white clear showed above
  the walls in low shots. The score line now sits over the dark ceiling.
- Bowling 2: the ape's voices at the result's ticks (246 and 120 steps left: 0x59 strike, 0x58 spare, 0x1B a
  good first ball, 0x1C a poor one or a gutter that reached the pins; the challenge's and Special mode's by
  the same rule) and the run-up's voice by power at 70 steps (0x12D, 0x20, 0x1F; we had 0x12D at a full-power
  throw only). New cues BowlingCue::swing and voice. Seen in cue logs, not heard.
- Bowling 2's Special mode strike end poses (BOWL_STATE_STRIKE_END) by the roll's pins and the run of strikes.
  Our Special mode scores on the ordinary card, so the run is card.strikes; the original keeps its own count.
- Bowling 2's replay ends at y < -5 only when more replays follow (bowl_replay's bowlReplayNum > 1); game 1
  keeps -50.

Checked, no change:
- Target's start: game 1's camera (pilot_camera_start: the start's yaw, eye 1 up and 3 back from 0.5 over
  the ball) and the ball's facing (the start's yaw - 0x4000) are the decomp's.
- Target's ramp: the original has no push for a player who doesn't move (pilot_ramp waits for A).
- Race bumpers' scale: see above.

Still wrong or unchecked:
- Target 2's results panel (pilot2_draw_results: the 0xB0D bar with MONKEY TARGET 2 and "- N ROUND FLIGHT -",
  a 0xB12/B10/B13/B11 panel per player with the rocking face, the 0xB04 tag and the 0xB0C score box) is
  still game 1's port. Not started.
- Race: items, the computer racers' lines and the results still not compared rule by rule. Not started.
- Billiards 2: the cue ball's cheer after a good shot (bil_shot_end's 0x80000 at a near-pocket eight or the
  rotation's 60 points), the replay's curled-up apes (0x800000) and the lag's apes aren't ported; all at
  once (our own mode) gives each cue ball its shooter's ape.
- Bowling 2's voices weren't heard, only logged.

# Batch 5: the batch 3 leftovers (2026-12-08, sane5)

Played with sane3's scripts (`--shot 1`, `--shot 3`, `--boat 1`); the boss fights were reached and ended with a
throwaway local edit (ride skipped, no lives lost, the boss dying at once), not committed.

Menu fades: the screen fade stepped inside the draw, and captures skip drawing frames nobody sees, so in long
captures a fade stopped part way (Shot's menu stayed dimmed through the next ride). It now steps on the game's
60 Hz steps in main.cpp, as many as the world took that frame (or, paused alone, only while the pause menu's way
out runs), and is drawn between steps by the step's fraction: frame-rate independent, the same in captures, held
by the pause. Seen: Shot to GAME OVER, its menu, and the next ride undimmed.

## Monkey Shot

Fixed (view/shot_effects.cpp, shot_effects_screen.cpp, from the cues; new cues shot_cue_wave, shot_cue_points,
shot_cue_points2 carry the place and the points):
- Sparks on every hit, kill, weak-point hit and bounce: 20/10/6/5 by players, falling streaks of eight beads a
  segment between their last four places in the player's colour (models 114-117 etc.), moving with the ride's
  camera, over everything (sh_effect_spark_*).
- Score pop-ups (SCORE 3 s, SCORE2 1.5 s for weak points): the digit models in the player's colour and the orange x2
  mark when doubled, rising out of a line, jumping up turning, wobbling, then spinning and shrinking to the
  player's score corner; each a step deeper so they don't cut each other.
- The ring out of a sight as it fires (sight_size, the player's colour), the flash where a wave comes from (path
  start, turning, grows and goes over a second; not Planet Monkeys 91-92 s).
- The boss: leo's rays (flickering added triangles, every 20 frames from 4 s), the gathering ring at 6 s (clearing
  the others), the shock ring and a hundred boss sparks when leo or tako explodes, and the camera's shake (the
  spring of camera_shake_main, kicked when the boss's shake starts).

Still missing: the boss's flash, fire and smoke (sh_flash/sh_fire/sh_smoke), tako's arm chips, the screen flash and
glare, the 176 s tail-blink wave flash, the score counting up as pop-ups land; the RESULT2 tally, commend and
ranking (not started).

## Monkey Boat

Fixed: the wakes (boat_wake.c, view/boat_wake.cpp): 48 points a boat laid across its water line each step and
spreading sideways by a fifth of their half-width, two added strips of WAVE_EFFECT01_vtx's picture, faded in over
the first 30% and out over the last 5%, by speed, pulsing with the frame.

Still missing: splash, particles, whirlpool water, lens flare, the stage's per-group draw rules.

## Not reached this batch

Dogfight's effects and HUD pictures, Soccer's ceremony and tournament, Baseball's computer scripts (bb_cpu.c).

# Batch 6: Dogfight's effects and HUD, Shot's score (2026-12-08, sane7)

Played with scripts (`--dogfight --seed 3` flying, firing and launching for 1600 and 11400 steps, `--fighters 8`;
`--shot 1` with sane3's shot.txt). Before/after: the same scripts on the old build and main's.

## Monkey Dogfight

Fixed (view/dogfight_effects.cpp, from the cues and the pilots; screens/dogfight_hud.cpp, dogfight_results.cpp):
- The effects (dogfight_effect.c): the explosion where a shot hits the stage or a plane (m_dog2.gma 46-69, a
  model every other step, at least two pixels big, 0.15 for a bullet in a plane and 0.5 otherwise, moving
  with the plane, see-through in the hit plane's own view); smoke puffs (model 0x6E, at least 12 pixels)
  every 0.1-0.2 s behind a downed plane; the exhaust streaks (five added lines a step behind a person's plane
  under throttle, from where each was on the screen a step ago); the missiles' smoke trails (80 points a
  missile, one every second step, a 0.3 wide added strip of model 0x75's picture facing the eye, fading
  along it and out after the missile stops); a picked-up item circling up round the ball for half a second,
  then flying in its player's view to the score's corner (bananas) or the top middle (missiles). Bullets
  are drawn at twice their size, as dogfight_missiles_draw.
- The HUD in bmp_dog2's own pictures and fonts (FONT_DOG_*, a new bank and seven fonts in text.cpp), placed
  as the original's one-view layout: the face, the player's face cell (1P-4P or COM by ball colour), the
  score and the life bar; the other planes' list in the top right (face, score, small life bar, blinking
  while down); the clock box with the seconds, blinking over the last six; the missiles left (blinking at
  none); the speed in mph with its picture; the altimeter (by the stage's ceiling, the view's plane in its
  capsule with its face, the others' arrows, 0 / half / ceiling, the height blinking above the top); the
  radar frame; MISSILE ALERT and LOCK ON; "MISSILE HIT" for 1.5 s or "SHOT DOWN" for 2 s to the shooter, with
  the face of the plane it hit (new Pilot::hit_steps, hit_note in the old padding: wire bump at merge); the
  points popup blinking at the top.
- The results: the dark screen, then a card per plane sliding in from the right (number plate by player,
  rocking face fading into its smile, the face cell, SCORE and the score counting up from 1.5 s), two to a
  row, up to eight.

Still ours or missing:
- The radar's blips: the original draws m_dog2.gma models (0x54-0x57 planes, 0x76 items, 0x73/0x74 missiles)
  in screen space; ours are the altimeter's arrows turned by heading and coloured dots. Not compared by eye.
- The other planes' list holds every other plane (the original: the computer's only, people have their own
  views); with many, the altimeter moves down under it. (Survival's mark, the round's medals: batch 12;
  CHANCE TIME is unreachable in the original.)
- Split screens use the one-view layout (the original's layouts 1-4 shrink and move things).
- The exhaust's place (under and behind along the ball's -z) is ours: the original uses the ape's
  orientation, which we don't keep. The 3D sight, the fly-in and podium cameras are still ours or missing.
- (The results panel's slide out: batch 12.)

## Monkey Shot

Fixed: the HUD's score counts in each pop-up's points as it lands (sh_effect_score_main adds them at its
last step, shooting_disp.c counts them into the shown score 100, then 10, then the rest a step). View-only:
ShotView::shown_score, the world's score is unchanged. Seen: 0000000 while the first 50 flies, 0000050 as
it lands with the next still flying (before: 0000050 and 0000100 at once).

## The prize-giving (mini_commend.c)

In: world/commend.cpp, world/commend_games.cpp, view/commend_view.cpp (+ commend_props.cpp),
audio/commend_sounds.cpp, records.cpp; menus2.md 10.1 has the rows. All twelve game 2 party games end in it:
Soccer (the winning team in a row in its colour, white fades), Shot (by score, anyone with lives), Race 2 (on
each course's own spot and turn), Boat (0, 0.5, -10), and from commend_games.cpp Dogfight (by score or
survival, each island's spot, the 0x1E grey letters on 0x99), Fight 2 (the most rounds first, the rest last,
turned by the stage theme's light: 19, 20, 34), Bowling 2 (no confetti, 0x40 grey added letters, A after 480),
Billiards 2 (by racks; the ladder's last round won: four computers under the player's own podium), Golf 2,
Target 2 (0, 147.5, 394.5), Baseball (a side each, YOU WIN / YOU LOSE alone, (0, 1, -30)) and Tennis (winners
first, YOU WIN if a person won, beside the court). The camera, the message's sounds and the leader's A are in
World::commend; each machine draws the rest. The letters are refracting glass (SurfaceKind::refract on the
screen copy, fn_1_8B44): the scene behind bent by common.gma 97 at the normal, times the message colour (or
plus it), and common 95's shine. GonGon sees stars (common 37, effect 0x17) from frame 186 of his cheer.

Records (records.cpp, the user folder's records.txt, game 2's defaults): Shot's three courses' best five scores
and Race 2's six courses' best five times and best laps. A lone gunner, or a time attack racer, is asked
(Player::record); its own machine answers with the place (CommandKind::record) and keeps it. Out of the
records there is no prize-giving (the original's ranking screen would come; we go to the menu); a place is
RANK IN on that podium. Shot alone no longer needs lives, as the original.

Captures (--fps 60 --movie, a frame a second): the scratchpad's commend2/
{dog,fight,bowl,pool,golf,target,base,tennis,race,gon}_sheet.png. `--end-at FRAME` ends all twelve then, player
1 ahead (Race in its running order).

Still to do: Bowling's own camera up to the face fireworks (mode 17) and the fireworks; Golf 2 and Billiards 2
stand at the stage's middle (the original loads a results stage for golf); the games' own sounds and voices at
the ceremony (Baseball's bb_se 0x57/0x5A, Tennis's 0x7E/0x80/0x82); Bowling, Golf, Target and Dogfight alone don't ask records (they're RANK IN); the
confetti's fade near the camera; no name entry or ranking screen.

## Not done this batch

- Baseball's computer scripts: done in batch 8.
- Shot: the RESULT2 tally and ranking; the boss's flash, fire and smoke
  (ET_TMP001-003) and tako's arm chips; the screen flash and glare.
- Boat: the stage's per-group draw rules and boat_effect.c's effects: done in batch 9.

# Batch 7: Boat's spray, Baseball's prize-giving spot (2026-12-08, misc2)

## Monkey Boat

Fixed: the spray (boat_particle.c and its callers, view/boat_splash.cpp): a pool of 200 particles, each with its
emitter's drag, pull and last-30-steps fade, drawn flat to the camera between 1.4 and 100 in front, writing no
depth, blended between steps. Where an oar's blade dips under the water (fn_14_DADC: the oar's turn from the
monkey's hands, 0.9 along it, SPLASH_B), off both sides of a boat coming down into the water (fn_14_DD70,
WAVE_EFFECT02, every other step by the boat's number), and while the whale lifts a boat its water column
(boat_effect.c's MIZUBASHIRA_A, 0.3 s rising and fading on sines, every fourth step) and spray. The particles'
directions are turned from the last one's as the original keeps its matrix. Random numbers are the view's own.
Seen in a --fps 60 movie of `--boat 1` with sane3's boat.txt (frames 600-900).

Still missing (the whirlpool water: batch 8; Boat has no lens flare, see batch 8): the stage's per-group draw
rules, boat_effect.c's bomb burst (BOWL_BOMB01-39), the cover over a submarine, the item icon over the boat and
the submarine's parts, and the item bursts' particles (boat_item.c, boat_wave.c's requests).

## Baseball

Fixed: the prize-giving stood at (0, 1, 30), behind home plate: ours turned the spot round before moving
there. bb_result.c moves to (0, 1, -30) and turns there, so the podiums are in the outfield before the stadium's
sign. Seen in a --fps 60 movie of `--baseball --end-at 200`.

Not reached: Baseball's computer scripts (bb_cpu.c).

# Batch 8: Baseball's computer (2026-12-08, misc3)

## Baseball

Fixed: the computer plays bb_cpu.c (src/world/baseball_cpu.cpp). Each side has a pad, as bbInfo.pads: its
person's stick, newly pressed buttons and held L and R, or the computer's, which runs the original's 55 scripts
of inputs (BbCpuPad's next, running, last and now flags, the batter's walk made as it goes). The pitcher picks a
formation (by level: the draw's, a safe one or any; again after a run and one time in ten) and steps L or R to
it, walks on the mound at step 25 (bbCpuMoves), throws at 100, holds one of nine throw sticks through the
wind-up and plays one of sixteen pitch scripts from step 5 of the pitch (bbCpuPitchChances by level). The
batter picks the best uncovered pocket at the level's chance, walks forward or back and sideways to meet the
ball on its aim, looks at the pitch three times at the level's distances and swings 7 steps before the ball is
the pocket's distance in front (bbCpuSwingTimes). The fielders' pad brings the nearest fielder the ball hasn't
passed into its way. A person who is away is played the same way (the computer's steps start afresh when it
takes over; seen: 14000 steps alone go on through Bot 2, the scratchpad's misc3/final/sheet.png). People's inputs now go through the same
reads as the original: bb_ball_aim (the stick's squared length), bb_ball_set_throw and bb_ball_set_curve (the
stick's direction), bb_batter_walk, bb_fielder_walk, and L/R read every 11 steps (BbFielder.timer); the pitch
loses 0.03 a step over 0.3 without stopping at 0.3. World: Baseball's cpus, cpu_pads, pads; wire 62.
Seen in 6000 steps of `--baseball` alone (the computer bats for the idle player): strikes, balls, a foul and
an out into a pocket; before: the scratchpad's misc3/bb0/sheet.png, after:
the scratchpad's misc3/bb1/sheet.png.

## Monkey Boat

Fixed: the whirlpool water (boat_vortex.c's draw, view/boat_whirl.cpp). The two spirals' vertices are moved
onto the water every frame, the waves (fn_14_14114) and every whirlpool's dip (fn_14_23F98) under each, so the
whirlpool is a funnel; they turn -256 a frame left and fade on the sine, drawn added, no depth written, their
picture scrolled twice (-0.005 and -0.01 a frame) and warped by TAR_IND_MAP_B (4 times as fine, -0.002 a
frame, rows 0.03), the third layer as a mask. Timers, waves and scrolls are blended between steps. Ours: the
two layers are two added triangles (GX adds them in one pass), the vertices' colour is one per triangle, the
warp is centred on 128 (GX_ITB_NONE in the original), and the mask scrolls with the layer. Seen with a
whirlpool started 9 ahead of the boat (a throwaway change) in `--boat 1` with sane3's boat.txt, frames
760-850: before the scratchpad's misc3/w3/before.png (a flat spiral over the
monkey), after the scratchpad's misc3/w3/sheet2.png.

Not a gap: the lens flare. boat_draw.c calls lens_flare_draw_mask and lens_flare_draw only while
backgroundInfo.unk8 has bit 0, which background.c clears at every load and only bg_jungle_init and
bg_space_init set; the boat courses' background is BOAT (bg_boat_init, BG_INIT_BODY alone). So Monkey Boat
shows no lens flare, and ours shows none (stages 138-140 read background 0, find_sun has no sun for it).

# Batch 9: Boat's stage and effects, Tennis's wait (2026-12-08, misc4)

## Monkey Boat

Fixed: the stage's draw rules (boat_draw.c fn_14_53D4, view/boat_stage.cpp): by the anim group's id, group 3
(course 3's cloud sea) only with the camera under y -3; groups 2 and 12 (bridges, flowers) not in the quarter
round (30, -30) opposite the camera (fn_14_613C); on course 3 (boatReflectFunc fn_14_5D9C) no model or
instance across y -3 from the camera; group 8 (MOT_FAROBJ) lifted 300 while the camera is over the water,
coming down over 10 under it; groups 1 and 8-15 draw no instances. The start gate, or the goal gate once the
view's boat is on its last lap past half way (fn_14_62A4: STARTGATE and GOALGATE are in no group; before
there was no gate). Seen: the scratchpad's misc4/cmp1.png (before left, after
right) and cmpgate.png (the gate through the bridge).

Fixed: boat_effect.c's effects (view/boat_effects.cpp, from cues and the boats' state, stepped once a world
step and blended): the bomb burst (BOWL_BOMB01-39 square to the camera, 5.5 tall, where a fired thing
bursts, not where a whirlpool starts instead); while the power-up lasts, the clear half swinging shut over
the monkey and SUB_SCOPE, two SUB_ENGINE_L and two SUB_SCREW growing out of the boat's middle in half a second
(and back in its last half second), each screw spinning with its side's stroke and running down at 0.97; the
new item's ITEM_A-D over the player's own boat, blinking, for 60 steps. Water Dragon Route's falls throw
spray (boat_wave.c's stage 0x8C requests). Seen with a throwaway that gives player 1 the power-up and a
torpedo: misc4/fx_power.png, misc4/fx_burst.png (before: none of these were drawn). The falls' spray was
only glimpsed (misc4/fall/f_400.png, a throwaway start near the first fall).

Still to do: the podiums (WINSTAGE_1ST-4TH, fn_14_605C) for boats in the 0x2000 place.

## Tennis

Fixed: the wait before A ends the prize-giving counts once the camera's visits are over (tn_seq.c's
commendTime, from 121 when no person won: 299 steps then). Singles have no visits, so they are unchanged
(seen: misc4/tennis/sheet.png, out at about 420 steps). World: Commend's flag commend_wait_after.

Not reached this batch: Bowling 2's fireworks camera, Golf's results stage, the games' own prize-giving
sounds (Tennis's 0x7E at commendTime 121 if a person won, 0x80 or 0x82 at 241: tn_seq.c), records alone,
Billiards 2's cheer and apes, Race's rule-by-rule check, View stage at night.

# Batch 10: Bowling 2's fireworks, Golf 2's results stage, prize-giving sounds, records alone (2026-12-08, misc5)

Fixed:
- Bowling 2's prize-giving: bowl_camera_results' camera (half a unit further back while it visits, two then five
  back after; tilted up toward 0x900 while a face firework is in the air, down at 0.015 a step without one) and
  mini_bowling_4.c's fireworks (view/commend_fireworks.cpp): a rocket every 45-108 steps from below, ring
  bursts of 128 sparks to the sides and every eighth a winner's face (firework_bits.h's four bitmaps), trails,
  sparks fading between the kind's two colours, a dying burst blinking out, the launch and burst sounds 0xAB and
  0xAC panned by x. Each machine steps its own from World::tick. Seen: misc5/bowl_before/sheet.png (level camera,
  no fireworks) and misc5/bowl_after/sheet.png, misc5/bowl_after/two.png (AiAi's face over the podium).
- Golf 2: from the last card straight to the prize-giving, on hole 18's stage whichever nine was played
  (golf_load_results_stage). Seen: misc5/golf_before/sheet.png (hole 1's field) and misc5/golf_after/sheet.png
  (hole 18's, with its flowers).
- The games' own prize-giving sounds (commend_games.cpp party_commend_sounds): Tennis's 0x7E at commendTime 121
  if a person won and 0x80 (0x82 if none) at 241, from Tennis's bank; Baseball's 0x57 (0x5A on YOU LOSE) as its
  timer reaches 1 and the call at 120 (0x58 YOU WIN, 0x53 1P WINS, 0x54 2P WINS), from its bank. Not heard
  (captures have no sound).
- Records alone (records.cpp, commend_games.cpp ask_party_record): Bowling 2 (types 16, 17, 20-22: Normal,
  9 pins, Special 1-3), Golf 2 over 18 holes in stroke play (23, fewest strokes), Target 2 (12 for 3 rounds,
  13 otherwise) and Dogfight by points (30-32 by minutes), with nameentry2.c's default tables. Out of the five,
  Bowling, Golf and Target go to the menu instead of the prize-giving (the original's ranking screen); ranked
  in, the podium shows the place. Seen with a throwaway end at 500 and at 5 points in Target 2:
  misc5/target_rec.png (RANK IN, then the menu).
- Billiards 2: the shooter's ape cheers while a shot rolls toward a win (state 21's 0x80000: the 9 down after
  a fair first hit, the 8 near the called pocket, rotation past 60). Not seen in a picture: the apes are too
  small at capture size; a throwaway forcing it built and ran.

Checked, no change: Race's results in both games (points, unfinished computers' points, result waits).

Not reached: Race's items and computer lines, Billiards 2's lag and replay apes (no lag or replay in our
Billiards), View stage at night on the bonus stage, Boat's WINSTAGE podiums.


## Batch 11 (misc6, 2026-12-08)

- Race, items and computer lines compared rule by rule (mini_race_2.c race_cpu_use_item, race_use_item,
  race_fire_shot, race_drop_item, race_cpu_push; mini_race_7.c race_spawn_box, race_box_collect; game 2's
  race2_cpu_wants_item, race2_cpu_push, race2_spawn_box). Fixed: game 1's box goes to a place drawn from
  raceBoxPlaces (26 entries; ours had the same weights in another order, so other draws); game 2's computers
  take the hand-placed spots on stages 134 and 136, pull back to their line across the ground only and not
  while hit, stop the dash shouts while floating, and don't aim at a fallen racer. The rest matched.
  misc6/race2_before, race2_after (track 4, computers going round).
- Bowling 2's podium ape: the original's choice already (the lane ape's charaId); the "other character" is
  AiAi wearing the prize from frame 150 of his cheer, as mini_commend.c draws it. misc6/bowl_zoom.png, bb.png.
- View stage on the bonus stage: the sky's turn stands while paused there (bg_bns2_tick), so night stays
  night. misc6/vn_before, vn_after (alike: the orbit camera sees only the sky below the horizon).

Not reached: Boat's WINSTAGE podiums, lone Golf 2 over 9 holes and match play, Shot's RESULT2 tally, the HUDs
not drawn between steps (rush_show, Rush nudges, billiards, baseball, tennis), Dogfight's radar models, round
stars, CHANCE TIME, Survival's infinity mark, split-screen layouts and the results panel sliding out.

## Batch 12 (misc7, 2026-12-08)

- Drawn between steps (Canvas::part): the Rush board's rows (step_row's next place, part of the way: rush_hud
  and the results board rush_show), their shakes and flashes, the goal time's ease-in, the nudges' pop, shake
  and fade; Baseball's wheel (turning baseball_wheel_turn a step until stopped), its map's balls (from the step
  before, View::previous) and the calls growing in; Tennis's calls growing in; Billiards' power gauge
  (power_step part of the way). 165 fps strips, misc7/fps: bb_before 12 of 30 frames unchanged, bb_after 0;
  bil_before 19 of 30, bil_after 0; tn_before jumps every third frame, tn_after even; rs_before.png and
  rs_after.png (the board's second row in pairs of equal frames before, moving every frame after). The nudges
  weren't captured (they need a second machine's pause menu).
- Dogfight's results (dogfight_round_over, dogfight_results_panel_main, dogfight_pick_winners): the results phase
  is the panel's time (the original's timer less a second). The dark lifts from 4 s, the panel slides out left
  from 4 s and is gone at 5 s; then WIN (yellow), LOSE or DRAW over each view and the medal (bmp_dog2 0x1C) for
  a round won under the winner's face, blinking, and by the computers' faces in the list. Survival has no panel:
  the words and medals at once. The HUD stays under the dark and panel, as the original's sprites do; our
  controls line goes in the results. misc7/dogres/sheet.png, star2.png; dogsurv/sheet.png.
- Survival's clock: the infinity mark (font 3's ∞, drawn as the clock font's 8 on its side). misc7/dogsurv/clock.png.
- CHANCE TIME isn't reachable in the original: only dogfightFlags 0x20 turns it on (ten times the points and the
  words in the last 10 s, the banner at 11.5 s), and nothing sets that bit (the menu flips 1, the game sets 0x10
  and 0x40). Left out.

Not reached: Dogfight's radar models and split-screen layouts, Shot's RESULT2 tally, game 2's other backgrounds
standing in View stage (24 bg_*.c check is_game_paused_and_in_view_stage, each its own part), Boat's WINSTAGE
podiums, lone Golf 2 over 9 holes and match play.

## Batch 13 (misc8, 2026-12-08)

- Shot's RESULT2 (shooting_mode.c sh_state_result, sh_state_result2): the result goes on at anyone's A, or after
  10 s from the goal, 3 s from LOSE (ours had 10 s for both and only the leader's A or Start after 1 s). Then the
  tally stays till A (no time limit, as the original), the screen goes white over 60 steps with the music, and
  the prize-giving comes in from white. A world phase (ShotPhase::result2, MonkeyShot::leaving), wire 70.
- Shot's results now show the apes: each gunner's ape stands before the camera at sh_ball_result's places,
  facing it, with the course's GUN model in its right hand (GonGon's left), sh_draw_guns' offsets; posed by its
  lives (7,2 or 8,0) from a random frame, and anew in RESULT2 (7,4 or 8,1). Our tally's title moved to the top
  and the rows below, so the apes stand between, as in the original. misc8/shot_before (no apes, white at once
  on A), misc8/shot_after/sheet2.png (1300 RESULT, 1320 RESULT2's new pose, 1420-1440 the white fade).

Not reached: Boat's WINSTAGE podiums (the facts gathered are in backlog.md: the states, the places in all
three courses, the view split), lone Golf 2 over 9 holes and match play, Dogfight's radar models and
split-screen layouts, game 2's backgrounds standing in View stage theme by theme.

## Batch 14 (misc9, 2026-12-08)

- Boat's podiums (boat_ball.c states 7-12, boat_camera.c modes 2-7, boat_draw.c fn_14_605C): two seconds after
  the goal a boat goes up out of sight with sparkles while the camera stays to watch, then falls onto its place's
  WINSTAGE podium with the orbit camera; the last of two or more drifts on. A view on a podium boat draws the
  podiums and only podium boats, the others only the rest. misc9/boat_before (the old orbit of the drifting
  boat), misc9/boat_p1/sheet.png (800-995: up, the podium, the results over it), misc9/boat_2p/sheet.png (split).
- Golf 2 alone over 9 holes or match play: under par the white fade into hole 18's scene with the round's end
  box and song 0x44; over par white and out (not captured). misc9/golf_under/sheet.png.

Not reached: game 2's backgrounds standing in View stage theme by theme, Dogfight's radar models and
split-screen layouts, Shot's intro layout (COURSE 1 over the clock) and its result screen (columns, white copy,
the jumping camera).

## Batch 15 (misc10, 2026-12-08)

- Game 2's backgrounds in View stage: is_game_paused_and_in_view_stage is misnamed. It is 1 when paused
  (debugFlags 8) with the View event *not* running, so the 24 bg_*.c ticks and ev_background_main's clock
  stand in the pause menu and go on in View stage (pause_menu.c starts EVENT_VIEW with the pause bit set).
  Ours had them standing in View stage (the bonus sky since misc6, sea, whale, pot, bubble, gear, space); now
  each theme steps on the background's clock (`background_clock`: the world's steps plus View stage's), and the
  pause menu stands them with the world. misc10/vsea_before, vsea_after, cmp600.png (lamps, bubbles, fish move).
- Dogfight's radar blips are m_dog2's models (planes 0x54-0x57, item 0x76, missiles 0x73/0x74 in orange), seen
  from above, turned as they head, blended between steps. misc10/dog1/radar.png.
- Shot's intro title as sh_hud_title (-Beginner Stage- in orange, the name in its colour, font 3 bordered); the
  clock it covered was ours and is gone (the original has none). misc10/shot_intro/sheet.png.
- Shot's results as sh_draw_result's columns. misc10/shot_cols.png.

Not reached: Dogfight's split-screen layouts (dogfight_hud_make's layouts 1-4, scales 0.61/0.56, every part's
per-layout place, the live logo and separators), Shot's screen copy and jumping result camera, Golf 2's
under-par box (bitmap 0x44, font 3 squeezed, the celebration motion, the name plate).

## Batch 16 (misc11, 2026-12-08)

- Shot's screen copy (sh_draw_scene, sh_draw_screen_copy): in the results and while the stop watch holds, the
  stage and background go grey (an I8 copy) at 0xCC times 0xFFFEF8, and the apes, targets and effects are drawn
  over it with the depth cleared (the original's quad writes the far depth). Not mirrored: x1 is the right edge,
  so its u 1 is the right way round. Renderer: Scene::after_copy (a scene drawn whole after the copies) and
  Quad::grey. misc11/res_before, res_copy, cmp_ape.png.
- Shot's result camera (sh_camera_result): a place of the course's list every 4 s and at once, drifting a tenth of
  a step a step, with a cut. misc11/res_cam.
- Shot's results: bmp_gun2 (bitmap group 20) loaded; banner 0x1403 behind the title, each player's plate
  (0x1402's quarter) at sh_hud_sight_put_lt's place, sh_rainbow on the best total. One view for everyone, so
  Shot's HUD keeps the 1P size with two at a machine. misc11/res_ban.png, res_ban2.
- Shot's intro: PERF 15 s (the camera round sh_init_stage's gathering place, the title over the first 5 s),
  PERF2 2.5 s to the path's start, START 3.5 s (READY at 3, GO at 1); A after 6.5 s or Start skips with the
  quarter second fades. The gathered apes aren't drawn (backlog). misc11/intro, intro_skip, intro_a, intro3.

Not reached: Dogfight's split-screen layouts (dogfight_hud_make's layouts 1-4, every part's place, the live logo,
the separators), Golf 2's under-par box (bitmap 0x44, font 3 squeezed, the celebration motion, the name plate),
the pause menu check of game 2's backgrounds.

## Batch 17 (misc12, 2026-12-08)

- Shot's intro apes (sh_ball_perf, sh_ball_perf2, sh_state_perf's motion 23): in their balls round the gathering
  place, turning faster from 7 s before PERF's end, rising off at 5 s with sound 0x126 and sparkles, then down to
  their places before the path's start; the camera looks up as ball 0 rises and then at it as it comes down;
  PERF2 holds them bobbing, its first half second in front of the last ape (n 1; n 2-4 can't be reached in
  2.5 s). World: MonkeyShot's intro_pos, intro_vel, intro_yaw, intro_turn. misc12/intro/sheet.png (before:
  misc11/intro/sheet.png, no apes, the camera on the place).

- The plain pause menu holds game 2's backgrounds still, as misc10 made it: stage 2 (jungle) paused at 300,
  shots at 400 and 880 differ only inside the menu's box. misc12/pause/sheet4.png (the fourth is the difference).

Not reached: Dogfight's split-screen layouts (the facts are in backlog.md; before pictures
misc12/dog_before.png for 2, 3 and 4 players), Golf 2's under-par box, Fight 2's line-by-line check.

## Batch 18 (misc13, 2026-12-08)

- Dogfight's split-screen layouts (dogfight_hud_make, dogfight_view_x/y): the HUD is drawn once over the whole
  screen with each view's edges (main.cpp builds a DogfightPane per view; screens/dogfight_hud.cpp,
  dogfight_split.cpp). Layout by views: 1 is 0, 2 is 1 (over each other), 3 and 4 are 3 (quarters). Per layout: the
  radar's size and place (1, 24, 168; 0.611, 24, 96; 0.556, 12, 96), the status (the big face only in one view,
  font 0x82 and the score at 104 in quarters, the narrow life bar dog_life_m / dog_life_waku_m in quarters), the
  stars, the missiles, the speed (the top view of two 55 up), the altimeter (y 158 / 30 / 50 / 54 by view; with 3
  or 4 views half wide and without capsule, face, lines or numbers), the warnings at 0.8, MISSILE HIT 50 up in a
  half-height view, the points popup, WIN / LOSE / DRAW at 0.65. Once a screen: the clock (532,22; 532,204;
  278,224) and the list (536,58 or 536,244) of the planes no view here follows; the separators (game 2's common
  "frame", 0x4C: across in two views, both in quarters, reaching a wide window's edges); with three views the
  LIVE logo (dog_live, 0x25) and its thirteen tinted stars (dog_live_shine) on their tilted ellipse; the last
  five seconds counted once in the middle with dogfight_countdown_main's grow, hold and pop (font 9). A wide
  window keeps each part to its view's edge; the UI scale grows each part about its view's corner (splits only
  shrink; one view's altimeter shrinks to stay clear of the list and the speed). Ours: the controls line (fitted
  short of the altimeter, only while flying), the sight (sized by the view), READY / GO / TIME UP.
  misc13/dog_after1.png (1-4 views at 640x480), misc13/wide.png (2 and 3 at 1280x540), misc13/ends2.png,
  misc13/z1.png (UI scale 150 and 100); before: misc13/dog_before.png.

- Golf 2's under-par box (golf_draw_round_end, golf_draw_nine_slice, golf_draw_name_plate at 120): game 2's
  common menu_kiwaku (0x44) in nine slices with 6-texel edges, 540.8 x 115.2 round (320, 155); the three lines in
  font 3 (proportional) squeezed to 85% / 77% at y 115, 144, 173 in yellow; EVEN   PAR / UNDER  PAR in font 9 at
  0.75 from (104, 40) / (93.2, 40); the name plate (glf2_sheet_line 80 x 6 at y 400, out to a wide window's
  edges) with the character's face, name and "Score -n"; the monkey cheers with one of hudApeMotions (0, 2, 4, 6, 8)
  each time the last has played twice (ours picks by the step and ball, the same on every machine; the
  original's rand()). screens/golf_hud2.cpp, view/apes_party.cpp. misc13/golf_after/sheet.png (four moments, the
  motions change), misc13/golf_compare.png (before misc9, after).

- Fight 2 checked line by line against mini_fight_13.c and mini_fight_4.c: the computer's target pick
  (fight_cpu_pick_target: rank, the ramp to targetRankEnd, KO points as rounds won, distance, credit, charging,
  boxes), its pad, the charge's release and wait match. Fixed: the sudden-death survivor ranks 100 up (both
  games' fight_rank_players; ours had 1000), and when the last fighters go out on one step the survivor is the
  last of them in order still in as the step began (fight_sudden_death_play), not nobody. The rest of the
  scoring (10, 20 for the sole or shared leader short of everyone, 5 each when nobody gets credit) and the rounds
  (rank 0 wins a round, the time-up tie goes to sudden death, rounds to win) already matched. misc13/fight2/sheet.png
  (four computers fighting and scoring).


## Batch 19 (party20, 2026-12-09)

- Two and three views as both originals lay them out (camera_setup_splitscreen_viewports; game 2's options
  SEPARATE and its wide screen's dogfightViewports2PWide). Video page: "Two views" Stacked / Side by side,
  "Three views" 1st wide / 2nd wide / 3rd wide / Quarters (splitscreenMode 0-3; 1st wide is the originals'
  default, so three views are now one wide over two halves in every game). `--split-two N`, `--split-three N`
  for captures. Each machine's own; nothing in World.
- Dogfight's layouts 4 (two side by side) and 2 (three with one wide): the status at 24, 24 (16 more on the right
  view) with the big stars, the clock at 278, 16, the list of planes along the bottom at 280, 424, the
  altimeter at 158 down, the separator down the middle (4); the clock at 532, 204, the top right view's speed
  55 up, the separators across and down the half the narrow views share, no LIVE logo (2).
  party20/two_side.png, three_a.png, three_b.png, three_c.png (640x480, 15 s in), course3.png (a course).
- World 3's board (and every story board): the balls' spins, the throw and the preview came from each machine's
  own running random, so the half-coloured stage balls turned differently on host and client. Now seeded from
  World (the world, its beaten stages, starts), and the board starts again if those change under it.
  party20/board_host.png and board_client.png (host and client on 127.0.0.1, the same balls).

- The soak's four junk worlds that went unsound after stepping (docs/netcode.md, Soaked): closed in world_is_sound
  (Race 2's multipliers, the ending speech's lines, the ending and staff roll floats). Rerun with NETSOAK_JUNK=1:
  all game 1 and Race 2 flows, 0 unsound after stepping, 0 unsound host worlds. Wire 80.

Not reached: Dogfight's camera 4 live feed (the flyover in the fourth quarter, see backlog.md), Billiards 2's lag
shot and replay apes, Golf 2's nine holes alone and match play.

## Batch 20 (party21, 2026-12-09)

- Billiards 2's lag (bil_setup_lag, bil_lag, bil_update states 10-12; src/world/billiards_lag.cpp): taking turns,
  every rule but Japan nine-ball, before the first rack and each ladder round. Each side's first player gets a gauge
  (left at 8, right at 324, swinging after 30 steps); the computer aims at 0.7 off by its level (fn_6_2E8B0). Both
  let go: a little noise, the lag's power curve, a dry run to a stop places the camera (close at the head end, or
  high behind it when they lie more than 2.5 apart), 35 steps of strokes, the roll, then 180 steps of result: the
  ball nearer the head cushion breaks, within 0.125 it is a tie and they lag again. Its sounds: 0x38A on A, the
  comments by power, the jingle 0x154/0x155 and the winner's 0x12D, 0x1D1 on a tie. The lag's apes: one per player
  on balls 0 and 1 facing down the table, their strokes by power (ball 1 by its own steps), the winner cheering
  through the result (0x80000). party21/lag_sheet.png (gauges, roll, result, 1P BREAK SHOT), lag_check.png,
  lag_crops.png (both apes in their balls at the result).
- Billiards 2's replay of the shot that won the rack (mini_billiards_5.c): the original's ring of 4800 records is
  the balls as the shot left the cue, run again (World::billiards.shot_start; the same table, so the same shot).
  Three views: the whole kept shot, its last 160 steps from the foot end (44.48, 12.5, 0), its last 100 from inside
  the pocket nearest the key ball, holding 30 at the end; A skips to the end; then the rack's POCKET. The shooter's
  ape rolls curled (common 6, the 0x800000 records). party21/replay_sheet.png (computer against computer, the 9 in
  on the eleventh shot: the live end, the three views, POCKET).
- The shooter's cheer in state 21 (0x80000): checked. While the winning shot rolls the cue ball's ape asks common
  state 7 sub 10; no character has that sub, so it falls back to 7/2 as the original's ape_ask does (party21/
  cheer_log.txt: cheer 1, asked 7/2; cheer_crops.png). So the original shows the same motion.
- Dogfight's camera 4: the live feed in the fourth quarter with three views in quarters (dogfight_camera_flyover,
  dogfight_fly_point, its five dogfightFlyPath shots, a random plane every 8-11 s, the look then the eye blended over
  1.5 s, not to a plane out of Survival). Each machine's own (src/view/dogfight_view.cpp), drawn under the LIVE logo.
  party21/fly_sheet.png (25 s: the red plane, a cut to the blue one, then the green).
- Wire 81 (the lag and replay phases, the replay's balls in World::billiards, world_is_sound covers their counts).

Not reached: Dogfight layout 4's list box (one player) and the radar's 0.75 width on a wide TV, Bowling 2's
Challenge records table, Golf 2's nine holes alone (over par, EVEN PAR).

## Batch 21 (party22, 2026-12-09)

Pictures in the session scratch, party22/.
- Billiards 2's lag HUD (bil_draw_hud state 9): each gauge as the original's, from bmp_bil: the box 0x806 at x, 19
  (x 8 and 324), the frame and gauge at x + 76, 43 and x + 82, 49, a banana a fifteenth at x + 92 + 14n, 54,
  NORMAL and SHOT cut from 0x807 at x + 179 and x + 258 in 240, 228, 124, the player cut from 0x80F at x + 76, 23
  (left side red, right blue, COM blue; 5P-8P, which the sheet hasn't, in words). Nothing else in states 9-12: the
  score box and ball frame are off as the original's; the lag's result says nP BREAK SHOT or DRAW in font 9 at
  320, 416 (384 in Japan nine-ball and rotation) in 64, 223, 255, as the break's placing does. The box holds the
  cue ball's picture where the original turns the 3D ball with its ape (not ported). lag_sheet.png, lag_gauges.png.
- The camera while the gauges swing: the orbit straight down (bilViewPitch -0x4000, 94 away at fov 0x1000),
  without easing. Game 2's views straight down (the lag, the break's placing, the top view) are that framing now
  (32.4 at our 60 degrees); game 1's stay. lag_top.png.
- The computer ladder's intro before each match (fn_6_E764, state 8): the players' balls side by side mid-table
  (Japan nine-ball's four, two behind), the apes facing the eye, FIRST / SECOND / THIRD / FINAL MATCH in font 9 at
  320, 32 (0, 192, 255) and the rule in font 3 at 320, 400 (64, 255, 64), the match's call 0x16F/0x170/0x171/0x178
  (the final's twice), 120 steps or A, then the lag (Japan nine-ball: the break). The eye slides from 1.2 across to
  0 as the original's, nearer on the same line since our field of view is the player's. `--billiards-rule 4` is the
  ladder. intro_sheet.png.
- The replay (mini_billiards_5.c, bil_shot_end): the rack's last shot holds 60 steps, white out over 7 from step 50,
  the replay comes back in at once; white out over 7 from 20 steps after its end, the rack won comes back in at once.
  REPLAY blinks at 608, 32 (0, 255, 255); BREAK ACE (the break) or BREAK AND RUN-OUT (no turn changed, nothing left)
  pulse at 576, 448. Score box and ball frame off. The apes stand still once the pocket view holds (skelanim 0).
  Rotation's rule: every step is kept till the side goes past 60, then while the ball that took it there (the last
  one down that step, bil_2D, World::billiards.replay_key) has just gone down; the replay follows that ball.
  After the replay the balls stay as the replay left them, the cue ball where it stopped, and the key ball (rotation:
  the 15) flies up at 0.4 and is gone at the top (fn_6_B498); the camera from behind the cue ball on the line from
  the key ball (the original's 24.87 behind at a fitted field of view; ours 9 behind at the player's), the HUD the
  key ball's picture and POCKET in yellow at 212/284, 384, no ball frame. replay_sheet.png (nine-ball: the shot's
  end, the fades, the three views, the 9 flying), rackwon_sheet.png, rotation_sheet.png (7-54 to 7-78, the replay
  on the ball that went past 60, then the 15 up), skip_sheet.png (A in view 0: straight to the pocket view's hold,
  the fade, the rack won).
- Found on the way: the computer's reach for its power was rolled once a shot; bil_cpu_pad rolls it each frame. A
  small roll could miss the gauge's steps for good, and the computer never shot (rotation stood in its power for
  50000 steps). Both games roll it each step now.
- Bowling 2's Challenge alone: rankData's fourth bowling table (bowl_results' type 19), by the patterns cleared.
  The original shows the table on its name-entry board, which we don't have; not seen in a capture (the
  prize-giving didn't reach the records in 3000 frames).
- Wire 82 (PoolPhase::ladder_intro, replay_key in place of a pad byte, replay_view's waiting and done).

Not reached: Golf 2 alone over 9 holes (EVEN PAR); the radar's 0.75 width. Dogfight layout 4's list box is in (polish15).

# g2polish5: Bowling 2's Strike and replays, Practice's reached floors (2026-12-08)

- Bowling 2's Strike (`--bowling-rule 2`, the Play option): twenty frames of one ball on a full rack, scored as
  bowl_score_strike, its own card (1-4, the total), the pinsetter's clearing run each ball. Alone, its result
  goes in the third of rankData's bowling tables (records.cpp), as the Normal and 9 pins ones do in theirs. Seen:
  g2polish5b/strike_sheet.png (aim, roll, pins, the replay from the throw, the next ball), strikeb_sheet.png
  (the result's standing pins, frame 2 on a full rack), full.png run's records.txt (140 in the Strike table).
- Game 2's replays (bowl_start_replay, bowl_replay): each roll that reached the pins again from the throw from
  high over the side, B rides on the ball (ride_sheet.png, first row), A skips after a second; a fall gets the
  gutter view and FALL OUT, and no replay (gut2_sheet.png). Game 2's roll and replay run out at 1020 steps.
- The prize-giving and its fireworks after a Strike game: prize_sheet.png (RANK IN, the podium, fireworks).
- Practice offers the floors reached (World::reached; each machine keeps it in records.txt as `reached` lines,
  older files load with none). The leader's goes to the world by CommandKind::reached; the world's goes into
  every machine's records. Seen: practice_menu.png (Beginner reached 5: floors 1-5), practice_menu_none.png
  (nothing kept: floor 1 only), net_client_650.png (a client with no records joined on 127.0.0.1 shows the
  leader's five; its records.txt then held the leader's places).
- Practice's score and bananas back to 0 each try, game 1's BEST SCORE under the falls: prac_sheet1.png,
  prac_sheet2.png (the second try at SCORE 0, 000/100, BEST SCORE 11860).

# Play-through QA, 2026-12-09 (partyqa1): Race 2, Fight 2, Target 2, Billiards 2, Bowling 2, Golf 2

Each game started from its rules page (`--page NAME-rules --game 2`), played by a script (stick sweeps and A taps)
for 12000-15000 steps with `--fps 60 --movie` sheets every 60 frames and `OPENMKB_AUDIO_LOG`, then compared with
the SMB2 decomp's mini_* calls. The script player is poor: it never won a race, rarely hit hard, never finished a
bowling game or a golf round. What wasn't reached is said per game.

Every game, music: the originals never stop a party game's song for a jingle. They take it down
(g_fade_track_volume(0, 8): every song to 1 over 60 steps; game 1 u_play_music(0, 8) or (0, 10)) and bring it back
((100, 8)), so it goes on where it was. Ours stopped it and started it from the top in Race, Fight and Golf 2, and
had no dip at all in Billiards 2 and Bowling. All now use audio_music_duck.

## Monkey Race 2
- Checked: rules page (sel_race), intro, three races to TIME OVER, the win stage's line-up with hyosho, back to the
  rules page; the song per course (race, race_advan, race_expert from course->unk6), the new-item icon table
  (race2_draw_new_item: as the original's).
- Fixed: the finish jingle dipped the song by stopping it; it now goes down and comes back (game 1 at once, game 2
  over 60 steps: race2_ball_finish, race2JingleTimer).
- Not reached: a finish by the script player (it timed out every race), so the dip was read in code, not heard.

## Monkey Fight 2
- Checked: rules page, four rounds (ROUND n, countdown, play, COM WINS on the winner's close-up, next ring); songs
  fight_view, fight; marker models (common.gma 1, 3, 5, 7, 9 as markerModels), glove item models (gloveItemModels).
- Fixed: the leaders' crown was game 1's m_fight.gma 78; game 2's is m_fight2.gma 0x58 (fight_markers_init).
  The round's end took the song out over 2 s; it now goes down over 60 steps (fight_round_end_init).
- Not reached: the match's end (Wins 3; nobody got three in four rounds), so the results and prize-giving weren't
  seen. Open question: our results phase asks for fight_win (27) before the prize-giving; the original's
  fight_results_init goes straight to the commend stage (hyosho), so that song may be wrong.

## Monkey Target 2
- Checked: rules page, six rounds (ROUND n / FINAL ROUND, READY, GO, ramp, flight, landings for 1 pt, misses),
  the 6 ROUND FLIGHT panel, back to the rules page alone with a low score (the original's pilot2 ranking path:
  no prize-giving when the score doesn't rank).
- Fixed: a jingle took the song to 0 over 0.13 s and back the same; game 2 takes it to 30 at once
  (g_maybe_smth_with_music(60, 30)) and back over 60 steps (pilot2_music_back, pilot2_ready, pilot2_next_round).
- Seen, not judged: the camera inside the start gate's tube when the ball rolls back up the ramp (frame ~6480).
  Fall out with two views dips to 50 in the original; ours always 30.

## Monkey Bowling 2
- Checked: rules page (Ten frames), START, aim, spin, power, the roll, the pins' camera, REPLAY, 3 PINS / MISS
  banners, the card; twelve rolls.
- Fixed: the fanfare played at the result at once with the song going on under it. The original plays its two
  sides 30 steps later, takes the song down for the fanfare's length (330 / 300 / 510 strike, 240 spare, 210
  pins, 180 miss, 300 cleared) and brings it back then or at the next roll (bowl_play_fanfare,
  bowl_update_fanfare, bowl_end_fanfare). Game 1 the same.
- Not reached: the tenth frame, results and prize-giving.

## Monkey Golf 2
- Checked: rules page, flyover (golf_view), hole 1 to GIVE UP at 9, the score card, hole 2's flyover.
- Fixed: holing out and out of bounds stopped the song and started it again from the top; it now goes on, held
  down (to 1 over 60 at the hole's end, to 0 at once at OB's jingle, back over 60 when the ball is dropped), and
  the score card has it at half (golf state 0x800). Game 1 unchanged.
- Confirmed: the GOLF_0x_KI / GOLF_HANA trees and flowers drawn as m_golf.gma 0x28 / 0x26 are behind the debug
  window's zint (changeParamIntZ) in mini_golf_4.c, not normal play.
- FOUND, NOT FIXED: on hole 2 the second shot rolled for over 9000 steps (5220 to the session's end at 15000)
  without stopping, creeping about 0.1 yd a second (golf2/sheet_2 in the scratch captures). Game 2's
  golf_ball_moving stops a ball only after 60 steps at 0.005 or less (no game 1 flat-ground cut); ours goes
  through stop_golf_ball, game 1's port. Not worked out which speed ours keeps; it needs a look at game 2's
  roll on slopes. A player would be stuck.

## Monkey Billiards 2
- Checked in code against mini_billiards.c: ballGmaModels (as ours), the song's dips.
- Fixed: a foul played only 0x17B, and at the bad first hit. Now at the shot's end: the miss call (0x179, no ball
  hit and the cue ball on the table), the shooter's groan (0x1C) and the foul jingle (0x150/0x151), then 0x17B as
  the turn passes (bil_update, bil_foul). A won rack had no jingle: bill_win (0x156/0x157) or, when the computer
  won it, bill_lose (0x152/0x153) (bil_shot_end). The song goes down under the lag-won, foul and rack-won jingles
  and comes back at the break, the turn or the next rack.
- Not seen: the long session's sheets weren't looked at (it ran last); the replay case plays the jingle when the
  rack is decided after the replay, the original before it.

# Play-through QA, 2026-12-09 (partyqa2): Golf 2's stuck ball, Fight 2's results, SMB2's other six

Same method as partyqa1 (rules page, scripted session, `--fps 60 --movie` sheets, `OPENMKB_AUDIO_LOG`), with the
script player now setting each game's shortest rules on its rules page first (Wins 1, Laps 1, Time 1 minute,
Innings 1, Games 1 and Sets 1), so matches end. Scripts and sheets: the scratchpad's partyqa2 folder.

## Monkey Golf 2
- Fixed: the creeping ball. Game 2's golf_ball_kinematics cuts a slow ball on flat ground by sin 10 deg of its
  own gravity (0.01088888, set in golf_ball_func); ours used game 1's 0.0098. On hole 2's 11 degree rough that
  left a steady 0.0076 a step, above the 0.005 that lets a ball rest, so the turn never ended. Now 0.0032 and it
  rests; the same session reaches hole 3. Game 1 unchanged.

## Monkey Fight 2
- Settled and fixed: game 2 has no results board. fight_next_round sends a finished match to
  fight_results_init, which is the commend stage (mini_commend_init, hyosho); nothing in game 2's fight plays
  FIGHT_WIN. Ours showed game 1's board with fight_win and the result voice first. Seen with Wins 1: COM WINS,
  then the podiums with hyosho, then the rules page.

## Monkey Boat
- Checked: rules page (Laps 1), intro, the race (one lap, 8th), GOAL!!, RESULT board, prize-giving (YOU LOSE),
  rules page.
- Fixed: the goal jingle (boat_win / boat_retire) replaced the course's song, which then started from the top.
  The original holds the song at 1 under the jingle and brings it back after 5.5 s / 3 s (fn_14_BA58,
  boatMusicTimer). New audio_music_over: a jingle crosses over at once, the song goes on under it at a level.
- Not heard after the fix: the session ran on the binary from before it.
- Not reached: a win.

## Monkey Shot
- Checked: rules page, intro (JUNGLE WARS), READY, GO!, shooting, GAME OVER, the stage result board,
  prize-giving, rules page, twice.
- Fixed: the boss played the course's song; the original's sh_state_boss plays shot_boss (0x53). The stop
  watch's five seconds have the first course's song at half (shooting_target.c, only track 0x4E as the original
  names it). Confirmed right: sh_state_result starts the course's song again after the lose jingle.
- Not reached: a cleared course and the boss (the script player loses its lives at about 40 s).

## Monkey Dogfight
- Fixed in code: the win and lose jingles replaced the song; the original keeps it going at 30 under them
  (dogfight_pick_winners: g_maybe_smth_with_music(0x51, 30)).
- Not checked by eye: the session was still running when this was written.

## Monkey Soccer
- Fixed in code: a goal's futsal_goal replaced the song, which then started from the top. The original holds it
  at 1 (g_fade_track_volume(0, 8)) and brings it back over 60 steps (futsal_perform). Ours takes it down at once,
  not over 60 steps, and back when the replay ends rather than when the jingle ends.
- Not checked by eye: session not finished.

## Monkey Baseball, Monkey Tennis
- Read in code only: baseball's song dips (bb_stream_fade) were already ported; tennis's court songs match
  tn_seq's streams 7, 1 and 5 by court. Tennis's opening stream (tns_op) belongs to its own menu, which ours
  replaces with the party menu's song.
- Not checked by eye: sessions queued behind the others.

## SMB1's six
- See partyqa3 below.

# Play-through QA, 2026-12-09 (partyqa3): SMB1's six, Bowling's reports

Same method (rules page, partyqa2's scripts with the shortest rules, `--fps 60 --movie` sheets every 60 frames,
`OPENMKB_AUDIO_LOG`, which now logs every sound started). Scripts, sheets and logs: the scratchpad's partyqa3.
Budget ran out before every game was looked at; what wasn't is said.

## Monkey Bowling (both games), the owner's reports
- Two players on one machine (script "player 2" = the second seat), all at once and taking turns, game 1 and 2,
  with throw logging: each seat's stick moves its own ball in the position phase (seat 1 to +0.53, seat 2 to -0.53
  and -2.21 at the edge), A places it, and power sets the speed: power 0 starts at 0.22 (game 2: 0.25), power 1 at
  0.40 (0.44), and the fast ball stays faster down the lane (0.34 vs 0.19 at z -90). Not reproduced: the position
  phase not taking input, throws all one speed.
- Possible causes not ruled out: the D-pad (ours gives it only to menus; the position phase reads the stick only,
  as the original's bowl_position), or online play (not tried).
- Fixed: with two seats on a machine only the first seat's bowler was heard (take, ready, tick/tock, pins,
  fanfare, the roll and gauge loops); every seat's own now plays (one roll and gauge loop a seat). Race had the
  same; fixed there too (own sounds, nearest player's distance, the finish dip for any seat).
- Idle auto-roll: the original has no clock on the position phase (bowlTimer 10000, never checked); aim and power
  are 10 s with a countdown at 5, as ours. Ours rolled for a bowler after 20 s + 5 s idle even when alone. Now the
  turn clock only runs when someone else plays (Bowling, Golf, Target, Billiards); alone they wait as the originals.
- Music: bwl_int then bwl_lp, the fanfare dips heard in the log. Results song was game 1's "result" (62); the
  original's results are the prize-giving (mini_commend_init plays hyo, 64). Changed for Bowling, Fight, Target and
  Billiards game 1.

## Monkey Race
- Checked: rules page (Laps 1), flyover, READY 3 2 1 GO, the race, GOAL!!, 8TH, the result board, rules page, three
  races; music race (44), the finish dip at once and back (u_play_music(0, 10)) for the last-place 180 steps.
- Fixed: out of time, a player still racing heard nothing; the original plays race_lose (0x164/0x165) with the song
  down 150 steps (race_ball_unplaced_init; game 2 the same).
- Fixed: "Personal best" (replays.cpp) came up over the result board's 6th row, sat on the rules page's bottom
  plank and ran into the next flyover. It now waits out party games and shows in the menus' top strip.
- Not reached: a win, a grand prix, game 1's prize-giving (game 1 race still shows results over its podium).

## Monkey Fight
- Checked: rules page (Wins 1, 30 s), ROUND, 3 2 1 FIGHT, play, COM WINS close-up, RESULT board, rules page, twice;
  songs omk (48) then fight (46), the round-end dip over 60 steps.
- FOUND, NOT FIXED: game 1's match end is the prize-giving with the RESULT board over it (fight_results_init:
  mini_commend_init + fight_hud_show_results). Ours shows the board alone over the ring and goes to the menu.
  Its song is now hyo; the podiums are missing.

## Monkey Target
- Checked in the log: tget_int to tget_lp, jingle dips. Fixed: game 1's dips went down and back over 8 steps; the
  original's u_play_music(0, 8)/(100, 8) take 60. Sheets not looked at.

## Monkey Billiards, Golf
- Not reached: the sessions were stopped for budget. In code only: results song changed to hyo (Billiards).

## All four of game 1's Fight, Bowling, Billiards, Golf
- FOUND, NOT FIXED: start_party_commend returns false for game 1, so none of them has the original's prize-giving
  (all call mini_commend_init in the SMB1 decomp). A port of game 1's podium per game is the next job.
- Other seats' sounds in Target, Golf and Billiards still follow the first seat's player only.

# Game 1's prize-giving, other seats' sounds (podium1, 2026-12-09)

## The prize-giving (game 1's mini_commend.c)
In: world/commend_games.cpp (game_one_commend), race.cpp (Race 1), view/commend1_view.cpp, audio/commend_sounds.cpp.
All six game 1 party games call mini_commend_init in the SMB1 decomp, and now all six end in it. The setup is game 2's
(the two games' mini_commend_init, pick_message, podium spots and camera_func_71 are the same code); Commend's
commend_game_one flag picks game 1's own: init/commend.gma of game 1 (floor 8, step 3, podiums 0 1 2 9 10, the
two-player winner's 11, trophy 7, game 1's letterModelIds, plain letters, not game 2's glass), game 1's monkeys in
the ceremony motions (the decomp's motion group 10: our MotionGroup::commend, at 0x400 in each monkey's table, by
rank), the trophy in AiAi's and MeeMee's left hand, GonGon's right, at Baby's feet, the shadows (common 78), the
arrows (common 84-87, 88 tinted for a computer), confetti from common 0x29-0x2D, the voices 0x1B/0x58/0x59/0x1C at
each motion's frame as the camera looks, the fanfare and words from game 1's bank, and hyo (64). A never skips
game 1's visits (its camera_func_71 has no skip).
- Fight 1: straight after the match, on the jungle's (-3.75, 0.15, -0.5) turned 0x4000, space's (4.25, 0.15, 0.5)
  turned 0xC000, the ice ring's turned from bg_ice's light (-0x4000) then (0, 1.2, -1); A once the visits are over,
  white over 60.
- Race 1: each course's commendPos/commendAngle; 30 black in; A after the visits, 0xD1 (not in time attack), white.
- Bowling 1: (0.5, 0.809, 5) after a half turn, no confetti, A after 480 (bowlTimer < 0x2530), white.
- Billiards 1: (0, 1, 0), 4 white in, A after 600 and 0xD1, white out; the ladder won: four computers and the
  player's own podium (mini_commend_init_extra_ape), 1P WINS, less confetti.
- Golf 1: at the stage's middle (no set_mtx), straight after the last card, A and 0xD1, white.
- Target 1: (0, 147.5, 394.5) turned 0x8000, A after 60.
- Netsoak: "Monkey Race/Fight/Target/Billiards/Bowling/Golf 1 prize-giving" and "idle leader: Monkey Fight 1".
- Captures (--fps 60 --movie, a sheet a 45 or 90 frames, OPENMKB_AUDIO_LOG): the scratchpad's podium1/
  {fight1,bowl1,pool1,golf1,target1,race1}/sheet_0.png and audio.log.

Not done or faked:
- Fight 1's KO points over each podium (fight_hud_show_results draws a counter at each player's podium on screen);
  ours shows no board. Our RESULT board over the podiums was tried and covers the message, so it stays off.
- Race 1's result board is over the podiums as race_hud_results is; not compared for overlap with 8 racers.
- Game 1 keeps no records: a lone player in Bowling, Golf, Target or time attack is always RANK IN (place 1); the
  original asks its records and shows the ranking when out of them.
- Bowling 1's fireworks (bowl_fireworks_launch) and its own results camera beyond game 2's; Billiards 1's ladder
  win camera (0x41/0x42) and its message going blank; the stage lights each game adds; the letters' turning
  normal matrix (a shine); the mirrored motion for rank 2 in the first half (ape flag 4).
- Golf 1 at the middle of the last hole's stage stands against the hole's slope in the capture; where the original's
  golf results scene stands was not checked.
- More than four players in game 1 use game 2's eight-podium layout (game 1 has only four).

## Other seats' sounds
Target, Golf and Billiards (both games) took one seat's player. Now each seat's watched player counts as own (the
full-volume shots, landings, holed calls); Target's other fliers are heard from the nearest watched flier, each
watched flier's landing jingle plays, and the wings/stall/waves loops run while any watched flier has them; the
gauge hum follows the first watched golfer or shooter powering up. Checked only by building; no two-seat capture.

## Play-through QA of game 1's Billiards, Golf and Target
Not reached: the budget went to the prize-giving. Only their endings were captured (--end-at, the sheets above);
rules pages, play, HUD and music in play were not looked at this batch.

# Play-through QA, 2026-12-09 (partyqa5): game 1's Golf and Target, Fight 1's points, podium1's notes

Method: `--host-bot 0` now plays Golf, Target and Billiards for player 1 (src/input/party_bot.cpp, captures only): golf
tries every gauge step and yaw near the aim on copies of the World (lifts and greens moving) and swings the nearest the
cup; billiards takes the computer's own plan at its best level and turns the aim with the stick as a player does;
Target opens the wings as it falls, steers for the middle and shuts them when a world run on says the drop scores its
most. The script's presses only reach the cards and results. Sheets (`--fps 60 --movie`, every 60/90 frames) and
OPENMKB_AUDIO_LOG in the scratchpad's partyqa5/{golf1,target1}.

## Monkey Golf 1 (Front 9, one player): the whole game
- Checked: rules page (Holes Front 9), each hole's fly-over (omk2) and glf in play, START, the gauge, HOLE IN ONE /
  BIRDIE, out of bounds, the card after every hole (STROKEPLAY 1ROUND 9 HOLES), nine holes (22 strokes, hole 5 given
  up at 10), the results, the prize-giving (CONGRATULATIONS! RANK IN, hyo), back to the rules page with the
  Personal best line.
- Fixed: the song. The original turns glf down over 8 steps at the holing and at out of bounds' jingle
  (u_play_music(0, 8)), keeps it silent on the card and brings it back at the next turn (u_play_music(100, 8)); ours
  stopped it with a 1 s fade, and restarted glf for one step before each card.
- Fixed: the prize-giving stood on the last hole's slope. golf_load_results loads hole 18's stage and golf_draw draws
  only its background, the podiums and the effects in GOLF_STATE_FINAL_RESULTS; ours now does the same.
- Not compared: the HUD's sizes and places against golf_draw_* one by one; two golfers taking turns.

## Monkey Target 1 (5 rounds, one player)
- Checked: rules page (Rounds 5), ROUND 1, the roulette and PRESS, READY, the ramp, the flight, FALL OUT into the sea;
  tget_int then tget_lp, the landing dips (0 over 1 s, back over 1 s).
- Not finished: the bot stops the roulette now, but it still can't land. With the stick only turning, it dives
  from the ramp, speeds up to about 98 mph and goes into the sea before the island is near (both runs, rounds 1-3,
  FALL OUT each time). It needs to pull up (stick back) to hold its height; not done. The landing, the points
  count, the results and Target 1's prize-giving were not reached in play (podium1 saw only the end via --end-at).

## Fight 1's prize-giving: KO points over the podiums
- Ported fight_hud_show_results: over each fighter's podium (mini_commend_get_player_podium_pos, z - 0.25, on
  screen), the KO points of every round (Fighter::total, new; World change) roll up from 0 once the podium has been
  on screen, with the bar of rounds needed and a banana popping in for each won, one each 16 steps
  (fight_hud_result_score_main/_win_bar_main). The in-game panel also lacked its KO label (bitmap 0x907); added.
- Not captured this batch (budget): it builds; look at it in the next Fight 1 capture.

## podium1's notes
- Golf 1's prize-giving against the slope: fixed (above).
- Bowling 1's fireworks: game 1's bowl_fireworks_* is the same code as game 2's; now on in Bowling 1 too, drawn with
  game 1's common model 0x1B and its sounds 0xAB/0xAC from game 1's bank. Not captured.
- The mirrored motion for rank 2: found, not done. mini_commend_ape_thread sets the motion's flag 4 for a podium in
  the first half with pose 2 (or MeeMee with pose 3); u_update_skel_anim then plays the motion x-flipped
  (u_interpolate_joint_motion with the skeleton's joint-swap tables lbl_80114DD0/DE0, x negated). Our game 1
  monkeys have no flipped motion; it needs those tables and the flip in the motion code.
- Race 1's result board with 8 racers: not reached.

## Not reached
- Billiards 1's play-through (the bot is built, never run on it); Target 1 to the results.
- Two seats' sounds in Target, Golf and Billiards: no two-seat capture was made.
