# Features

What the game has when it's done. Owner's decisions from 2026-12-08; lines marked (default) are ours to change and
the owner hasn't spoken on them.

The game is **online first**. A party of friends moves through it as one group: the courses, the story, the party
games. Playing alone is a party of one. The GameCube's assumption that everyone sits at one console is gone.

## The party

- Join by room code or from a server list. Built on MIMH's: room service, codes, list, joining a game already
  going, desync recovery, 1 to 4 players per machine, Linux, Mac and Windows together. (default) Up to 8 players.
- Big parties (owner, 2026-12-08: some players will want 64-player Monkey Ball): up to 64 in a party and
  on the courses (Rush, Original, Race on a stage). Each party game keeps its own cap (8, maybe 16 for Race and
  Fight); the rest watch or play in heats. Needs: World sized for 64, the wire's per-player masks wider, a relay on
  our server for big parties, and every list and name tag made for 64. After the current wave of agents lands.
  Netcode (owner, 2026-12-08): host-authoritative state sync for everything, no lockstep or rollback (docs/netcode.md).
  Big parties need snapshots that scale: per-player relevance and a relay on our server.
- On joining, pick and customise your monkey (monkey, ball colour, name to start with), then you're in.
- The party leader drives the menus. (default) They can hand the lead over.
- Anyone can change their monkey at any time, in their own view.
- Everyone supplies both discs, so every party can play everything. (default) US discs first.
- (default) Nothing pauses for a party; alone, it does.

## Playing the courses

All of these run on both games' courses.

- **Rush** (placeholder name; the owner expects it to be the most fun). Everyone is on the stage, retrying as often as they
  like. No clock until somebody reaches the goal; then 2 minutes start. Those who have made it respawn and keep playing.
  The stage ends when the 2 minutes are up or everyone has made it. A stage nobody can finish never ends by itself:
  the leader alone decides, with "Next stage" in their pause menu (alone, you're the leader). The others have "Vote to
  skip" there: it only nudges the leader, a little pop-up with a wiggle in a corner of every screen ("5P: next pls!!").
  No button skips; it's a menu thing.
  - A fall puts you back at the start at once. (default) The original's 60 seconds don't apply.
  - **High scores.** A leaderboard shows who leads the stage. A new high score gets a moment: a big announcement, the
    monkey animates into its place with its name and score, the others bump down. (default) The score is your best time
    on the stage, so playing on after the goal matters; places add up over the course.
  - (default) Stage motion is shared and keeps running; it loops in the originals, so late tries still work.
- **Campaign together.** Courses and Story as a party. Everyone has to reach the goal; a fallen ball drops back in while
  the clock runs.
  - No lives, continues or GAME OVER, alone either (owner, 2026-12-08: counting falls beats lives): a fall
    drops you back in at no cost, and falls are counted, per floor and for the course, on the HUD and in the results.
    A floor or course with a lot of falls gets the continue screen's sad monkey and song, as a joke. When time runs out the floor restarts. Clears and unlocks go to everyone who was there. The first ball through a warp goal decides the warp.
- **Race.** First through the goal wins the floor.
- **Alone**, as the originals: practice, normal, challenge, story.
- **All stages** (owner, 2026-12-09): the first page's Stages row lists every stage of both games by game, then course
  or Story world (Extras, Master, Master Extra, bonus floors and Story's own stages too), each with its best time
  here. A stage's page plays it alone as Practice (over and over) and lists its runs: this machine's ten best and the
  online board's, merged by time and marked Yours or Online; any of them can be watched. The online rows come in the
  background.

Everyone tilts for themselves: in the originals a tilt is only the direction that player's ball falls, so sharing a
stage needs no trick.

## Toys

Part of the party's game options, not of the settings: the leader can change them at any time, also mid-game. Alone, you
are the leader. (default) Each toy has three states: off, on for everyone, or players choose.

- **Bumping** balls.
- **Chained monkeys.**
- **Weapons** to troll friends with, the boxing glove first. The leader gives everyone the same, or lets people set
  their own loadout.
- **Multi ball**, alone or together. You drive many monkeys with one stick, as a triangle or a long train (chained;
  collisions perhaps off). Ranked by best score like everything else. Some stages can't be done this way, and that's fine.

We find out what's fun by playing, so nothing here is fixed.

## Invasions (a friend's idea, 2026-12-08)

Like the invasions in Dark Souls, and it should look just like them, for the meme.

- **Allow invasions** is a party option, on by default, alone too (alone is a party of one).
- **Invade** is on the first menu. It throws you into a random game of ours in progress, whatever it is: a course
  stage (Original or Rush) or any party game. A party sitting in the menus isn't picked. You arrive as a dark red
  phantom monkey: you fade in from red smoke, with a big centered banner ("NAME HAS INVADED") and a sting, and you
  leave the same way, dissolving.
- What the invader wants is to beat the hosts at whatever they're playing:
  - Courses: knock a host off the stage. Their balls always bump the hosts', whatever the bumping rule says, and they
    may carry the boxing glove.
  - Race, Fight, Target, Bowling, Golf: an extra player, in that game's rules. Beat the hosts' place, score or KOs.
- It ends with the stage, race, round or game. If the invader falls, gets knocked out, or loses, they're sent home:
  "INVADER DEFEATED" for the hosts, a "YOU DIED"-style card for the invader. If the invader beats them, the hosts get
  the card instead. One invader at a time.
- **Bot invaders** (owner, 2026-12-08: so it is still fun when nobody else is playing): Off / Rarely / Sometimes / Often,
  Sometimes by default, beside Allow invasions; about 1 course stage in 50 / 20 / 6, never the first stage after
  starting a course nor a bonus floor. A bot looks and sounds just like a real invader, with a made-up phantom name. A
  real invader takes a bot's place. It hunts the nearest host (one near a goal first), lines up and rams them toward the
  edge, backs off and goes again, and now and then overcommits and flies off itself.
- Under the hood it is an ordinary join with a role, so rollback and joining mid-game already carry it. It has to
  wait until strangers' data is checked safely (the room service lists games to strangers).

## Party games

- All of both games', online, played as they always were, and all of them take 8 players.
- **All at once or taking turns**, both, in every game where turns make sense (Target, Bowling, Golf). All at once is
  what a game starts with. The leader switches in the game's options, also in the middle of a game: whoever is going
  finishes, then everyone who hasn't gone this round goes by the new way. Scores stay.
- Whoever isn't going watches, their own area in the corner, friends' views in the corner too.
- Billiards and baseball keep their turns. Simultaneous billiards as an option.
- The six that both games have exist in both versions.

The originals stop at 4 players, at 2 in soccer, baseball, singles tennis and most billiards. How each gets to 8
(default, all of it):

| Game | With 8 |
|---|---|
| Race, Fight, Boat, Dogfight | 8 in the same match |
| Target | all fly in one sky and can knock balls on the target |
| Shot | one ride, 8 sights |
| Bowling | a lane each, all at once |
| Golf | all putt at once on the same hole |
| Soccer | 4 against 4; the pitch already has ten players, the computer takes the rest |
| Baseball | 4 against 4: take turns at bat; pitch, or run one of the four fielders |
| Tennis | doubles at 4; at 8, 4 against 4 on one court |
| Billiards | two teams taking turns; or simultaneous: everyone shoots on one table |

## The originals

- Game 1: Beginner, Advanced, Expert, Extra, Master, bonus floors; Race, Fight, Target, Billiards, Bowling, Golf.
- Game 2: Story with its cutscenes, Challenge, Extra, Master; those six again, plus Boat, Shot, Dogfight, Soccer,
  Baseball, Tennis.
- Replays, rankings, play points and unlocks, endings, the staff roll game.
- **Nothing locked** (owner, 2026-12-09). Practice offers every floor of the course and of what follows it (its Extra,
  Expert's Master) from the start; Main game has game 1's Master beside its other three (game 1's plate with its own
  Master label: the disc has no Master disc); each course's modes page has a row for its Extra (Master Extra for
  game 2's Master), which starts it straight away in Original; L and R on Story's board throw in the world before or
  after. How far the party has got (World::reached) is still kept. Nothing on the party games was locked.
- **Theatre** (owner, 2026-12-09), a plank on the first page, alone only: game 2's opening, each world's scene, the
  epilogue, the four Challenge endings (Beginner to Master, this machine's first monkey's); game 1's three endings and
  the staff roll. Game 2's play on this machine only, as the attract loop's movie, never touching the World; game 1's
  are the World's (CommandKind::theatre), so a party can't open it. Back, Start or Escape skips; the list comes back
  after. Game 2's staff roll isn't in the game yet.
- Enhancements page: **Cutscenes** On (default) or Off. Off skips Story's scenes, the opening and endings straight to
  what follows, as Start's skip does, and game 1's ending to its staff roll. Leading, it's the party's rule
  (World::cutscenes_off), so nobody waits on a scene the leader skipped.
- Needs both discs. The menus are both games' together: Main game lists every course of both, Party games every party
  game of both, each with its game's logo. What is picked from them has its own game's menus, music and backdrop.

## Controls

More control tuning than most games: Monkey Ball is all stick, and modern pads lack the GameCube's notched gate.

- Dead zones (inner and outer), response curve, stick calibration, with a live picture of the stick and the tilt.
- Pads, keyboard and mouse, all rebindable. The mouse steers only when the player picks a mouse mode (owner
  2026-12-08): Off is the default, so a keyboard or pad player is never moved by touching the mouse. With a mode
  picked, moving the mouse takes the ball and a stick or the keys take it back.
- What the mouse does is a setting: Off, tilt (a virtual stick that stays where you leave it; one button levels
  it), bowling ball (each swipe pushes and dies off, so you pick the mouse up
  and swipe again), or camera (the mouse turns the camera while it moves, WASD rolls that way; at rest the original's camera swings
  behind the ball as with the mouse Off, and the push and lean are the same). The wheel never sets how hard you
  tilt: the owner calls that cheating. A pad's right stick can turn the camera too.
- **Rumble** (owner 2026-12-09): the pads shake wherever the originals' did, for as long,
  and nowhere else (docs/fidelity/rumble.md). Only this machine's players' pads; the GameCube's one on/off motor
  is SDL's two at fixed strengths. An On/Off row on the Controls page, On by default.
- Enhancements page: **8-way gate**. The GameCube pad's stick runs in an octagonal hole, so at the rim it slides into
  eight notches; inside that it is free. Ours acts only at the rim too. Off by default. Settings for how far out it
  starts, how wide a notch is and how hard it pulls, to be found by playing.
- Retries are instant (owner 2026-12-08): the camera cuts straight behind the start and the ball drops in, with no
  fly-in, READY or GO; only a stage's first arrival has those.
- Enhancements page: **fall out alone**, each player's own (in the World, so every machine agrees), used only when
  they play alone: Original (the whole FALL OUT, the default, as the originals), Fast (a third of it) or Instant (back
  at once, the letters flashed). Quick retry skips FALL OUT alone at any time.
- With others nobody's own fall out counts (owner, 2026-12-08: a personal setting must not affect balance): Rush brings everyone
  back at once; Original, Race and Monkey Race use the leader's Game options row **Fall out**, Original (the default)
  or Fast, for everyone. A retry with others in Original and Race is a fall, watched as long, so it saves no time.
- Enhancements page: **quick retry**, and the switches for the originals' bugs (fixed by default unless the fix changes
  physics, scoring or difficulty).

## Picture, menus, around the game

- Any resolution up to 4K and ultrawide; display scale respected; smooth above 60 fps. Optional GameCube look.
- Every window shape (owner, 2026-12-09: it has to work on every major screen format): the 3D fills
  the window and the 640x480 2D keeps its height, its middle in the centred 4:3 box. At 4:3 the HUDs are the
  originals' own layout. Up to 16:9 an anchored piece moves out by its anchor's part of the window's extra width: game
  2's pieces have the anchor of their wide-mode pivot, (pivot - 320) / 320 (sprite.c set_ui_widescreen_scale_mtx), so
  16:9 is game 2's own 16:9 mode. Past 16:9 (21:9, 32:9) the middle stays, a corner piece (anchor 0.7 or more) keeps
  its 16:9 margin and anchor 1 its 4:3 one (`anchor_shift`, render/sprite_frame.hpp). Game 1 had no wide mode: its
  corners are anchor 1, their 4:3 margins at every width. On a window taller than 4:3 (5:4, portrait) a HUD's pieces
  keep to the top or bottom edge by the third they are in (draw.cpp `edge_y`); menus stay in the middle.
- Video page: **Aspect** Wide / 4:3 (4:3: the 3D and 2D in the 4:3 box with black bars, as the original's picture)
  and **HUD width** 0-100% by 10 (how far the corner pieces move out on a wide window: 0 keeps them in the 4:3 box;
  backgrounds and bars still reach the edges; nothing changes at 4:3). Both this machine's only; the World never sees
  them. Ported from Phantom Crash's ASPECT and HUD WIDTH.
- Everything new (scoreboards, announcements, lobby, settings) is made from the discs' own pictures, sounds and models. 
- Names over friends' balls, arrows to those off screen (default).
- Bug reports, crash reports, run logs; releases for Linux, Windows, Mac, Steam Deck.

## Settings

Sane ones. It's an old game brought up to date, so the model is the Phantom Crash port: the usual pages (video, sound,
controls), Enhancements for what the original couldn't do, and what an online game needs. Not Mans In My House's list,
which is an FPS's. A setting has to be one a player would look for; no rows to fill a page. Game 1's decomp
`docs/menus.md` section 3 proposes about 100 rows: pick from it, don't build it.

The party's game options (toys, rules) are not settings; they belong to the mode being played.

## Nice to have

Alternate lighting, up to ray tracing (owner, 2026-12-08): a Video choice between the GameCube's
lighting and a modern one (per-pixel light, real shadows, reflections, ray-traced where the GPU has it), on the
discs' own models and pictures. Community stages. Our own stages. A stage editor (big). Cut stages and arcade leftovers. Debug menus and test mode.

## Not now

The encyclopedia. A base mode with free assets.
