# Rumble

Every place the two originals shake a pad, and how we do it. Ours: `src/view/rumble.cpp` (what asks), the pads in
`src/input/devices.cpp` (`input_rumble`).

## How the originals do it

`vibration.c` (both games, the same code). A caller asks `vibration_control(pad, state, frames)`:

- state 1 and 2 start the motor for `frames` (state 1 stops it hard, 2 lets it spin down); 3 and 4 stop it now.
- In one frame the longest state 1 ask wins; a state 2 ask only replaces a state 2 ask if it is longer. Asks over
  180 frames, for a pad with rumble off in the options, or in the attract demo (`MD_ADV`) are dropped.
- Once a frame, `ev_vibration_main` starts the motor and sets the pad's timer to the ask (a newer, shorter ask cuts
  an older one short), counts it down and stops the motor when it reaches 1: an ask of N frames runs N - 2 frames.
- A GameCube pad has one motor, on or off. Ours drives SDL's two (`SDL_RumbleGamepad`): low 0xC000, high 0x6000,
  for (N - 2) / 60 s. Stops send zeros.

Only the players at this machine shake; the originals skip computer players, and ours never has a pad for one.

## The calls

Frames are the original's; `F` is 60. "Ours" says what we read: a cue (`World::cues`, played once like sounds), or
state compared with the step before.

### Main game (both)

| Where | When | Frames | Ours |
|---|---|---|---|
| ball.c `ball_func` (1 and 2) | the ball hits anything with `hardestColiSpeed < -0.11` | `(0.2 - speed) * 60` (about 19 to 30) | `Ball::hit_speed` each step, ball in play |
| ball.c (2) | the same in Monkey Golf 2 | 30 | the same, flat |
| ball.c (2) | the same in Monkey Target 2 | none here (Target's own below) | |
| stobj.c bumper (1 and 2) | a bumper hits the ball | 30 | `CueKind::bumper` |

No rumble at the goal, a fall, time over, the last seconds or in any menu, Story scene, name entry or ending in
either game: `vibration_control` has no caller there.

### Staff rolls

| Where | When | Frames | Ours |
|---|---|---|---|
| credits.c (1) | the ball hits a letter (two places: a bounce and a breaking letter, both with sound 0x17) | 30 | sound cue 0x17 on the staff roll |
| staff_roll.c `fn_2_189B0` (2) | the ball hits a letter | 5 | `Roll2Player::letter_hits` grows |

### Party games

| Game | Where | When | Frames | Ours |
|---|---|---|---|---|
| Race 1 | mini_race_2.c | two racers bump (sound 0x17): both | 10 each | sound cues 0x17 and 0x18 (first, second) |
| Race 1 | mini_race_2.c `race_start_hit` | an item hits a racer (sound 0x281C) | 30 | sound cue 0x1C at volume 5 |
| Race 1 | ball.c | hard hits, as the main game | formula | `Ball::hit_speed` |
| Race 2 | mini_race_2.c | an item hits (not kind 8) | 0.5F = 30 | sound cue 0x1C at volume 5 |
| Race 2 | mini_race_2.c | two racers bump: both | 0.3F = 18 each | sound cues 0x17 and 0x18 |
| Race 2 | ball.c | hard hits | formula | `Ball::hit_speed` |
| Fight 1, 2 | mini_fight_stobj.c, mini_fight.c | a glove hits a ball: the puncher, the one hit | `60(0.2 + 0.5f)`, `60(0.2 + f)`, f = how hard - 0.02 | `FightCue::hit` (how hard above it); the one hit is the ball nearest the cue |
| Fight 1, 2 | mini_fight_2.c | a glove hits a box or wall | `60(0.2 + 0.5f)` | `FightCue::thump`: no strength in the cue, f taken as 0.05 (15 frames) |
| Fight 1, 2 | ball.c | hard hits | formula | `Ball::hit_speed` |
| Target 1 | mini_pilot.c | take-off (sound 0xF0) | 10 | `TargetCue::open` |
| Target 1 | mini_pilot.c | into the sea or out (0xF5, 0xF6) | 20 | `TargetCue::splash` |
| Target 1 | mini_pilot.c `pilot_ball_fall` | the wings are folded (0xF1) | 10 | `TargetCue::shut` |
| Target 1 | item_pilot.c | a bomb or a spike (items 3 and 4) | 28 | `TargetCue::bomb`, `TargetCue::spike` |
| Target 1 | ball.c | hard hits, landing | formula | `Ball::hit_speed` |
| Target 2 | mini_pilot.c (2) | take-off, the sea, wings folded | 10, 20, 10 | as Target 1 |
| Target 2 | item_pilot.c (2) | bomb, spike | 28 | as Target 1 |
| Target 2 | mini_pilot.c `pilot2_fn_7B70` | a hard landing | formula | `Ball::hit_speed` |
| Target 2 | mini_pilot.c | two balls bump: both | 10 each | `TargetCue::bump`; the other is the ball nearest it |
| Target 2 | mini_pilot_obj.c `pilot2_object_hit` | another player's thrown thing hits | 20 | none: nothing in the retail game spawns one (the spawner was cut) |
| Billiards 1, 2 | mini_billiards.c | the cue ball is about to meet the right ball first (looked ahead 3 to 9 physics steps) | 10 | the shot's first `BilliardsCue::ball_hit` with `first_hit == target` (a few steps late) |
| Billiards 1, 2 | mini_billiards.c | the cue ball hits a cushion; in the lag, each player's own ball | 7 | `BilliardsCue::cushion` (ours doesn't say which ball: any ball's cushion shakes) |
| Bowling 1, 2 | mini_bowling_2.c | the ball lands hard on the lane | `min(25t, 25)`, from 2 | `BowlingCue::land`, t = value / 99 |
| Bowling 1, 2 | mini_bowling_5.c | the ball knocks a pin | `clamp(15 vol, 2, 15)` | `BowlingCue::ball_pin`, vol = value / 100 |
| Golf 1, 2 | mini_golf.c | the ball comes within 0.8 of the cup | 30 | `GolfCue::at_cup` |
| Golf 1, 2 | mini_golf.c | holed: the motor stops | stop | `GolfCue::holed` |
| Golf 1 | ball.c | hard hits | formula | `Ball::hit_speed` |
| Golf 2 | mini_golf_6.c | the club meets the ball: power under 1/3, 2/3, above | 0.2F, 0.3F, 0.4F = 12, 18, 24 | `GolfCue::hit`, `Golfer::power` |
| Golf 2 | mini_golf_3.c | the ball bounces on the tee in the turn's intro | 30 | view/rumble.cpp golf_tee_bounce: a ball falling straight down before the swing that lands hard enough for 0.45 of it back up to pass 0.1 (ours lands softer than the original bounces); seen at tick 472 of `--golf2 1` with the hard hits left out |
| Golf 2 | ball.c | hard hits | 30 | `Ball::hit_speed` |
| Boat | boat_item.c | a torpedo or the whale hits | 0.3F = 18 | `boat_cue_hit`, `boat_cue_whale` |
| Boat | boat_coli.c | two boats bump: both | 18 each | `boat_cue_bump`; the other is the boat nearest it |
| Boat | boat_coli.c | a wall, `hardestColiSpeed < -0.06` | 18 | `Ball::hit_speed` |
| Boat | boat_obst.c | a boat comes into another's vortex (state 2) | 18 | each step: inside 5.5 of a live whirl not its own, not the step before |
| Dogfight | dogfight.c | a plane falls into the sea (0x2C6) | 20 | `DogfightCue::splash` |
| Dogfight | dogfight_missile.c | hit by a missile, a bullet | 30, 10 | `DogfightCue::blast` (in a plane), `DogfightCue::hit` |
| Dogfight | dogfight.c | two planes bump: both | 10 each | `DogfightCue::bump` (dogfight_ball_collisions: a bounce that changed their speeds by more than 0.001), the other in its value |
| Dogfight | item_dogfight.c | items 3 and 4 (bomb, spike) | 28 | none: Dogfight has no such items |
| Shot | shooting_gun.c | a shot fired, by A or else | 0.1F = 6, 0.15F = 9 | `shot_cue_fire` (taken as A: 6) |
| Shot | shooting_gun.c | a bullet hits the player | 0.4F = 24 | `shot_cue_hurt` |
| Soccer | mini_futsal.c `futsal_rumble` | a man of a human team reaches the ball to dribble or kick | 7 | `SoccerCue::touch`, `flick`, `pass`, `shot` |
| Tennis | tn_ball.c | a human player hits (state 2 for a plain shot) | 8 | `TennisCue::hit`, the player whose shot it is |
| Baseball | | none | | |

## Checked

Headless runs never open a pad. `OPENMKB_RUMBLE_LOG=FILE` writes each ask to the file instead
(`tick, player, seat, frames, strength, ms`). Scripted captures (2026-12-09):

- Game 1 Beginner 1 and Advanced 1, rolling forward to the goal: the ball's landing as it drops in (26 frames),
  hard landings down the slope (19 to 22); nothing at the goal.
- Monkey Race 1: a bump with a racer, 10; wall hits by the formula.
- Game 1 staff roll: each letter hit 30. (The roll sets the ball's hit to -1 on a letter for its sound, so a
  course's hard hits count only while its stage is on.)
- Game 2 staff roll: each letter hit 5.
- Monkey Shot: each shot fired 6, each bullet that hits the player 24.
- Monkey Target 1: the ramp landing, take-off 10.
- Monkey Boat: bumps with the computer's boats and the banks, 18 each.
