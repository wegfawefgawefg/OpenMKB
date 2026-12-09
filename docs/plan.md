# Plan

What gets built in what order. What each thing is: `docs/features.md`. No game code yet (2026-12-08).

Online comes second, not last: every system after it is built for a party from the start. From the first line the
world holds any number of balls and players, and is stepped from inputs alone.

## 1. A ball on a stage

- [ ] Window, 60 Hz loop, Vulkan renderer base, input, run log and bug reports (MIMH, the Phantom Crash port)
- [ ] Read the discs, game 1's first: files, LZ, stage, model (GMA) and texture (TPL) formats
- [ ] Draw a stage
- [ ] Balls, tilt, collision, play camera, goal, falling out
- [ ] Quick retry
- [ ] Stick tuning: dead zones, curve, 8-way gate; mouse tilt; keyboard

Playtest: roll Beginner floor 1 on a pad and a mouse until the feel is right.

## 2. Friends on a stage

- [ ] MIMH's party code: room codes, server list, joining midway, rollback, desync recovery
- [ ] Linux, Windows and Mac builds, and a sync check between them
- [ ] Names, arrows, fading balls near the camera
- [ ] Bumping; the leader's game options

Playtest: two machines on one stage, bumping.

## 3. Rush on game 1's courses

- [ ] Bananas, bumpers, sliding bars, moving stages, warp goals: every game 1 stage
- [ ] Rush: the 2 minutes after the first goal, respawns, the vote
- [ ] The leaderboard and the new high score moment
- [ ] The monkeys and their animations; picking and customising yours
- [ ] The GameCube's lights, fog, shadows and reflections; backgrounds
- [ ] Sound, voices, music, HUD
- [ ] The party's first menus, in the originals' style

Playtest: a whole Beginner course with friends.

## 4. Game 1 complete, and the toys

- [ ] Campaign together, race, and alone: courses, Extra, Master, bonus floors, endings, staff roll
- [ ] Replays, rankings, play points, unlocks
- [ ] Chained monkeys, weapons and loadouts, multi ball
- [ ] The settings (features.md "Settings"), first launch, the GameCube look, split screen

## 5. Game 2's main game

- [x] Its formats; its ball, camera and stage rules; switches, wormholes, backgrounds
- [ ] Challenge and Rush on its courses
- [ ] Story and cutscenes, as a party
- [ ] Picking a game on the first screen

## 6. Party games

- [ ] Everyone at once, up to 8: watching, views in the corner
- [ ] Game 1: Race, Fight, Target, Bowling, Billiards, Golf
- [ ] Game 2: its versions of those
- [ ] Game 2: Boat, Shot, Dogfight, Soccer, Baseball, Tennis

## Optimization (owner, 2026-12-08: the game should run very well on almost any machine)

After the features are in, careful profiling passes (Opus): a world step under 1 ms with 8 players (and well under
for 64 on courses), low memory, low GPU use (integrated graphics and a Steam Deck run it at high frame rates), fast
loading. The leaderboard checker's CPU per run measured, and kept cheap (only runs that would place get checked).
The first pass, its numbers and what is left: docs/perf.md.

## 7. Release

## Nice to have

Alternate lighting and ray tracing, community stages, our own stages, the editor, cut and arcade stages, debug menus and test mode.
