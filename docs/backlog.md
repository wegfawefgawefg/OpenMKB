# Backlog

Small things, one line each, by area.

## Formats

- Game 2's two bump-mapped layers are drawn as plain added textures.
- The preview pictures (`preview/*.tpl`) are bare pixels, not .tpl files: `decode_texture` reads them, one at a time.

## Sound

- Game 2's party games (party2_sounds.cpp) have not been listened to. Missing there: Dogfight's plane bumps (no cue),
  near misses and lost-lock "miss" (no cue), the win/lose song playing over dog at 30 (it replaces it); Soccer's
  dribble touches, wall and post knocks, versus intro, overtime and PK lines; Shot's charge clicks,
  the wide-sight item's sounds, the music ducking under the stop watch.

- Game 2's streamed effects and voices (`snd/stream_se`, 438) don't play; 24 of its sound ids stand for one of them.
- Game 2's tennis and baseball: their banks and songs (`snd/adp`) aren't read.
- The reverb and chorus game 1 turns on in bowling, and for the 1UP sound, isn't there.
- Two of game 2's effects play a second one under themselves, and one fades as it plays; neither is done.

- Music page (jukebox, 2026-12-17): where some songs play isn't known, so they keep their file names under "Where it
  plays isn't known": game 1's omk, omk2, grep; game 2's grep, point, sel_clear ("sel clear": the font has no underscore),
  bbl_looret ("Monkey Baseball: looret"), tns_main2 ("Monkey Tennis: main 2"). Also guessed
  from the file name only: "Monkey Fight: view", "Monkey Golf: view" (fight_view, golf_view), "Ending 4" (ending4,
  maybe the Master ending's), the Tennis courts' numbers (tennis_sounds.cpp's order), "Billiards: going first"
  (bili_senkou). Seeking decodes from the song's start each time: fine for these lengths, heavy if held.
  Game 1's menus are in the "both" theme, so from the first page the page is in game 1's look until a game 2 song
  plays. The dancing monkeys go by the backdrop: game 2's apes drawn over game 1's garden weren't seen, so over
  it (the first page's) they are game 1's, whatever the look. UI scale above 100 doesn't grow pages (they stop at the window), so 140 looks like 100.

## Renderer

- New shaders have only run on lavapipe (surfaces, shadows, reflections)
- The reflections are drawn whenever a stage has mirrors, in view or not
- Models reshaped by the program (Model::moving_vertices): there is no way to update vertices after upload
- Changing one layer's picture by its id, for game 2's faces and balls
- Naomi meshes' own depth test and depth write; GMA shapes that ask for the furthest sort slot (unk14)
- Ambient light by light group; it is one a scene
- Scrolling layers only slide; GX can turn and scale them too
- A message to the player when Vulkan won't start
- Wayland (native first since sluggish): v-sync is mailbox kept to the refresh by our own clock, so it can drift
  against the display's and now and then show a frame twice (not seen yet on a real screen; the meter's fps would
  dip). Present wait on Wayland, with a timeout that doesn't give up for good while hidden, would lock it.
- Keyboard lean: "Key tilt time" (0.08 s default) on top of the original's own easing of the lean (a fifth a step)
  puts half the lean at 18 frames at 165 Hz (109 ms) from a key press; at 0 s it is 9.6 frames (58 ms). The owner
  decides the default.
- The 165 Hz check (attract5, `--fps 165 --movie DIR` now saves every frame drawn): a game 1 stage, a game 2 stage,
  the main menu, the story board, Race's HUD, the attract replay and the opening demo move evenly frame to frame, with
  no repeated frames or jumps but the cameras' own cuts and stills. Spikes there are blinks: PRESS START's box (about 15
  steps blank), GO's flash every second step, the frame meter's text. A slow fade over the screen took its alpha in
  255ths, so at 165 Hz the story's fade in went 3, 3, 3 .. 4 levels a frame (a jump every 11 frames, every 4 steps);
  sprite.frag now spreads a part-way alpha over a 4x4 pattern of pixels and the jump is gone (scenes10). Game 2's
  waterfall stage varies about 3% frame to frame, by step (a matrix lerp of the fly-in), with no 4-step beat.
  Chapter 10 scene 18's camera bobs: its eye's y keys every 4 frames with flat slopes, so it stops at each; the
  original's data, the same at 60 Hz.
- High refresh (src/frame_pace.cpp, `--fps N` captures): frame-time snapping, the cap and the present wait were only
  run headless (Xvfb says 60 Hz); never on a real 165 Hz screen. Billiards' and Fight's HUD animations and the stage
  groups' turns (a matrix lerp, not a slerp) are still per step; the menu cursor in the party's menus moves at the step

## Monkeys and balls

- In the original the monkey's dance decides when the ball rises; here it is World's rise_steps, so the leap can come early or late
- Monkeys look at balls, goals and edges; not at bananas, bumpers or jamabars. Game 2's apes in balls (view/apes_look.cpp, the main game
  only) look at balls, bananas, edges and the how-to's map; not at background objects with flag bit 5 or the replay camera's eye
  (background.c, camera.c); on the floor the worth uses the floor's up under the ball, not the hardest hit's plane
- Face expressions come in 8 steps, not smoothly; Baby's far hands don't change picture
- The ball doesn't reflect the stage or take its colored light (decomp: ball_draw's envFunc)
- Game 2's monkeys (src/view/ape2*.cpp; soccer, and src/view/apes*.cpp for boat, baseball, tennis, game 2's
  stages, Race 2, Fight 2, Target 2, Golf 2 and Dogfight): Bowling 2 and Billiards 2 still show game 1's monkeys
  (the throw with the ball in hand, the cue: mini_bowling.c's bowl_ape_pick_anim, mini_billiards_6.c). Golf 2's
  ape swings without a club (mini_golf_6.c's clubMtx isn't ported), and Race 2 and Golf 2 weren't seen in a
  capture (no straight-in option). Fight 2's win and loss pick by ball and round, not at random; Race 2's apes
  don't lean on the item boost or the gravity bomb; the apes teeter by game 1's monkeys' edge test (plus a speed
  under 0.05), in every mode that rolls. The rolling motion's speed steps are boat_ape.c's table, not the MAL's own
  (sub-entry unk14, not read). No goal win-streak poses, story poses; Monkey Boat's start pose and the oar
  flying off at the finish; baseball fielders' mitts. Only the low details (2, 3) of AiAi, MeeMee, Baby and
  GonGon have part lists (the party picks only those four); no face, hand or tail skeletons (the high details'
  moving faces and fingers), no ear flicks, no half-shut eyes in faces 1 and 6, no head turning to a look point;
  skel.ska is read loose (the same bytes as skl.arc's)

## Places (game 1's backgrounds)

- The fountains' water bending what's behind; the ball's ripples on Target's sea and the wings in its mirror; the colored light bonus and water places throw on the ball
- Saturn's wobble and the fountains' splashes are guessed, not the original's numbers
- The lens flare's darkening of the screen, and a ball hiding the sun
- Bonus stages' shooting stars (BNS_SHOTSTAR) when a banana is taken
- The hit flash lies on the floor instead of shining through it
- A stage with mirrors at several heights reflects about the first one's
- The arcade backgrounds (stages in no course) are their still models and clouds: no waters, kites or rain. The billiards place (stage 180) isn't there
- Stage 150's own light; the billiards' light groups

## Game 2's stages

- Stage clocks, for the owner (stage play: changes the stage hash, so boards and replays): game 2's groups hold 360 for
  GO's step where the original is already on 361 (one step behind the HUD clock on every game 2 stage), and game 2's
  stage_time is 240 behind (120 at GO, the original's u_stageTimer 360). Proposed: groups2.cpp step_clock poses from
  the READY count only while `phase == ready` (GO counts on); groups.cpp step_groups counts game 2's READY from 360
  (fly_in_steps + countdown_steps) instead of 120; generator_view.cpp drops its + 240. Checked against Dolphin RAM on
  stages 15 and 30: frame for frame. Details in docs/fidelity/stages2.md "Stage clocks".

- After launch (owner 2026-12-09): see whether SMB2 community custom stages (Sakura Edition and the custom-level tools' .lz files)
  load as they are, since we read the original stage format. Then a stage editor and a community stage browser online
  (uploads on the room service, checked leaderboards on stages we didn't ship): the next big release, its own announcement.

- Bananas, bumpers, jamabars, the party ball and the goal's digits are game 2's models (common.gma) but game 1's rules and motion; the goal's tape is game 1's. Balls are game 2's own (view/ball.cpp draw_ball2 and draw_ball2_half: models 0x0B-0x1B, the shell and highlight as
  SurfaceKind::ball_shell, lit by s_ballEnv's mode and the way to each model's bound-sphere middle, or straight ahead): the play ball (kind 3) on its stages, the how-to, replays, Story's scenes, Golf 2 and the staff roll; in Race 2
  kind 0 with one view at the machine, 1 with two, 4 with three or four; Fight 2, Bowling 2, Billiards 2, Target 2's ramp, Monkey Shot,
  tennis and baseball kind 0; kind 2 in name entry. Dogfight's and Target 2's open balls are game 2's clear and coloured halves, Boat's hulls
  BALL_COLOR, _L1, _L2 with the half-ball shell and its submarine lid the clear half, all by the views at this machine (Monkeys::screens, for
  modeCtrl.unk30); cutscene 5's shell comes and goes as its PRELOAD_BALL_COLOR lines say. The kinds count the views at this machine, not
  the party's players. Not checked against the real game: the story board's halves come out much fainter than the 0.75-alpha stand-in
  they replaced (the original's path, but the shell's light vector, lbl_1_bss_D4244, may be the other way round); kind 4's alpha 90
  sticks to model 0x1B in the original (set_shape_alphas on the shared model), ours doesn't.
- Story's stage board (src/screens/story_board.cpp, story_preview.cpp, story_stages.cpp, view/menu_stage.cpp
  draw_story_stage; decomp2: scen_disp.c, scen_sel.c) is the original's, but: the ape is drawn from the "l" models; the stage behind is loaded
  on the main thread when the cursor reaches it (a hitch), its world's moving parts aren't stepped, and L/R don't
  steer its camera; the stick's 30-frame repeat is the menus' own; no NOW LOADING; no scene between worlds (the
  cutscene player, menus2.md section 4: its place is world/course2.cpp finish_story_stage).
- Story: the cutscene player plays scenes 0-11 (view/cutscene*.cpp); what it still lacks is in menus2.md section 4 "Where it stopped" (soft effects: all the emitter's kinds and the winds' bananas are in; monotone is approximate (the copy's grey plus its tint, not model 97's grain moved by it) and the bath's steam is not in (Bowling 2's lane mirror is in); balls, parts, look, the dialog frame's glyphs and tail, stream sound effects, the high-detail faces); no saved progress (World::story_done and story_order live as long as the party), no world-cleared screen; after the tenth world scenes 10 and 11 (skipped), then Story's name entry and the play points box, then the main menu. Challenge: play points shown after name entry only, no unlocks (Master is always open)
- The goal, BONUS FLOOR and the course's results use game 1's banners and words; game 2's GOAL!! picture (bmp_nml 0x11) isn't used
- What is seen through a wormhole (view/wormhole_view.cpp, rend_efc_wormhole.c): in, checked 2026-12-17 on the
  16 Story and Challenge wormhole stages; 5-1's fronts compared with Dolphin (pics2). The flash after going through
  is approximate (a darkening through model 94's mask, not the original's turned feedback picture: lighter than
  Dolphin's). Missing: the surface's shadow. From behind, a wormhole shows its black back plate, as the original does: WORM_SURFACE faces
  the wormhole's -z and is culled from the +z side, where the frame's plate (z +0.55) hides it (stage 28's first
  wormhole is seen only from behind on the way in). Stages 69-99 and 354-396 carry an unplayed pair at x +-37
  (models present).
- The worlds' own effects (Dolphin stills at play start, 2026-12-17: jungle, pot, colony, base and bonus by day match):
  the space colony's dome shine is not darkened by the arm's shadow (a made picture can't read another yet); the
  bonus stages' night, star flares and glass, the base's turning pool light and the jungle's bend in motion were not
  compared with Dolphin; nor was the pot's sun flare (its depth probes are in; the sun was not caught in view), whose
  cutscene fallback assumes 16:9. Stage 140's moving light can't be shown in Dolphin by the debug stage select
- Ambient light by group: the volcano, base and bonus stages' background groups (6, 7) are hand-set background suns
  and ambients in load_stage2.cpp, not read from the theme's light table; every other world uses the default group,
  as the original (the colony's group 4 is a copy of it). No fog stage compared with Dolphin since the fog went onto
  the groups' clock (2026-12-17)
- From the Dolphin checks of 2026-12-17 (fidelity/audit.md picture checks, stages2.md): stage 195's READY fly-in frames
  the stage differently from the original's; cutscene 10's star clouds (15th scene) are laid out differently and look
  sharper than the original's, and its dialog box shrinks with the falling apes at ~4740
- Game 2's flat stage mirrors (view/stage2_mirror.cpp, 2026-12-17): in. The stages with a mirror list are 133
  (MIR_GEAR_RIVER_1), 159 (MIR_STAGE179_NEW), 195 (MIR0Z-MIR5Z), 354 (MIR_STAGE112_1) and 416 (MIR_STAGE179), each
  group list the header's own entries; none has a reflection plane (header 0xC8), and none is in Story or Challenge
  (133 is a Race course and 159 Bowling 2's lane, whose own mirrors are drawn there; the flat mirror is the main game's
  only). 133's, 354's and 416's models are not in their stage files: nothing shows, as in the original. Left: on 159
  (`--game 2 --stage 159`) ours shows the reflection (the city, the ball) and a glow over the lane, Dolphin shows
  none: not depth, not the copied picture's alpha (255 in Dolphin's RAM copy); vertex alphas poked in Dolphin give
  nothing up to about 0.22 and a film past it, which our blend doesn't reproduce (stages2.md has the numbers);
  on 195 Dolphin has a pale glow under the ball at the play start that ours lacks (Dolphin's 159 shows the same
  glow once its alpha is poked up, so likely the same cause); background objects wholly under the plane
  (background.c's get_height_mirror_plane) are drawn in it; effect.c's mirror-pass checks aren't ported. Light
  group 5 is a copy of group 0 loaded through the mirrored view, as the geometry is, so it lights the reflection as
  the stage's own lights do (ours already uses those for things and balls); the reflection plane
  (StageReflectionPlane: own place, anim group, draw mask, size) isn't read, as no stage has one.
- Game 2's wavy mirror (rend_efc_mirror.c; g_init_rendefc_for_stage gives it to Bowling (game type 7) and Monkey
  Boat (10) always, and in the main game to a stage with no header mirrors and dynamic parts (only 92, Bonus Wave's
  table, which game 2's courses don't have) or stage 179 (in no course; with no dynamic parts it would draw nothing)).
  Bowling 2's lane (stage 159) is in (wavy, 2026-12-17: SurfaceKind::wavy_mirror). Not compared with Dolphin on the
  same bent lane: the special mode's lane picks differ between the two runs, so only the flat lane was matched.
  Monkey Boat's water and reflection are in (boatwater, 2026-12-17; docs/fidelity/stages2.md): left out are the
  grids' frustum test, moving only the grids near a camera or ball, and items in the reflection.
- Stage 320's hand-drawn train shadows and 229's and 263's were not caught in Dolphin (15's and 348's
  were, 2026-12-17). Stage 15's group 1 runs about 30 frames ahead of Dolphin's at the same HUD clock
- The camera's teetering; the last ten seconds' music (track 0x29); no START sign in the fly-in

## Net

- A machine that goes quiet lets go of its pad after half a second and is dropped after 5 seconds; nobody waits for it.
- Two builds are told apart by the wire version and `sizeof(World)` only. MIMH also fingerprints the world's source files; bump `net_wire_version` (src/net/rooms.hpp) whenever `World`, `Inputs` or a rule changes.
- Joining by room code through the punch and the relay is MIMH's code ported over, untried here: only the room service's create, heartbeat, leave and browse were seen working (the first against a stand-in server). Joining by address and LAN was tried through a lossy link.
- The room list is asked of the service's `/mimh-rooms/browse` with our protocol (`openmkb-1`) and build; the path carries MIMH's name until the service gets one of ours.
- A machine that drops is a new joiner when it comes back (a fresh world, fresh slots); no rejoin to the same player.
- Nobody watches without playing; no host handover when the host leaves (the others are told and return to alone).
- Tokens are not encryption: someone on the path between two machines sees them and can forge as before. A packet
  of another wire version from the host's address still fails a client that is joining ("another version").
- Multi ball: balls far from yours ride along up to 150 ticks old and are stepped on from there, so they are drawn
  behind where they are and eased when they come (docs/netcode.md, Balls by relevance). Not extrapolated. Own balls
  in multi ball can still be a unit or two off on bad lines when a stale neighbour bumps them in the guess.
- 64 players: relevance is per ball and scales with it, but World, the welcome's machine list and the per-player
  masks are still 8 (docs/features.md). The host keeps a 4.6 MB history of balls on top of its 128 worlds.
- A player sitting idle on their turn (a page open, away) no longer holds it up (src/world/turn_clock.cpp): after
  20 s with no input Monkey Bowling's countdown digits run 5 to 1 on every view of that turn, then Bowling rolls
  straight at half power (the challenge takes the pattern under the cursor), Billiards has the computer take the
  shot, Golf swings as aimed at half power, Target pushes the ball down the ramp and opens the wings once it falls.
  Not covered: Billiards all at once (its own 30 s clock only fires once somebody has shot); no countdown sound in
  Golf, Billiards and Target (only Bowling has its own).

## Shell (window, controls, reports)

- Keyboard, mouse, pad buttons and hotplug are written but not driven in a live run (no input could be sent in the headless rig); only the stick maths was looked at (plots) and the script path run.
- F8 sends the note "F8" and a picture only if the renderer has written a PNG to `report_shot_path()` (nothing writes it yet). No note box.
- The Windows crash handler and the Mac build are compiled in by `#ifdef` but never built.
- Prompts (src/input/prompts.cpp, src/screens/prompts.cpp, glyphs.cpp) were only seen with `--pad-type` faking the device; no real pad has been plugged in, so SDL's own labels for a real pad (SDL_GetGamepadButtonLabel) and the switch on a key or button press are untested. Rebinding a pad button with Nintendo layout on was not driven (a script can't press SDL buttons); the bindings page shows the swapped pictures. The mouse has no pictures: prompts on the keyboard show the bound keys only. Single Joy-Cons held sideways show the Switch Pro's letters.
- Pads are players 1-4 in plug order (Start on another pad adds its player); no page to choose who is who. The keyboard and mouse are always player 1 together with pad 1.
- Rumble (src/view/rumble.cpp, docs/fidelity/rumble.md) was only seen through OPENMKB_RUMBLE_LOG: no real pad has felt it,
  so the strengths (SDL low 0xC000, high 0x6000) are a guess. Not done: Target 2's thrown things hitting a ball
  (not in our Target 2), Golf 2's ball bouncing on the tee in the turn's intro (not in our Golf 2). Approximated: Shot's fire is always A's 6 frames (9 for the other way); Billiards'
  cushion shakes for any ball's, not only the cue ball's; Fight's punch on a box takes the strength as 0.05; Soccer
  shakes the person running the man with the ball, not the team's first person.
- `scripts/capture.sh` runs 60 frames by default; the .png appears once the renderer writes `--capture`.

- Free camera (src/view/free_camera.cpp, src/screens/free_camera_run.cpp): not at the title, the attract loop or the
  menus' backdrops; not over View stage. Its flying speeds (12 and 70 units a second) and the pad's turn (150 degrees a
  second) are first guesses, untried on a real pad or at 165 Hz. Things drawn by the game's own camera before it is
  chosen (game 2's Shot overlays, the cutscene's `seen` camera that some background effects follow) still face the
  game's camera.

## Party and menus

- Story's save in a party (story_save.cpp: the leader's seed, the others adding the clears) has only been run alone,
  not with a host and clients; netsoak doesn't do keep_story's part. The others' story.txt keeps their own score and
  time: a seeded party's other players start Story's tally at 0.
- Story's Watch story on the keys reads the play keys' Y (F); only the pad's Y and the mouse were driven in captures.

- From the trailer2 captures (2026-12-10): the "Replay: NAME" tag overlaps "FLOOR 28" bottom left at 4:3, 5:4 and 16:10;
  in a 9:16 window the HUD is tiny and its corner text overlaps; the replay tag names a different player each time the same
  replay is played (Plum, then Bramble); `--gpu` with SDL_VIDEO_DRIVER=offscreen segfaults after the discs load on the RX 9070 XT;
  the All stages list stays "0 of 10" with runs copied into a capture home under the current sim hash (check how bests are read).
- Seen in trailer captures (2026-12-10), not confirmed by eye on full frames: game 1 attract's "Press Start" box is an empty white
  box on its blink-off frames; attract speech bubbles show as empty white boxes before the banana picture pops in; SMB2 Story
  stage select sometimes shows plain blue sky for the waterfall backdrop while the camera turns; the All stages turning
  preview of a thin floor (SMB1 Floor 4) is a tiny sliver; the title says "Enter" in captures without --pad-type.

- Game 1's screens not there yet (docs/fidelity/game1.md, "Menus and screens"): name entry's leftovers (game1.md 4:
  the title bars' left-to-right shading is 32 flat strips; on a wide window the bars stretch to the window but the
  difficulty word riding them doesn't), the staff roll's leftovers (game1.md 9: the
  hit's sparks, banana shadows, the background's lift and banana reaction, only a machine's own players' roll
  sounds, the other players' 1P/2P tags still floating where their hidden balls are in a split view), the attract
  loop (game1.md 5: no demo or how-to), the rankings in options; pages don't slide out, and the Monkey
  page's monkeys don't walk back out.
- The attract loops (screens/title_attract.cpp, attract_howto.cpp, attract_logo.cpp, attract_replay.cpp). There:
  game 2's first logo at boot; game 1's how-to after the title's 1200, then its built-in replay (READY, GO, the
  replay, then the rankings over it and more replays), then the title; the AV logo scene only when the disc has no
  replays. Game 1's opening demo comes between the rankings and the title (screens/attract_demo.cpp, `--attract 5`);
  it waits for its song (ours: 3 seconds at most); its banana text boxes, blimp and ape shadows are drawn, the level
  apes look at the pot, the camera, Baby's right and MeeMee in adv_ape_thread's windows (view/monkeys.cpp demo_looks),
  the space scene's heads turn (flag 1 << 9, mot_ape_8008BFDC: demo_head_turns), and at 2602 the title's banner comes
  down over it for 100 steps with the title's song, then the title, its banner already down (adv_skip_to_title(100)).
  Its leftovers: the banner's sound 0xA022 and the textboxes' fade out; Start over it is still ours (the title in
  from black over 30, not the banner over 30). Which game's loop plays after the title is the
  backdrop's turn (Backdrop::to_two). Game 2's runs in its own order: its how-to (the same file, game 2's tables in attract_howto_data.hpp: stage 70,
  its stick, script and lines, the switches stepped, `--attract 10`; the how-to's ball has full gravity rolling towards
  the camera and rises only at the script's 90, as both decomps' tutorial paths; game 2's switches are each stage's own
  BUTTON_x model spheres, so the second go presses the switch, crosses, tips the seesaw and reaches the goal at 330),
  its built-in replays and rankings (attract_replay2.cpp reads /replay/'s files; READY waits for game 2's stage view,
  GO follows with camera_func_76, `--attract 11`; the replay's World clock runs, so the pot theme's steam and flare
  don't freeze as if paused, which had washed the later replays out white; its rankings are its own screen,
  screens/ranking_screen2.cpp from ranking_screen.c: the difficulty's bars, the emblem, title and heads, framed rows
  with places, names, floors, scores and the faces, on nameentry2.c's default tables; its copyright and SEGA AV
  pictures stay put under them, its logo at 16, 16 rolled off by the wipe), the AV logo, then its movie: a third of the story's first
  chapter each loop (scenes 1-9, 10-14, 15-18: author.c's AUTHOR_ADV0-2, adv.c movieIndex), played by the cutscene
  player (it fades itself in; out to black 60 before the third's last scene ends; Start: out to black over 30, then
  the title), PRESS START and game 2's copyright words over it, then the title from black; `--attract 6`, 7, 8 start
  on a third. After the third, and at boot after the first logo, its opening demo (screens/attract_demo2.cpp,
  adv_demo.c, `--attract 9`): beats of 23 steps from its song (0x5F at 270), the five apes on their splines in scene
  24's motions, the banana flying in with sparkles, "I really love bananas!" (font 3, leaning, each letter in
  4 steps apart, AIAI under it), each ape's ball rolled by the world's lean on 204, 206 and 13, the giant on 402,
  the banana-shaped hole closing on black, out to black at beat 102 (Start: the same before beat 96), then the
  title. The apes' joint shadows (fn_1_11D60), AiAi's head turning to the banana (ape_face_dir, flag 2), the world's
  lean with no ball (beats 84-102, about where the last ball was) and its beats counted from when its song is heard
  (audio_music_started; ours gives up waiting after 180 steps) are in. Its fades in at beats 4 and 36 come from white:
  start_screen_fade keeps the colour for FADE_IN, so fn_1_F77C's black is not used (the same as ours). Its leftover:
  none (its rolling balls are game 2's play ball now). Game 2's how-to has its spiky box in its own pieces (font 0x16, the spikes tiled
  whole), game 2's faces and its own song 7, their moods from the ape's state (afraid on the edge at 1703, smiling at the goal); its minimap opens at the start and its script zooms it (polish18). Game 2's replays'
  leftovers: the switch-driven parts and seesaws they record aren't played back (the stage runs on its own clock);
  camera 48 (screens/attract_replay_eye.cpp, both games: camera_func_48/49, an eye held in the goal's anim group
  at a random zoom, the look chasing the ball until the group's motion turns) and game 2's focus blur
  (rend_efc_focus_main in step_replay_focus; view/focus_blur.cpp lays four screen_whole quads shifted by up to 5
  px of 640 over the scene, alphas 3/7, 3/10, 3/13, 3/16 for the TEV's average at 3/4) are in (polish19). The
  blur's random draw (fn_1_2605C) is the replay shelf's rand(); the copy is full colour, not RGB565; the stage's
  goals are taken in their groups' order for goalEntered (as the stage file lists them). the rankings show the
  default tables (nothing keeps game 2's challenge records yet).
  Game 1's how-to's leftovers: the monkey faces' moods (always the plain face;
  monkey_sprite_draw picks afraid, teetering and others from the ball's animation), the ghost stick that follows
  the player's own pad (drawn at rest), its own song (u_play_music(0xFFF60014): the stage's plays). The replays'
  leftovers: camera_func_44 picks 7 and 16 too, played by 5's drift here; the REPLAY banner (replay_banner_*); the goal's party ball and sounds (only banana cues and the stage's song are heard); a bonus-clear replay's float up.
  The NAR_SEGA voice (0x21) has no recording on either disc.
- The Extra intros (world/extra_intro.cpp, screens/extra_intro.cpp): in a party every ball hangs over the start in a
  row 1.5 apart (ours; the original has one ball). Game 2's leaves out the ET_LEVITATE sparkles at the ball every third
  step, g_handle_world_bgm(80) (the stage's song plays on as it was) and the textdraw font's letter pop; its box is
  game 1's layout in game 2's pieces and letters, typed one a step. Game 1's music is the background's song + 1 as
  the decomp says; not heard here (dummy sound).

- Nobody has driven the pages with a mouse, a keyboard or a real pad yet, and never with a second pad; a script's pad only.
- Opening a party with a code, joining by code and the party list weren't tried against the room service.
- Game 2's twelve party games are crossed out on the merged Party games page; `menu_ready` and `take_item` in src/world/menu.cpp are where one is hooked in (docs/architecture.md, Menus).
- Look: the shared pages keep game 1's wood and monkey-face cursor (game 2's sunflowers mark the picked course or party game); the Monkey page keeps game 1's garden only; the rush/race standings garden after a game 2 course is still game 1's (rushlook's); the first-launch disc screen has no disc art to use. Game 2's menus use game 1's text font (game 2's own font 3 is not read yet).
- `World::turns` is set by the leader but nothing reads it yet.
- Split screen: the HUD and names are the one player's, scaled down; three players leave a black quarter.
- A page is driven by every pad at the machine; with two players there, one's pause stops the other's hands.
- A name is the machine's: the second player there is "Name 2".
- The announcer doesn't name the party games.

- Game options (world/options.cpp, screens/options.cpp): one table per mode; the menus' party-game options pages
  draw the same rows, but those pages weren't seen in a capture yet (the scripted menu walk kept missing). Invasions
  is a leader's row on the Party page. The course boxing glove has none of Fight's power-ups or spin; its hit on
  another ball wasn't caught in a picture yet. Each-picks gloves default to On, kept per seat in the settings.

- Practice (src/world/practice.cpp, src/screens/practice_menu.cpp) offers the floors the party has reached on the
  course and its Extra and Master (World::reached: the highest floor started in Original, Rush or Race, by Course;
  Story's stages started by world are kept too). Each machine keeps it in its records.txt (src/records.cpp, `reached`
  lines after the tables; older files load with nothing reached); the leader's is sent to the world by
  CommandKind::reached, one place a step, and what the world reaches goes back to every machine's records. Ours: the first floor of the main course is always offered,
  so the grid is never empty (the originals lock Practice until floor 1 was reached). Score and bananas are 0 each
  try. Game 1's BEST SCORE is under the score (under our falls, which sit where the original's is), flashing with
  "+n" when beaten; game 2 keeps a best but shows none. Missing: game 2's Story worlds in Practice (the original's
  stage select switches between challenge and story with X; ours needs a place in the menus for it, and the
  story pages are being reworked), the pause menu's View stage. There is no How to play page, so no row for it.
- Story: a beaten stage is refused with no sound (the original plays 0x6B); the select map's 60-frame input lock,
  its board thrown in and the monkey sliding to the cursor on each return aren't there (scen_sel.c, scen_disp.c).
- The mouse look mode's wheel camera distance has only been seen in captures (--mouse look --wheel N).
- Mouse look (src/input/look.cpp look_use): only filmed in captures (--mouse look --mouse-move F,N,DX,DY). Game 2's
  Target flight (C stick held aside) and game 2's golf orbit/zoom (its own C stick use, mini_golf_2.c) weren't
  filmed. The mouse's C stick gains (90 degrees a second, or 30 degrees aside, as a full push) are guesses to tune by hand.
  Game 2's tennis copies the C stick (tn_etc.c) but play never reads it; only its how-to page zooms with it.

## Watching, friends' views, kicks (src/watch.cpp, src/world/watch.cpp, src/screens/pages_members.cpp)

- Watch mid-game goes through each party game's leave path and Play through its join path. A Bowling watcher keeps
  their card (the frame they were in starts again; missed frames are zeros, like a newcomer's); Golf keeps its strokes,
  and a hole left half played counts at least par. In Fight and Monkey Race with computers the computer drives a
  watcher's ball, and their view says "The computer plays for you" (seen in Race; Fight's only by reading).
- Following a finished player: Original courses (in the goal), Monkey Race (finished), Golf (holed out). Target and
  Bowling keep their own turn watching; Fight, Billiards and Rush have none.
- Friends' views drop shadows only: mirror stages still draw their reflection, and they render at window resolution.
  Bowling shows other bowlers' lanes (stacked on the left, two at most, while they bowl), Billiards all at once the
  shooters still aiming; Fight has none on purpose (everyone sees the one ring, so a friend's view shows the same),
  nor Billiards taking turns. Race's go above its held items and its map. Race's COM arrows can show behind a
  corner's name bar. "In my corner" picks aren't saved.
- Watch and Play on the pause menu and Party page act for every seat at the machine; one seat's is under Who's here.
- Watch is only offered while someone at another machine plays (an invader doesn't count); the world refuses it
  with nobody else playing, and when nobody plays any more every watcher plays again at once, mid-round too.
- The right stick's and mouse's orbit for a watcher is unchecked on a real pad and a grabbed mouse (captures can't).
- Kick and block keeps out the machine's identity and key; a fresh install makes a new identity.

## Release

- Bug reports have no server yet: write one for what `report_send.cpp` sends (Phantom Crash's expects other fields).
- The Windows build has never been started, the Mac one never run.
- The name is in many places on the build side (release.sh, release-mac.sh, Info.plist, README, the Windows resources).

## Screens

- HUD: practice's BEST SCORE line.
- A course's results are plain words over a darkened stage (src/screens/stage_hud_end.cpp); the originals' monkeys, speeches, endings, play points and name entry aren't there. Game 2's Challenge courses play their ending cutscene instead (menus2.md 9.1); after it the staff roll, then game 2's name entry (no play points).
- Falls (no lives, continues or GAME OVER, owner 2026-12-08): counted in PlayerScore (`falls`, `floor_falls`), shown where the lives were and in the course results; a retry counts as a fall, a herd of multi balls falls once. A rough floor (`rough_floor_falls`, 10) has the monkey sulk in the goal (the sad motion), game 1's or game 2's continue song and FALLS N under the goal; a rough course (three falls a floor, 20 at least, by anyone) has booing faces, the continue song and FALLS N in the results. Not built: game 2's continue scene itself (the box, the spotlight, its camera), a falls-per-floor list in the results (only totals), a capture of a whole course to its results (seen with the course cut to one floor, a throwaway build).
- Beginner and Advanced Extra need a course without a fall alone (a lost life in the original); Expert's and game 2's Extras are always earned now. A party's falls never close an Extra.
- The minimap (view/minimap.cpp, decomp: minimap.c, decomp2: minimap.c; the face, bubble and our "{accept} Map"
  prompt in screens/stage_hud2.cpp draw_minimap_face): both games', one code with game 1's zooms (near 0.147 above
  18, items 0.6), stage bounds ((flags & 3) == 1) and arcade-library ring (mmapring) in place of m_main.gma's. Opens
  at READY's 120 steps left, closes at a goal, fall or time over, A (our accept) steps the three zooms; only with one
  view at the machine (modeCtrl.unk30 <= 1). The how-to's (both games) opens at its start 24 higher (ev_minimap_init's
  someY 424) and its script's INFOCMD_MINIMAP_SIZE lines zoom it; no event in event.c opens or closes it (only game.c
  and adv.c; game 2's retry suspends it, and we have no retry rewind). It is a Scene of its own (Scene::shift, an
  off-centre frustum) with the first view's stage and things copied into the map's camera, as big as the ring
  reaches: the ring and base are drawn whole on the screen, the stage kept to the original's square by near-depth
  quads round it and to the base's circle by the base's own depth (the original's u_draw_some_quad, then the base
  and ring with z ALWAYS). The base and ring are as ev_minimap_init's MTEfcChangeAttribute* leave them
  (formats/model_naomi.cpp change_naomi_meshes): the base blends (0, src colour), so it darkens the view under it.
  The face and bubble are quads in the map's scene at nlSprPut's depths (bubble 2, face 1.5 or the ball's less 0.5),
  so the ring and the square's edge hide them. Light group 3 (the stage's map lights) is a copy of the default group,
  the stage's lights, which the copied stage's draws already keep to; the ring has light group 1 (the stage's first
  light from the player's eye). The square, base and ring write their depth whatever is there (GX_ALWAYS with
  update: ModelDraw::depth_always; Vulkan writes none with its test off, which let the stage show over the ring
  until polish19); the hidden ball's mark is GX_GEQUAL (ModelDraw::depth_behind), so it shows only where the stage
  hides the ball; the base is lit by light group 1 as the ring. The attract replay's first run opens it at READY's
  first step and closes it at its goal or time out (adv.c submode_adv_game_ready_main_func, MinimapOpens::at_once),
  with the face drawn by title.cpp. Not the original's: the map's turn is the world camera's yaw, not a look
  camera's; the copied stage has no surfaces (caustics, mirrors) or skinned parts.
- Game 2's staff roll (src/world/staff_roll2*.cpp, view/staff_roll2_view.cpp, screens/staff_roll2_screen.cpp): no rumble (we have no pad rumble; the original's vibration_control(pad, 1, 5) on each letter hit); the result lines are English only; the monkey doesn't lean with the stick: the original's doesn't either (fn_2_1B788 sets srApe->unk48 to the ball's speed, which no ape code reads; it only faces the camera, faces up the floor, or keeps its turn in the big ball), its modelScale goes below 0 for the first 3 steps of the intro and ours stops at 0. The hit stars and trail follow World::roll2 from the view (effects.cpp add_roll2_effects); the trail is a step's, not a drawn frame's. Challenge goes on to game 2's name entry after it.
- Game 2's HUD: the banana icon's flash for a bunch, the face's own expressions (ape_icon.c), the 1UP banner (game 1's shows); the practice badge is Story's.

## World

- A ball in a goal rises after a fixed 150 steps (the original: when the dance loops) and the goal replay starts at 210 (world/stage_end.cpp, view/goal_replay.cpp). The replay's leftovers: camera 48 when A is held (camera_func_16's first lines), its sounds (the original plays the run's own), Story's white fade on a skip, the GOAL banner's early exit (the tag-14 sprite's userVar 15), a short run's REPLAY leaving at length - 60 rather than as its frames run out, a machine that joined after the goal shows the live stage. With several players the first ball in is replayed and every seat sees it; the floor waits for everyone as before.
- The goal's tape and party ball are only looked at (src/view/goal_view.cpp). In the original the tape slows a ball a touch and the party ball bounces it.
- After the results the course starts again: `leave_course` (src/world/course.cpp) is where menus take over.
- Play points, unlocks, and the Extra and Master speeches before them.
- Game 2's name entry (world/name_entry2*.cpp, menus2.md 9.3): Challenge's and Story's (after scene 11, from
  World::story_tally), then the play points box (only shown: nothing is bought, its second page is left out; the total
  is this machine's records.txt play_points). The help boxes are a plain game 2 speech box for style 11. The typing
  clock (two minutes, only with others in the party) is ours. Options > Ranking (9.4) doesn't show the local game 2
  tables yet. Story's tally lives as long as the party, like story_done (no save file); its falls are kept but shown
  nowhere (the original's board has none). Leaving Story mid-way shows no play points box (the original's
  smd_game_intr_sel does), and the points of that visit are dropped. Challenge with no place goes to its results, not
  the board and the box.
- Every 100 bananas on an Original course is a 1UP banner and 10000 points, alone or in a party (the original gives a life; score is the only thing it gives elsewhere: 100 a banana, 1000 a bunch). Story's bananas count up past 100.
- The world's camera waits behind the start until play begins; the fly-in is the view's.

## Monkey Target (game 1)

`openmkb --target`: five rounds, over and over. `start_target(world, rounds)` is for the menus; nothing picks the rounds, the items or the wheel yet (`Target::rounds`, `powers_on`, `wheel_on`).

- One wheel for the party (whoever presses A first stops it), and what it gives lasts the round for everyone. No wind is for everyone too.
- A landed ball stays loose: its points are what it lies on when everyone is down.
- A player still on the ramp after a minute misses the round.
- Missing: the wake and spray of flying low, the splash's rings, a bomb's explosion, the monkeys on the results screen, the fly-in before round 1, who won.
- The pictures come in four colors: a ball in one of the other six gets one of those four in the scores.
- The spray where a ball goes in and its bubbles are made up.
- The sounds have not been listened to.

## Monkey Race

- QA 2026-12-08: the results list over the podium is grey on grass and fades, hard to read; give it a backing.

Party games > Monkey Race opens its page (src/world/race_menu.cpp, src/screens/race_menu.cpp): One track, Grand Prix or Time Attack, the track with its disc picture, laps (1 to 50), computers, handicap, items, as the original's menu. After the results (A skips after a second) the party is back on that page.

- The pause menu has no race options yet; the rules change only on the race page.
- Computers have no "how hard": the original has none, only on or off. Alone there are always computers, as in the original.
- Time Attack: everyone from the fifth start, three stars, no computers, items or handicap; no record table (mini_ranking) and no ghost (game 1 has a ghost picture, rac_ghost, but no ghost in its race code).
- Grand Prix: the six tracks with the original's laps, 10/7/3/1 points (10 to 1 for more than four racers). The points table between rounds is the results list with points; no separate standings sheet.
- Game 2's race ends in the prize-giving (commend); game 1's still shows the results over its podium. Time attack ranks in this machine's records (records.cpp); out of them it goes to the menu, as there is no ranking screen.
- Racers joining mid-race start level with the last one still going; leaving hands the ball to the computer, or takes it out when computers are off. Not tried with two games on loopback yet.
- The fly-by before the start is ours (the original cuts straight to behind the racers); the intro is 150 steps instead of 90.
- The results camera looks at the podium from where everyone fits (ours); racers 5 to 8 float in a row beside the four stands.
- Split screen: the HUD is laid out per half and quarter as the original's; the map stays the one-player one, made smaller.
- Racers 5 to 8 have no badge or place picture of their own on the disc: plain letters, and the first four's map arrows again.
- The monkeys' READY motion is the usual standing one; hit by a bomb or a peel they tumble as from any hit.
- Items have no shadow; the speed plates' push has no sparks.

## Rush and Race (src/world/rush.cpp, multi.cpp, src/screens/rush_hud.cpp, rush_show.cpp)

Picked after the course (Original, Rush, Race). The leader's Game options change it at once: a stage in play starts again the new way; one already decided (or a bonus floor) plays out, and the next stage is the new way. Rush's points and Race's floors won are never added together: switching between them starts the course's standings again (Rush::scored).

- The standings (rush_show.cpp) are the kit's wood: a plank a row, one for the columns' names, a wooden box per monkey with the
  ranking's garden behind the monkeys (sunk into their scene). The board in play (rush_hud.cpp draw_line) is still the
  ranking's mini bar tinted dark, not the wood; Monkey Race's results still have no backing (see Monkey Race).

- Multi ball (Rules page: 3, 6 or 10 monkeys, triangle or chained train) is only in Rush and Race. The train's links aren't drawn; nothing stops a player's own balls passing through each other unless Balls bump is on.
- Multi ball's lead monkey (lead_ball, world/step.cpp): the camera, the tilt, the minimap and a retry go by the first
  monkey still up, else the first in the goal, else the last to fall. FALL OUT (the flash and the voice) comes once,
  with the herd's last fall. netsoak --attack flows plays it alone (both games' Challenge, Practice from All stages,
  Story; 1, 3, 6, 10 and the train; retry at once, later or never).
- Game 1's Expert ending with no round floor in the ring (the owner, on his GPU): not seen on lavapipe, where
  STAGE_FLOOR and the paradise's pit floor both draw (fidelity/game1.md, the ending, ending3). Needs a look on a
  real GPU.
- With multi ball every monkey's arrival is scored as it comes, so a try that brings in several can set off several high score moments in a row.
- A stage nobody makes ends after three of its own clocks; the clock shows for the last minute. Race has no other clock.
- Bonus floors are played as the original's bonus floor (no points); a warp goal warps by the stage winner's best try, not shown until the standings.
- Rush with friends goes on to the Extra course after Beginner, Advanced and Expert, as nothing is lost.
- A high score's praises (16 words, each with an announcer line) take turns; the lines were picked by name, not listened to.
- Only the leader's A goes on from the standings.
- A nudge's sound is the pause menu's cursor blip (sound_pause_cursor), picked by name, not listened to. Nudges were seen in a capture with two local players (a throwaway that sent the command); never sent from a second machine's pause menu.
- The goal's own 3D clock reads 000:00 before the first goal.

## Monkey Golf (game 1)

`openmkb --golf N` starts on hole N; the party games menu has it, with 18 / front 9 / back 9 and all at once or taking
turns. Missing or rough:

- The HUD is the original's panels from the disc where it puts them (shot and par, cup distance and height, hole
  plate with the 3D map of the hole, the shot panel with face, club word and banana bar, the score card with its
  band and placing badges). Not yet: the club picker's roll between clubs, the face rocking with the ball's speed,
  the 3D aim arrow, the flag in the cup and the other players' ball decals (minigameGma models 30, 10+hole, 2-9),
  free look's distance readout (golf_draw_distance), the name plate and text plate. Places 5th-8th are words, the
  disc's badges stop at 4th; tags 5P-8P are letters in the ball's colour. Hole names: none on the disc; HOLE n.
- More than 4 players on an 18-hole round: one card, the nine being played, with its sum and the total (two cards
  of 8 rows don't fit 480 lines).
- The club is drawn on every swing, not only from the tee as DRAW_CLUB does; its turns follow our motion indices
  (aim = backswing, wind-up = downswing), which may not be the original's order.
- Game 2 goes from the last card straight to the prize-giving on hole 18's stage (golf_load_results_stage), whichever nine.
  Over 18 holes the totals rank in this machine's records and the round ends on the ranking (name_entry2_party.cpp). Alone over 9 holes or in match play (misc9): over par it goes white over a second and to the
  menu; at or under par the screen goes white, then hole 18's stage comes in from white with the monkey's ball over
  the start, camera 19 in front of it, song 0x44 and golf_draw_round_end's box (EVEN PAR / UNDER PAR and its three
  lines); A after two seconds goes white and to the menu (states 0x20000/0x40000). The box is common's
  menu_kiwaku (0x44) in nine slices, the lines font 3 squeezed, the monkey takes hudApeMotions' celebrations
  (ours picks by the step, not rand()), the name plate under it (misc13). EVEN PAR and over par were captured (polish14): the box, lines, EVEN PAR and the plate match golf_draw_round_end and golf_draw_name_plate's places, sizes, words and colours on a wide window; nothing changed. Over par the card is gone while it goes white (polish15); the original is in state 0x2000 then, which draws only golf_load_results_stage's (hole 18's) background, apes and effects, not its stage; since polish16 ours draws only the background and the apes then too (view.cpp golf_leaving2), with the last hole's background (all 18 holes have the golf one). `--end-at` on `--golf2 N` past hole 1 ends such a short round, player 1 one under.
- Match play (golfSettings mode 1, two players hole by hole) and the 27-or-under bonus scene aren't there; stroke play only.
- The hole-in-one replay (game 1) plays alone and taking turns, not all at once (ours by design). Its BEHIND_BALL
  quarter uses our flight camera's chase (no aim spring, golf_camera_behind_ball's r4); A's SoundIcsReq voice stop isn't
  ported. A holed ball bobs, then flies off up spinning (sound 0x126) at golf_ball_holed's wait (540, 240, 240: a hole
  in one and a par never fly in the hold) and the camera stays and looks at it.
- Free look's bounds are a circle round the tee and cup, not the stage's bound sphere. Hole 5's distance along its path
  (golf_hole5_path_dist) isn't used. The cup height on the tee of holes 8, 15, 18 isn't the original's fixed number.
- The ambient birds (0xC3 at random) aren't played; the gauge loop's pitch and pan are guesses at SoundDop and SoundPan.

## Monkey Bowling (game 1)

`openmkb --bowling` (`--bowling-challenge` for the ten patterns, `--turns` to take turns). Seen working: a whole ten frames to the end card, results and the menu; strike, DOUBLE, TURKEY, PUNCH OUT on the tenth's third ball, spare, a split, a gutter MISS; the strike replay; the challenge from the party menu's options page, its picker, CLEAR, TRY AGAIN and GAME OVER; 4 at one machine; 8 over loopback, the second machine leaving mid-game; all at once switched to taking turns mid-game from the pause menu's Rules.

- Game 2's results end in the prize-giving (commend_games.cpp) with bowl_camera_results' camera and the fireworks
  (view/commend_fireworks.cpp, mini_bowling_4.c): stepped by each machine from its own seed, so two machines see
  different rockets. The scores rank in this machine's records (Normal, 9 pins, Special 1-3 tables) and the game ends
  on the ranking (name_entry2_party.cpp); with more than one player each types their own name at once. Strike mode and the challenge (types 18, 19) aren't there.
- The roll banners sit 30 lower than the original's so their drop never crosses the card.
- Taking turns back to all at once mid-game, and the 8-row end card, not looked at (the same code paths as what was).
- Not seen at a UI scale other than 1: the power gauge grows as one about the bottom middle, the rest by corners or the middle.
- Spin: L and R are buttons, so a press counts as a full trigger (0.05 a step).
- The pinsetter's lift height and sweep bar come from the stage's anim groups 1 and 2; not checked against the original by eye.
- Camera field of view stays the player's; the original changes it per view. Pins don't show in the lane's reflection.
- The result fanfares don't fade the music; the rolling and gauge sounds have no pan or doppler.
- Monkey reactions use the goal and sad motions with the original's numbers; the original's group 14 (holding the ball) is not there, though the little ball is in the hand.

## Monkey Fight (game 1)

`openmkb --fight [--fighters 4|6|8]`. The party games menu has its row and the leader's options page (rounds to win, round time, stage, computer players); mid-fight the pause menu's Rules opens the same options (time and stage from the next round, computers from the next match).

- One shared view at a machine, never split: up to four fighters it is the original's arena camera; with more it comes closer (src/view/fight_framing.cpp): every player at this machine always in view, the others nearest first while it stays within 24 units. It only moves the eye, so the sticks steer the same for everyone. Split screen was weighed and left out: the original is one shared screen and a couch wants to see who is coming.
- Markers sit just in front of the camera (the original's way): ours bigger and in front, others stacked above when they would cover each other, off-screen ones at the edge pointing out. Hidden at the round's end once the winners' words come, and in the results.
- With more than four, places 5-8 start halfway between the original four; the box lists use the 4-player rows; the panels shrink into one row.
- Missing: the bell overlay and its venetian blinds (mini_fight_12.c: minigame models 0x3D-0x3F, needs the minigame GMA), KACHI ZARU frames on the win cards, the glove punching the winner camera, the revival star's ring of twelve, game 2's results podium uses the commend camera only, stage 3's panel floor (unused in the original's matches too).
- Box spin is a random kick, not the original's spin from the sliding speed; boxes settle flat by a made-up pull. The arm is a bent line of springs, not the original's spring chain (fight_arm_update).
- Computers are given random monkeys; their pads are written into their Player's input.
- The sounds have not been listened to; 0xD8xx ids are played as their low byte.

## Monkey Billiards (game 1)

`openmkb --billiards` (`--billiards-together` for everyone at once). The party games menu has it, with its options page
(racks, the computer's level, taking turns or everyone at once); the leader's Rules page switches the way mid-game, from
the next shot. Seen working: the break, the physics (a straight pot checked against the original's numbers by hand),
the computer's turn, a rack won, the racks table and the results, two players at once in split view.

- No lag: side one breaks the first rack. The original's lag (bil_lag, states 8-11) isn't there.
- Only the cue ball has a monkey; the original has one in every ball (bil_make_apes), half clear. The numbered balls are drawn
  solid because they are empty. No monkey holds the cue (model 0 on the hand bone); the cue lies behind the ball.
- No replay of the winning shot (mini_billiards_5.c), no confetti, no challenge box, no CPU ladder, no rankings or "Your
  LEVEL"; the results are a table of balls, 9s and fouls.
- The computer pots straight only: no banks, combinations or safeties (bil_cpu_plan_shot's other kinds); its ball in hand
  spot is simpler than bil_cpu_place_cue_ball. It turns its aim directly, not through a stick.
- The cameras are ours, after the original's: behind the ball, from above (48 up, not 91: our view is wider), along the
  shot from round the table; bil_camera_func's fitting isn't ported. The room's ceiling is white (stage 180's background).
- The spin sight is the disc's picture with a dot, not the original's 3D ball; the guide line is the bowling dashes and the
  target ring, not bil_draw's bars. Ball numbers over the balls (X) and the mini table aren't there.
- Sounds not listened to: the table clicks by impact, the announcer's pocket and trick lines, the fanfares are picked by
  name. The voice queue's delays (bil_queue_voice) aren't kept: lines play at once.
- All at once: each pocketed ball scores for whoever's shot moved it last (2 for the 9), a cue ball down loses one; a rack
  ends when the 9 or every numbered ball is down. Everyone has 30 seconds to aim, then whoever has shot goes.

## QA queue (coordinator, 2026-12-08)

- Before strangers can join or invade: a per-peer secret on the wire so nobody can take another machine's seats by
  sending its identity (menus report); floats_are_fair to cover golf, bowling, fight, story, race floats.
- UI size 150% and 200%: the GO banner overlaps the clock.

## Scoreboards (boards, 2026-12-08)

How it works: `src/world/replay.hpp` (a run alone kept as its start and its pads), `src/replays.cpp` (recording,
the user folder's `replays/STAGE/BOARD.last.rpl` and `.best.rpl`, sending, watching), `src/screens/page_boards.cpp`
(Options > Leaderboards), `server/boards/` (the service, its checker `openmkb_replay`, install.py). Deployed 2026-12-09 on the dev VPS
(owner OK): /openmkb-boards/ on our server, 127.0.0.1:8799 behind its nginx site
(a file of its own, not a link), discs in /opt/openmkb-boards/discs, checker for sim 526b2cab5a1d35e5.
Captures never send (no
OPENMKB_BOARDS_URL), and scripted runs aren't kept as replays, so the first real check is a run played by hand.

- Only runs alone are kept and ranked; a party's runs aren't (other balls and shared tilts change them).
- Seen working: stage times (game 1 and 2, Original and Rush give the same time, 1 and 3 monkeys, chained), a course
  that ended in game over (before lives went), Golf's 18 holes. Built but never seen to the end by a script: Target, Bowling, Race and
  Fight boards, and a course to its results screen.
- Course boards are Original only, from floor 1, and end where the course does (results, or on into its
  Extra). Story is on no board. Extra courses have stage boards only. They rank by score and show each run's falls
  (the service's `falls` column, added to an old database when it starts; tried on a scratch database, not deployed).
- Fall out and the boards: a stage's time is counted per try and a course ranks by score (each floor's clock starts
  again after a fall), so the Fall out pick changes neither and they share boards. A Monkey Race's time runs through a
  fall's wait, so race boards are split by it (`.f1` Fast, `.f2` Instant after the name; Original keeps the plain
  name), and the page lists the races for this machine's own Fall out.
- Invasions: a retry while an invader is there is a fall, for the invasion too (a host's retry is the invader's win,
  the invader's the hosts'), so nobody dodges a loss by retrying. RunStart carries the bot invader setting (replay
  magic 2: older .rpl files are refused), so every run plays back the same; a stage try an invader (bot or real) came
  into isn't ranked, and neither is a course one came into: "Invaded, not ranked" shows when that try reaches the
  goal (a course's at its end). A real invader's pads aren't in the run, so a run they come into is let go whole,
  with that line. The boards' checker (`server/boards`, `install.py`) needs rebuilding for this build.
- All stages (stagelist, 2026-12-09): `src/screens/page_stages.cpp` (three pages: courses and Story worlds, a
  course's stages, a stage), `src/local_runs.cpp` (each board's ten best runs here, `replays/STAGE/BOARD/SCORE.WHEN.rpl`,
  the score and time in the name so a table is read without opening files). The Play row sends the leader's
  `play_stage` command (any floor of any course, Story's too, as Practice); the step that takes it already steps the
  stage, so that step is the run's first, kept without the command (`run_played`). Replays carry Practice (magic 3: a
  Practice session's best try is its time; before, a Practice run whose best wasn't its first try didn't play back the
  same and was let go). Story's stages now have stage boards (`s2-STAGE`), from Story and from the list.
  The leader's `reached` command no longer ends a run (it came on the first step of a capture with a saved user folder).
  Scripted runs were kept all along, into the capture's throwaway user folder; `OPENMKB_CAPTURE_HOME=DIR
  scripts/capture.sh` keeps one between captures, so a script can make kept runs. The boards' service took only
  replay format 1 ("not a replay" for every run since format 2): it now takes any and leaves the rest to the checker;
  the deployed one needs this server.py. Seen against a local service (127.0.0.1, scratch database): both games'
  lists, a Story-only stage played from its page, a Practice run kept, sent and ranked, the page back after Stage
  select, an online row watched, at UI 70% and 3840x2160 at 150%.
  Not done: the rows show the board for the party's Monkeys rule (1, 2, chained...) with no way to pick another
  there; the lists read only this build's runs (each sim has its own folder, as the boards do); stage2_name reads its
  file from the disc on the main thread the first time.
- Not built: the friends filter, a board list from the service on the page (the party boards are a fixed list of the
  first rules), the original's NEW RECORD moment (the line is plain words).
- The HTTP has the room service's 4 second limit: an hour-long course's replay may not get there on a slow line.
- Boards by epoch, not build (boardskeep, 2026-12-17). Before, runs were ranked per sim hash, so every build that
  touched the world opened empty boards ("this build has no boards yet"). Now:
  - **Stage hash** (`cmake/stage_files.cmake` says what is in and why, `cmake/stage_hash.cmake` makes it, generated
    `stage_hash.hpp`): a hash of stage play alone, the sources a ranked run goes through from its RunStart to its end.
    Menus, options, name entry, the ending and staff rolls, Story saves and tallies, play points, the podium, the
    theatre, cutscenes, src/formats and the seven party games with no boards are out; so are the parts of world.hpp
    between `// stage-hash: off` and `// stage-hash: on` (menu pages, World's fields for those). Comments, blank
    lines, indents and spaces beside brackets, commas and operators don't count. A run now ends as game 1's ending,
    a staff roll or a name entry starts (its time or score already made), so none of those is in a replay. The full
    `sim_hash` stays for the netcode's same-build check. Over the history since sim hashes began, 278 sims were 180
    stage hashes: stage play itself changes often while it is being worked on, which is why boards don't go by it.
  - **Physics epoch** (`src/world/physics_epoch.hpp`, now 1): the boards are kept by board and epoch. All runs under
    one epoch share a board for good, whichever build sent them. Only the owner bumps it, and only when ranked play
    changes so much old and new can't stand together; a bump opens empty boards.
  - **The service** keeps a checker per stage hash (`verifiers/STAGE/openmkb_replay`; the 0.1.0 one stays in
    `verifiers/526b2cab5a1d35e5/`, `OLD_CHECKERS` in server.py giving its stage hash `0892f688895d0fd9` and epoch 1).
    A replay (format 4) carries its stage hash and epoch after the sim hash; it is checked by a checker with its
    stage hash (older formats: its sim's). With none installed yet it is held (`pending`), answered "submitted,
    being checked" (the game shows "Submitted, being checked"), and checked and ranked once the checker comes
    (install.py restarts the service; it also looks again every 5 minutes). The database moves itself on start:
    runs of sim 526b2cab5a1d35e5 become epoch 1 runs on their boards.
  - **Watching**: a replay plays here if its stage hash is this build's; if not, "That run was recorded on another
    version of the physics". Format 3 replays (no stage hash) play if their build's stage play is this one's
    (`src/world/replay_old.cpp`: of every old build, only main at 3b4ce89, sim fbed3a924680f8cb, has it).
  - **Local runs** are kept under the stage hash. On start the game copies the folders of old builds that share
    this build's stage play (`replays/SIM/`) into `replays/STAGE/`, never moving or deleting, and writes what it
    copied to `replays/STAGE/gathered.txt` (`gather_old_runs`).
  - Each new stage hash still needs its checker installed (`install.py`) before its runs are ranked; until then
    they wait, nothing is lost and no board empties.

## Invasions

Invade on the first menu, Allow invasions in the party's Rules page, `--invade ADDRESS` for captures. The sounds are
ours, CC0 Freesound pieces layered with synthesis by `tools/invade_sounds.py`, in `assets/sounds/invade` (its CREDITS.txt).

- The room list: a host's room says `invadable` and `in_game` in its game_config, and Invade asks the browser with
  `&invadable=1` and keeps rooms whose entry has `"invadable": true`. The room service's browser doesn't pass that
  through yet, so Invade finds nobody until it does. Never tried against the real service.
- Courses: the invader drops in at the start. A host falling off is the invader's win, the invader falling off or a
  host reaching a goal (or the stage ending) is the hosts'. No boxing glove on courses (there isn't one there yet).
- Party games: the invader joins as an extra player and the winner is read off the game's own standings at its
  results. Whether each game lets a player in mid-game (Fight's fighters, Bowling's lanes) hasn't been checked; only
  courses have been played through.
- The phantom has no dark outline: it is a red tint, see-through, with a throbbing red glow and red mist.
- Bot invaders (src/world/invade.cpp plan_bot_invader, src/world/invade_brain.cpp): courses only; in party games
  a bot never comes. The bot takes the last free player place; a joiner who is given that place sends it home at once
  (no dissolve). Replays carry the setting (above, Scoreboards).
  `--bot-invader yes` (every stage, soon after it starts) and `--host-bot N` (a capture-only host who roams, turns its
  camera to the invader and sees N charges in 100 coming) are for captures.
- The bot is tuned on Advanced 3 (a wide ring with a hole in it); on stages with narrow paths or a goal on another
  level it mostly circles (followups agent, 2026-12-08: not started, ran out of budget).
- The cards follow Settings::ui_scale up to 125% (past 100% their words grow taller, not wider), the low place kept
  on the screen; friends' views and the watching bar step aside while an end card is up. Seen at 100% and 200% on a
  16:9 window, not at 4:3. At 200% the stage's own FALL OUT is wider than the gap to a friend's view. The loser's card (YOU DIED) sits under
  the middle, so it never covers the stage's FALL OUT or TIME OVER; so does any card while a goal's words are up.

## Sanity pass (sanity, 2026-12-08)

Played on keys, mouse and a scripted pad through an SDL event driver (captures in the sanity agent's scratch).
Fixed on the branch: closing a page used to wait for every pad bit to be up, and Camera mouse mode (or Right stick
camera) holds the look bit always, so after any pause the ball never moved again (the WASD report); the pointer put
back after the mouse is let go picked the pause row under it (Enter on a fresh pause opened Party); Tilt and Bowling
ball needed a click before the mouse did anything; Quick retry is Off/Fast/Instant; Flick mouse mode; pause Retry;
menus have their own keys (Q/E tabs, Space/Enter take, Esc/Backspace/right click back).

Second pass (sanity2, 2026-12-08) fixed: arrow taps step menus at once (the stick keys reach menus as d-pad
bits, not the ramped stick); the mouse's tilt is straight (the original's stick curve was applied once, as to pads,
but a mouse rests where it is put: 0.64 is now 38 of 60, full is 60); value rows and party games' option rows are laid
out by measured width; the Keys and Controller buttons pages show no value arrows; generic pads' A/B/X/Y are coloured
and bigger where lit; the first page's small planks are as wide as their words, Invade (and Invasions) has GonGon's
face; party news sits above every page's top plank; party games' pause menus have Retry (the leader starts the game
over, as the originals' Race and Bowling challenge did; the retry button acts in no party game); after a replay the
pages under the Leaderboards come back; a title plank draws over a tall page's wood. Walked as a person: all six game
1 party games (options, start, pause, Game options, Retry, back to the menu), the Leaderboards (Q/E, watching my best,
back), hosting from the Party page and joining by address from a second process on loopback.

Still to do:
- Pause pages over a game: the footer's prompts sit over the dimmed HUD at the bottom (Fight's score strip shows
  either side of it).
- Not checked here: pad bumpers on the Leaderboards (no pads; the code reads L and R as tabs), the right stick click
  and held Y retry, the world's boards (no boards service in a capture), game 2's party games.


- QA 2026-12-08 (turn timer agent saw): Bowling's wide card numbers its frames wrong ("1 2 5 6 7 10 9"), and "1P is
  bowling" overlaps the wide card in the watcher's view.

## Monkey Dogfight and Monkey Soccer (game 2), first pass (2026-12-08)

- Dogfight's split-screen HUD is the original's layouts 0-4 (misc13 and party20, docs/fidelity/party.md batches 18
  and 19). The fourth quarter's live feed is the original's flyover (party21; its random is each machine's own). Layout 4's list box
  (draw_ui_box at 320, 417 with dogfightFlags 1, one player only) and the radar's 0.75 width on a wide TV are not
  drawn. The wide view's camera keeps our field of view (the original widens it, sub28.unk32 0x20B6).
- Dogfight: the flight model, computer pilots, guns, missiles with locks, items, the clock and Survival are ported
  (src/world/dogfight*.cpp); its effects and HUD pictures since batch 6 (docs/fidelity/party.md). Missing:
  the 3D sight, the fly-in and podium
  cameras. One round only, so at most one medal each (the original counts rounds won, unk5F). The medal by a
  computer's face in the list covers the face cell's corner, as the original places it (x - 3). CHANCE TIME is
  never on in the original (dogfightFlags 0x20 is set by nothing). The sight's box is measured in the plane's space, not on the screen.
  Results not yet seen in a capture (a 3 minute match is long on lavapipe).
- Soccer view and HUD: the arrows over the men people run (game 2's common.gma ARROW_1P..COM) draw as their dark
  backing only, the coloured face is missing (cull or draw order of its two shapes in the screen scene). The HUD's
  text uses our fonts in place of game 2's font 3 and 9; the penalties' results don't fade in. The camera's near-side
  hide flag, the skid marks and smoke, and the laundry, noren, table and parasol cloths are not ported (the goal nets
  are). Every seat sees the one original camera.
- Soccer world (src/world/soccer*.cpp) is mini_futsal.c's play and all its states: the computer's pad
  (futsal_cpu_pad and helpers, think time by level), VERSUSDISP, kickoff, play, REPLAY (the world holds it
  4 steps a recorded frame from 12 frames before the scorer's kick, at most 60; state.replay_angle and
  perform_angle are the world's picks), PERFORM, half time, the coin, PK_RESTART, PK, GAMEOVER, the
  tournament's VER_RESTART, COMMEND; the rules page (mode, time, penalties, computer, each team's monkeys,
  teams). Still ours or missing: no skid marks (pk_side is always the right, nobody mends marks, the
  tournament's losers walk off without them); the replay's length comes from the world's last kick frames,
  not the recording's 8-kick search; COMMEND is a wait for A (the ceremony with ranks is not drawn; with no
  person at all it ends after 10 s); a team's penalties are taken and kept by its first person's pad; the
  net's back is 17.25 (futsalNet.maxX); motion lengths are read (GameData::soccer) but capped at 63 frames
  and assumed to play one frame a step; the commentary's pitch is left out of its cue. Not seen in a
  capture: the tournament, golden-goal halves, a keeper's dive at a penalty by a person.

## Monkey Boat and Monkey Shot (boat agent, 2026-12-08)

`openmkb --boat N` / `--shot N` (course 1 to 3); both are on Party games with their options pages (Boat: mode, course,
laps, computers, items, handicap; Shot: course, auto reload). Seen: a boat race on Flower Garden Side from the push-off
to the results with 8 boats, a Shot ride with two sights. Not seen: Woody Arch River, Water Dragon Route, Shot's other
two courses, a grand prix, online.

- Boat (src/world/boat*.cpp): rowing, strokes, the current (with Water Dragon Route's fork), buoyancy, catch-up, the
  computers, the items (boxes that grow, drift down the course and toward boats, push apart, sink and blink out; fired
  things that grow, float, home after 0.2 s and burst on a boat, the stage or after 1 s), the vortex's whirlpool (4 s,
  sinks the water up to 3, pulls other boats round: boat_obst.c, boat_vortex.c), the torpedo's roll and the whale's two
  turns (fn_14_9A74) are the original's with the debug window's numbers. Ours or rough: the stage bump's
  bounce/friction (0.3/0.01), the water is the stage's 0x10 triangles plus boat_wave's sines (not the rebuilt wave
  triangles); the whirlpool's spirals ride the waves and the dip (src/view/boat_whirl.cpp: two added passes, one
  colour a triangle), and the water's grids sink with it (boat_water.cpp); a box drifts to the nearest boat (the original measures ball 0 every time, so always player 1's);
  the oars' and boats' spray and the whale's water column are drawn (src/view/boat_splash.cpp), the wakes too (src/view/boat_wake.cpp); no item bursts, bomb burst, submarine parts or item icon (boat_effect.c, boat_item.c's particles), no per-group stage draw rules; boats 5-8 start a row behind the original four, points for places 5-8 are
  ours. No time attack, replay, course cameras or the 3-player fourth view. Sound (g2sound): no item-box-appears, whirlpool or river (stream_se) sounds yet,
  no 1P checkpoint TIME BONUS. The ape rows (src/view/apes_poses.cpp); the computer's boats row side to side like
  a player's (the original's fn_14_11298 has them pull both oars). The push-off stroke (FORCE_FIRE) is the view's:
  the original pushes the boat off when that stroke's oar dips, ours pushes every boat at GO. The boat is BALL_COLOR with
  ball_colors on its parts 1/3/5 (no ball env map). HUD: the map's dots follow the boat, not its point on the course;
  no GP points banner, no retire banner.
- Boat against Dolphin (boat branch, 2026-12-17; Dolphin by menu_start_boat's pokes, scratch wavy/dolphin/boat.py,
  Flower Garden Side alone; ours `--boat 1 --aspect 4:3`, the same moment is Dolphin's field less 284, the load):
  done: each course its own laps (boatDefaultLaps 4, 2, 1, read from mkb2.main_loop.rel .data 0x65970; 1 to 50 on
  the options page, which hides it on Water Dragon Route and in a grand prix, which rows the defaults); racing
  alone the clock (boat_course.c: 80, 80, 70 s; a lap or a mark (boatCourse2/3Marks) adds 40, 25, 20, at most
  600; home it stops; at 0 the race is over); the start is boat_ready's 3 s (the course's name from 0.5 s for
  2.1 s, unfolding, wobbling, folding: fn_14_19A14) then boat_go's 3, 2, 1 in font 9 (fn_14_1A6EC) with GO 10
  frames early, the beeps on each second's last frame; the HUD is boat_hud.c's: LAP in font 4 and n:laps in 0x78,
  the lap plates (0xE25; alone the last five, else this lap's in a whole-width view), the clock (0xE15, font
  0x6E), 1P (font 0x71) and the place (font 0x70, its colour), mph (0xE23, font 0x72, |vel|), the oar bars
  (0xE2D/0xE32 frames, 0xE31/0xE33 fills from the middle, 224 wide), TIME BONUS (0xE22, 1.5, blinking) and FINAL
  LAP over it alone, the lap's time popup only with more players; the race camera is fn_14_ED00's chase. Matched
  in Dolphin at fields 600 and 1200 (clock 080/070, lap 00'09"26, 12 mph at both). Wire 108.
  Ours or rough: the oar bar's fill comes from the stroke's timer, not kept between strokes (fn_14_1BF00's fall
  after the other oar's stroke; its flags2 8 case not read), TIME BONUS beeps 0x270 on its first six blinks (fn_14_19DB0;
  not listened to); the 0x3E1/0x3E5 bar-full sounds are behind the debug draw flag 0x80000 (drawFlags2, read 0
  in Dolphin's race), so they stay out; the course name has its black border (textdraw_set_border; font style 2,
  which goes to the sprite's sprno, is not read); the chase camera's turn toward
  the side the boat drifted to (pathT1/T2 lines) and the stage ray under the eye are left out (the water height
  only), the look height is 1 in split views too (the original's 0.7 when its viewport is half high: that is how
  one machine splits its screen, which World doesn't know). The COM tags far ahead look like Dolphin's at field 1200
  on all three courses (2026-12-17, boatwater); the near ones at the view's bottom edge weren't matched. Not
  checked yet: the boats' and monkeys' look, the finish, results, sounds
  beyond the start. The water is in (boat_water.cpp, 2026-12-17): blue with the white streaks on all three courses.
- Shot (src/world/shot*.cpp, src/view/shot_view.cpp, src/stage/shot_data.cpp): the ride (the stage's 0x78 eye/look
  paths over 3 minutes), sights with the original's speed-up and push-apart, the gun (6 + 194, the 5-frame wait, the
  48-frame reload that B/L speeds up, hammering A for 50 more), lock-on, shots that fly 3 to 5 frames in the camera's
  space and meet the targets' spheres. The waves are the original's, read from mkb2.shooting.rel with its relocations
  (225 paths, 162 spawn lists, 121/173/94 waves): every flyer's path, facing, kick, fire track and muzzle, their
  bullets homing on the players, the falling item balls, ALIEN wandering and splitting, items (wide sight, x2, 18
  bullets, stop watch, 30 spare, a life every 10 hits in a row), five lives with the second's grace, GAME OVER when
  all are gone. The models are each course's m_gun2_N.gma by name, with the pieces flying off. The mouse aims: on
  Shot the mouse isn't held and PadInput::aim_x/aim_y (button_aim) put the sight where it points. Items can be turned
  off on the options page (the original's flag).
  The bosses (src/world/shot_boss*.cpp, shot_skeleton.cpp, src/view/shot_boss_view.cpp; shotboss agent): five seconds
  after the ride, kumo, tako or the lion on its skeleton (ape/kumo.skl, tako.skl, lion.skl and their _test.mta; the
  joint tables read from the rel's .data), its states, salvos, shots flying at a player (with his sight on them), weak
  points with their lives by the number of players, the shots that bounce off its body, its camera modes, its death
  and STAGE CLEAR five seconds after; WARNING from 174 s. Seen: a whole Jungle Wars ride to the spider and its death
  (with a capture-only aim helper since removed); tako and the lion fought part way. The skeleton is posed in the
  world each step with our trig (pose_boss), so the hit spheres sit on the bones as drawn; the blend away from the
  motion before poses that motion at the frame it left (the original keeps the bones' turns). DOM is on dom.skl with
  KAMAE, SHOT and JUST_DEAD (its second look between 114 and 135 s), stepped by the view.
  Missing or ours: of shooting_effect.c, the boss's flashes, fire and dying smoke (sh_flash/sh_fire/sh_smoke,
  ET_TMP001-003), tako's arm chips, the full-screen flash and glare (sh_draw_flash, sh_draw_glare), the lion's
  tail-blink wave flash at 176 s; the score doesn't wait for its pop-up to land (unk188), the gun's hits on the
  stage and its flowers (sh_gun_hit_stage, with their bursts and flower items) aren't ported; sparks start their
  trail at their spawn (the original's first frames reach back to 0,0,0). Dust is never made in the original. The lion flying by during the ride (sh_draw_leo_intro); tako's death spiral doesn't
  meet the stage's walls; leo's light pool and tako's light group; the boss shot marks are lines, not the sight
  picture; no boss gauge (the original has none); the goal's camera and the monkeys' poses on STAGE CLEAR, GAME
  OVER and the results; the commend and the ranking (shooting_mode.c
  SH_STATE_COMMEND, SH_STATE_RANKING); UFO has no model (the original's too); the pieces are worked out in the view
  from the last shot's push (not kept in the world); the kick's turn eases home instead of a quaternion slerp; the
  HUD's own pictures; bullet targets past 4 players are ours; the boss's shots aim at spots for up to 4 players.


## Monkey Baseball (game 2: src/world/baseball*.cpp, src/view/baseball_view.cpp, src/screens/baseball_hud.cpp)

- The bat is the original's sweep (bb_bat_check_ball) through the swing's path worked out at load
  (src/stage/bat_swing.cpp: bone 2 of `<chara>_bball.mta` unblended, so the blend into the swing isn't in it).
  The batter's other motions are the world's phases (no stance step that waits for its motion's end); its walk
  doesn't turn the ape (bb_ape_thread's walking turn).
- The ball rolls on the banana stadium's own collision (bbstage.c's bananaStadium, read from mkb2.baseball.rel with its
  relocations), its fixed part only: the jump boards (groups 1-7) are still our boxes, the home run is our fence line
  (bb_is_over_fence's shape is not ported); the pockets are rectangles over the stadium's real holes.
- The pocket signs change with the draw (bb_signs_show). The computer plays bb_cpu.c's scripts through its side's
  pad (src/world/baseball_cpu.cpp); its batter's stance is one step (the original's lasts the lift-the-bat motion).
- The draw (src/world/baseball_lot.cpp, view in baseball_view.cpp draw_baseball_wheel) is bb_intro.c's bb_lot_*
  and bb_obj.c's bb_wheel_*: the shuffled fields, the arrow's turn and slow-down onto a field picked at the press
  (fields 1-3 never come up, as in the original: the degrees are kept in a byte), the computer's stop 11 steps
  after A is allowed, the camera's flight (bbLotEye/bbLotTarget from mkb2.baseball.rel) and the 30-step fades.
  Left: ours waits at most 600 steps for anyone's A after the result (the original waits for A); the monkey in
  the middle is the batter's ball (ball 1) and turns a little as it drops; the other balls are only hidden by the
  view through the draw (the world keeps them on the field); the glass over the monkey is darker than Dolphin's.
- No title, team draw, runners running, home-run and pocket cameras, ending show or podium; the monkey dome is
  missing too (the banana stadium always). The apes' motions (src/view/apes_poses.cpp) are picked from the world's
  phases, not bb_batter.c's steps.
  Fielders' mitts (bb_mitt_main) aren't drawn.
- Sound: no title song (bbl_op), no night stadium song (bbl_n1), no results voices (87/88/83/84/90) or podium poses,
  no pause sounds; the crowds' left and right are heard as one, in the middle. The COM side has no monkey of its own.
- Invaders: not read yet.
- HUD: bb_hud.c and bb_sprite.c are ported (src/screens/baseball_hud*.cpp), English only. Left: the runs come in
  60 steps apart, not as each runner reaches home (ours has no runners); the cup title
  (0x2E), the monkey dome's name, the Japanese count and called game aren't; 3P to 8P plates are words (the disc has
  1P, 2P and COM); A still skips a call after 30 steps (ours: the original's calls can't be skipped). The plate and
  face show the batter's own monkey (the original: the side's team, picked in its menu; its COM side had GONGON
  against 1P's AiAi). Ours has no teams: each person plays their monkey and the computer plays the empty seat's
  (AiAi). A monkey of the computer's own is a choice for the owner (world: the seat's monkey).
- Cameras (world: src/world/baseball.cpp step_camera). Ported: 0 behind the batter (the eye; see below), 2 the
  title, 5 the change (0, 7.3, -23 turned up 0x48D, a cut), 8 the draw's flight. Not ported (ours follows the
  ball from 4.5 back or keeps the batting view): 3 a strikeout (towards the pitcher), 4 and 13 an out (away from
  the ball; closer), 6 a home run (turns after the ball), 7 a hit (bbPocketViews: the pocket it went into, 30
  steps), 12, 14 and 16 the runners (none in ours), 10 the end from above the plate, 17 and 18 the line-up, 9
  still. The change waits for A in the original (ours: 120 steps, or A after 30).
- Batting camera: the eye (0, 2.6, 5) is the original's; ours looks at (0, 0.1, -10.5), 9.2 degrees down, the
  original's rot.x is -0x6F8 (9.8 degrees). The batter stands in the box on the right of the plate as the camera
  sees it; Dolphin's on the left.

## Monkey Tennis (game 2: src/world/tennis*.cpp, src/view/tennis_view.cpp, src/screens/tennis_hud.cpp)

- The swing is automatic once a shot is pressed and the ball comes within 1.0 of the monkey; the original tests five
  racket points of the animated racket (tn_ball_hit_player), dives, volleys and the smash mark aren't in.
- The toss is a made-up arc, not tn_ball_data.inc's keyed paths; the serve's frame 89 is step 59.
- No replays, umpire calls, close-up and circle cameras, cup, podium; tie-break ends don't change every
  six points. Lob is X, which has no prompt token. The far side's balls are sometimes not drawn.
- Sound: no score calls (love, fifteen, deuce, names), point/break/set point calls, body hits, dives, smash marks,
  winner poses or results voices.
- The court tour (tennis branch): the walkers turn at once (not tn_turn_step).
- HUD (tennishud): tn_sprite.c's messages are in (src/screens/tennis_hud*.cpp), but not the replay's REPLAY (23,
  no replays) or the cup's round (27, 28, no cup). With 3 or 4 a side the plates, points and boards show the
  first two of each side (the original has 4 places); 5P to 8P show as COM. A cut short by A (ours) brings the
  points up as the serve starts. Ours keeps GAME up through game_over before changing ends, and its games board
  is on for game_over's 200 steps (the original waits for A). The computer's monkey is the seat's (AiAi against
  1P's AiAi, where the original's COM was MeeMee in the sweep), so its plate says AIAI.

## Monkey Billiards 2, Bowling 2, Golf 2 (game 2), first pass (2026-12-08)

Game 1's code with a `Game game` in Billiards, Bowling and Golf (set from World::game by the party
games menu); `--billiards2` (with `--billiards-rule 0..4`, 4 the computer ladder), `--bowling2`, `--golf2 N`. Their own
menu items, game 2's table (stage 0xA0 and m_bill2.gma), lane (stage 0x9F, m_bowl2.gma's pins),
18 holes (stages 0xA1-0xB2) and songs (bili, bowling, golf, golf_view; hyosho for results).
- Billiards 2: the Rule option (9-ball, Japan 9-ball, rotation, 8-ball; src/world/billiards_rules2.cpp),
  the rack of 15, game 2's speed limit after a hit (also applied to game 1, which never reaches it).
  bowlbill2: a monkey curled in every numbered ball, the ball half clear (both games; the monkeys
  take turns as bil_make_apes, skipping the shooter's, but run as rolling monkey balls do: the
  original's indexed anim 1 isn't used, and shirts are all the first); game 2's HUD pictures by
  bmp_bil.tpl's names (Canvas::bil2), its 5x3 next-ball sheet, the ball row for racks of 15 (game
  2's kiwaku_mini2 is two rows high: it is stretched round three, not checked against the
  original). g2polish: eight-ball's called pocket (CueState::call: A on the 8 opens it, the first
  choice is the pocket most in line from the guide's second turn through the 8, the stick steps
  round all six, the 8 counts within 3 of it; a ring marks it), Japan nine-ball everyone for
  themselves at 20 points with computers in empty seats making four, points taken from every other
  player, the cue ball kept where it lies between racks and the winner shooting on, results by
  points; the CPU ladder (Rule: Ladder: eight-ball, Japan nine-ball, nine-ball, rotation; the
  players' side must win each round); keep_on_table (fn_6_11EB0) after the physics, re-spots and a
  turn's set-up; game 2's sound ids (audio/billiards_sounds2.cpp). Missing: the called pocket
  skips no pockets (the original skips ones off screen), the ladder's opponents' characters
  ({1,2,3,0}) and walk-in, its bonus fourth opponent (shell balls) and its "beaten" commend screen
  (ours: LADDER BEATEN over the results); the help texts; 0x38A plays with the shot rather than
  on the gauge's A; the monkeys' hit voices (0x17/0x18/0x1A, 0x5A-0x61) and the pocket "ooh"
  (0x3A..0x57) and the cheers; the called pocket and the ladder's later rounds were not reached
  in a capture (scripts can't play a rack out); all at once with game 2's rules is game 1's
  scoring with the key ball.
- Bowling 2 (bowlbill2): SPECIAL MODE (options page: Special Off / Level 1-3; `--bowling-special N`,
  `--bowling-frame N` for captures): frame n is lane shape n, as the original (shapes 11-14 are
  ported but, as there, no frame reaches them); game 2's lane contact (src/world/bowling_lane2.cpp:
  the shapes' heights, edges and moving frame, the oiled middle) for ball and pins; the lane mesh
  (st159 model 14) is cut into pieces of 256 vertices and moved by a bone each
  (src/view/bowling_view2.cpp); game 2's throw by monkey (bowlCharaParams) and curve with side spin,
  the snaking lane's tilt and aim camera; the rocket door over the pins (m_bowl2 model 0); the blue
  and yellow aim marks over the lane's bumps; the ball trail (BOW2_LOCUS, additive, a quad per
  segment so its alpha steps per segment; its texture scroll is approximate); the in-hand ball
  (m_bowl2 model 1); HUD pictures by bmp_bwl.tpl's names (Canvas::bowl2; score_lr, curve_aiai and the
  result pictures stay game 1's); game 2's sound ids (audio/bowling_sounds2.cpp). Missing: the
  lane's mirror pass (models 11, 16, 17: game 2's lane shows no reflection), the level unlock
  (all three levels are open) and "Now you can play level", 9 pins and Strike modes, game 2's HUD
  layout (game 1's positions with game 2's pictures), a hit pin below y -5 being removed, the
  ride and gutter cameras, the monkey's rolling noises (0x5A-0x61) and the spin dial's 0x9C.
- Golf 2 (g2six-b2): par per hole, the caddie's club by distance and lie, 15 clubs, the lie's cut,
  gravity 0.0109; the gauge is game 2's 160-step triangle with two presses (power, then the accuracy
  window from accuracyTable; putters and the green take one), a miss bends and shortens the shot as
  golf_main does, a perfect full shot goes 1.1x with NICE SHOT and its sounds; the stick curves the
  shot while the gauge runs (aimX/aimY); wind per hole (shown in mph with an arrow); the air drag,
  the curve and the wind in flight; the ground's friction by lie (green pulled at the cup, rough,
  bunker, fairway by how steeply it lands); the flight camera stands ahead of a lofted ball to one
  side (golf_camera_func 4) and the cup view waits till it is down; match play (Play: Stroke/Match on
  the options page, two players: holes won, decided when the lead beats the holes left, O/-/X and
  UP/EVEN/DOWN on the card, MATCH PLAY band); the card's par row (each hole's par and the nine's
  sum in red); yards (feet on the green) in game 2's units with one decimal; the HUD's pictures are
  bmp_glf2.tpl (Canvas::golf2 remaps bank_glf), the shot panel is game 2's (lie ring, club name,
  carry, kind bar, accuracy window, both gauge marks); game 2's sound ids (audio/golf_sounds2.cpp).
  Missing: the shot preview's dots are traced (trace_shot2) and handed to the scene but don't show
  in a capture yet (src/view/golf_view.cpp draw_golf_path: not found why); the ball trail and swing
  ribbon, the screen ripple / tile flip / flash nice-shot effects, the green's grid; the 3D wind
  arrow (a 2D arrow stands in); match play's "if you put this in" flags, nP WINS banner, the
  clinching hole-out and the first-to-N box; the per-character grips and scene 15 swing motions; the
  surface bounce sounds (0x365-0x367), the ambient birds; game 2's corner map isn't drawn (game 1's
  is skipped for game 2). Bowling 2 and Billiards 2 were not reached by g2six-b2 (still as below).

## Monkey Race 2, Fight 2, Target 2 (g2six-a, 2026-12-08)

Game 1's code with a `Game game` in `Race`, `Fight` and `Target`, set from `World::game` when the party games grid picks
the game 2 disc; `--race2 N`, `--fight2`, `--target2`. Research notes: the SMB2 decomp docs/units/mini_race*.md,
mini_fight2_*.md, mini_pilot*.md, item_pilot.md.

- Race 2 has game 2's six tracks (src/world/race_courses2.cpp: stages, laps, clocks, CPU guides with a lead of 5, skip
  zones as gaps, podium spot), its eight starts (parse_stage2 copies `stage.starts` into `race.starts`), its songs
  (65/69/73) and `sound2` ids. Still game 1's: the items (game 2 has dash, banana, three shots, big ball, hunter
  missile, gravity bomb; boxes every 2.5 s plus three course boxes; rings clear hits), catch-up as drag (game 2 scales the
  push), no slipstream, no rocket start (game 2's points, 2 x (count - rank + 1), are in), intro length, the podium (game 2
  stands on its WINSTAGE_1ST..8TH models). Dash plates and rings of game 2 tracks aren't parsed. The HUD is game 1's
  pictures and layout (game 2's bank is in as `bank_rac2`, unused); no corner map (game 2's is a picture, rac_map_*);
  no track picture in the race menu (sel2_rac_map_131..136).
- Fight 2 (fight2, 2026-12-08) is game 2's: each monkey's glove kind (fightGloveStats, monkey % 5), the charged
  punch on B or R (levels every 24 steps, wind-up, 3x speed, kick back), the C stick punching, aim help, the metal
  item (heavier glove, its model and hit sound), items stopping at one, hit stop, the steering help, its KO scoring
  (10/20/5 to everyone else, credit >> 3 on a punch, no bump credit, +1 a landed punch), sudden death on any tie
  for first with the floor coming apart (setup 6), ring 2's three walls (life by players, flash, fall late, drop
  three items), ring 3's twelve panels (the panelSteps script, warnings, items, knocked off), box items from
  fight_random_item, m_fight2's gloves, metal gloves, arm and metal card, the clock (bmp_nml 0x50B/C/F), its sound
  ids (src/world/fight2_glove.cpp, fight2_ring.cpp). Still missing: the CPU's 36 numbers and its charge state (it
  plays game 1's brain and never charges), handicaps (no menu row; all 0), the sudden-death-only option, the
  balloons of ring 2, the walls' and panels' flash colours and the knocked-off panel flying away (in the world,
  not drawn), the charge flare and rings, hit-stop ring, trail and flying points effects, the HUD panels' swing,
  squash, handicap gauge and letterbox, the float camera at the round end, the gloves breaking apart, camera
  shake when a wall lands, the charge sound as a loop (plays once). Hit stop holds the ball where it was after the
  step rather than inside it. The "over 12 above the fall-out plane" sudden death test is left out (it reads as if it
  would end everyone at once; not checked against the rings' fall-out heights).
- Race 2 (race2, 2026-12-08): game 2's items are in as bits (src/world/race2_items.cpp): dash, banana,
  float/shape/throw shots (homing with game 2's turn limit, sliding along slopes), big ball (sends shots back),
  hunter missile (strikes everyone ahead in turn), gravity bomb; hits run side by side (wobble, float, shape,
  thrown, gravity, the missile's strike), shaken off by waggling the stick, ended by rings; boxes every 2.5 s
  by game 2's place table with its lucky draw, the three course boxes 10 units in; dash plates and rings read
  from the stage (Race2StagePaths); catch-up as push scale; slipstream; rocket start (stick back, then
  forward as GO comes; computers always). Podium on the WINSTAGE stands (positions read once from the stage
  models into race_courses2.cpp; the models drawn once you finish). HUD: game 2's item pictures, the corner
  map picture with an arrow per racer; the race menu shows sel2_rac_map. Sounds: game 2's ids through the
  cues. Still game 1's: the HUD's clock, lap, place, speed, wrong way, GOAL, results pictures and layout
  (game 2's bank has them: rac_time_*, rac_rap_*, rac_rank, rac_result_1st..8th, rac_reverse); the item
  effects (speed smoke, missile up/down, bomb shell, hit shells use game 1's cube/icosahedron models). The HUD needs
  game 2's fonts first (fontId 0x46, 0x47, 0x49, 0x4A, 0x4F in mini_race_5.c: none are in screens/text.hpp); its
  one-view layout: clock frame 0x725 top right (right - 16, 16) with seconds only, LAP at (16, 24), lap times from
  y 44, speed picture 0x714 at y 57 (+60 in one view), place (fn_10_1B7EC) top right, wrong way 0x71F in the middle
  40 above centre at 0.6, place pictures 0x728-0x72F; boxes
  pushing each other apart; intro length. A human
  holding items and the podium were not seen in a capture (scripts can't steer round a track).
- Fight 2 has game 2's three rings from its disc (143-145), a minute a round (the time row is hidden), boxes only in
  the jungle ring, its songs (56, 14, 27), `sound2` ids, and its HUD pictures (bmp_fgt2.tpl). Still game 1's: the
  gloves (game 2: per-monkey glove stats, charged punch, aim help, hit stop, +1 a landed punch, metal item, items
  stop at level 1), scoring (game 2: KO 10 or 20, handicap), sudden death on a tie, the walls and balloons of ring 2,
  the sinking panels of ring 3, the falling-floor sudden death, the clock picture, the CPU's 36 numbers, m_fight2.gma
  gloves and boxes (the boxes are game 1's and drop from game 1's jungle list). The white square on the jungle ring
  was a glove item card growing in white over 90 steps as game 1 does; game 2's cards (m_fight2 ITEM_BIG/LONG/VORTEX)
  start at their own size and grow in 39 steps, so they flash only a moment: fixed. +1 a landed punch is in.
- Target 2 is playable (g2six-a2): the start gates (balls held on TAR_ITA with no collision till step 240 while it
  rises and TAR_DOOR_L/R slide apart, with their sounds), its course items from pilot2RampItems/StageItems (bananas 1,
  bunches 10 that make for balls coming at them, score x, grip, stop; the multiplier is score x items + 1), m_tar2's
  bunch, ring, grip and stop models and common's CRASH_STAR for score x, game 2's pictures from bmp_tgt.tpl where it
  has one (in game 1's layout), the announcer, monkey and jingle bands 750/400(/200)/10, 6 rounds by default (the
  rounds row reads 3, 6, 9 for game 2 and stores 0 as 6). Course items are always on: the original has a setting
  (pilot2Settings.flags & 2) whose menu and default weren't checked.
- Target 2 has game 2's three stages (155-157) and sea, its flight numbers (turn rates, diagonals, lift, gravity,
  stall, levelling), wind, friction, sinking, bumps, no roulette and no held items, its song (60). Still missing: the
  multi-ball formation, the ramp drag of a rolling ball in the air, its camera (game 1's follows), its HUD layout
  (mini_pilot_4.c: per-viewport boxes, item row, FALL OUT drop, score popup "40 X 3", results panels), game 2's
  bubbles/splash models (m_tar2 has them), game 2's sound ids for bananas and voices beyond the gates and bands.

- Done (g2polish): a master limiter in audio_mix.cpp (-1 dBFS, 0.5 ms attack, 50 ms hold, 200 ms release, a soft
  knee to 0 dBFS; not listened to: captures have no sound card). Boat's box_appear (0x261), whale (0x283 + player
  till the spin ends, with the spout), whirl (0x278.. looped per whirlpool while it turns); burst has no sound in the
  original.
- Race 2's rocket start (g2polish): ROCKET POWER is 1.4 (main_loop .data 0x6576C), charge 4, input 2. unk336 is set
  to 10 five steps after GO (the window opens 6 before GO with a 12-step timer) and race2_ball_timers counts it down
  before race2_ball_physics, so the velocity is multiplied 9 times; ours counted after and multiplied 10 times. Balls
  start GO at rest (race2_ball_hold), as ours. Computers push straight along the start's heading (stage start_rot.y;
  the original each ball's rotY) while it lasts. Measured with the fix: computers go from 6 mph at the grant to about
  180 mph and ease off (150 mph 25 steps later); that is what the decomp's numbers give, so the burst is the original's.

## g2polish2 (2026-12-08)

- Game 2's fonts are in (src/screens/text.*, font2.cpp): font 3 (Font::text2, read from font/fnt_asc_24x24.bin
  into a built sheet, bank_font2; letters as the full-width Shift-JIS glyphs with g_some_avtext_array's kerning,
  always proportional; its button pictures (CMPR) are on the sheet but no code reaches them), 9 (asc2_72x64), 4 and
  5 (asc2_16x16, _flat, with font4CharWidths), Race's 0x46-0x4B and 0x4F, Target's 0x52-0x59 (named by size and
  use; the target ones are unused yet). Game 2's get_char_width / u_get_char_ratio for them.
- Race 2's HUD is game 2's (src/screens/race_hud2.cpp, layout shared in race_layout.hpp): clock (0x725, seconds,
  one view only), LAP n:laps in fonts 4 and 0x49, the last five laps' plates and times (one view) or this lap's
  (two), the 1P-4P badge (font 0x46; players 5-8 keep our badge) and the place digit (0x47) in the place colours,
  mph (0x714, font 0x4F), wrong way (0x71F: big and blinking 2 s, into the corner over 15 steps; split: middle,
  0.6), GOAL (0x703) with its flash, the place picture (0x728+) shrinking in, TOTAL TIME / RETIRE and the time,
  a grand prix's GET n POINTS! and TOTAL n POINTS; the countdown, ROUND and FINAL LAP in font 9; the standings
  (plates, place, COM/PLAYER n, points or time). Ours: the grand prix lines' timing after the first 20 steps is
  approximated (fn_10_1E46C not read); the standings scroll on by themselves after they settle (the original
  scrolls them with any human's stick; the HUD can't read pads); lbl_80198B34/B38 assumed 60. Not seen in a
  capture: GOAL, the place result, the standings, wrong way (scripts can't steer round a track).
- Target 2's flight camera (src/world/target_camera.cpp ride2, pilot2_camera_flight): rides on the monkey with
  Y and the C stick. Formations' distances and heights, START's look-at height, LANDED_START's side and the
  flyover are still game 1's. Target 2's HUD layout (mini_pilot_4.c) is not started.
- Soccer's HUD text is in fonts 3 and 9. Not done: the arrows over people's men (no arrow at all was seen in a
  one-player capture at 1500 steps, so the black face wasn't reached: check man_of in captures first).
- Not started: Bowling 2's 9 pins / Strike
  modes / ride and gutter cameras / HUD layout / reflection, Race 2's COM markers bunching at the start (they are
  race_view.cpp draw_mark billboards, not names.cpp tags: hide one that overlaps a nearer one on screen).

## g2polish3 (2026-12-08)

- Race 2's "8th" wasn't covered by the HUD itself: it was the COM marker over a racer far ahead, a 3D billboard
  under the 2D HUD, which the original has too. The HUD's place layout matches fn_10_1B7EC (checked).
- Race 2's COM markers are game 2's (race_view.cpp draw_marks2, decomp2: race2_draw_markers): common.gma's
  model 9 (10 in a split view) in the racer's colour, 20 to 70 of the original's 480 pixels, at the bottom edge
  tipped back when the racer is by or behind the camera. Ours: one mostly under a nearer one fades out (the
  original draws them all; the start was a pile of COMs). Humans keep names.cpp's tags, not the original's
  1P-4P arrows. Game 1 keeps its own markers.
- Soccer's arrows draw with the depth test (the original's z mode), so the 1P/2P/COM faces show over their
  dark backing. Seen in a one-player capture at 900 steps.
- Target 2's HUD is game 2's (src/screens/target_hud2.cpp, decomp2: pilot2_*): face, badge, SCORE and the score
  top left; wind; minimap with the stage's pilot2MapTargets (an arrow on the rim past 900); altitude with the
  ball and face; speed; ROUND in the bottom left; the ROUND/FINAL ROUND banner; MISS with CLOSE BALL AND LAND;
  the landing score with the bananas picture and "n X m". Ours: the rest of the party's small boxes (badge and
  score) go down the top right; the stall glow is on or off (the original grows it over 20 steps); one view's
  layout in every view (split views shrink it with the HUD zoom, the gauges grouped). Not seen in a capture:
  MISS, the landing score. The formation totals (pilot2_draw_ball_score) and bananas taken
  (pilot2_draw_bananas_taken) aren't drawn: we have no formations or item counts for them.
- Not started: Bowling 2 (9 pins and Strike modes, ride and gutter cameras, game 2's HUD layout, the lane's
  reflection). Fight 2's CPU is in (g2polish4) and was checked line by line in misc13.

## g2polish4 (2026-12-08)

- Target 2's altitude scale: its numbers are the original's font 0x58 (8x10, brown, half see-through, from
  bmp_tgt.tpl 0x24) at the original's size: 18x22 pixels at 1080p, readable on the sea but dark (as the
  original). In a split view it is now the original's (pilot2_draw_altitude): 0.8 the size, from 50 down,
  without the marks and numbers. Ours: it sits below the party's small boxes down the top right when they reach it.
- Fight 2's computer is game 2's (src/world/fight2_brain.cpp, decomp2: mini_fight_13.c): the 36 numbers rolled in
  cpuParamRanges and bred with their steps and the ranges' low ends; the attack / run / charge states; targets
  scored with the charging bonus and kill credit; punches with the C stick at the target (A only while running
  back); charges on B, lets go near, by chance or late, and counters a charge; the charge wait (with the
  original's bug: the leader's wins, not how far behind). Brain grew to 36 numbers (game 1 uses its first 27;
  its captures are unchanged). Ours: the computer's C stick is in the world's way (fight2_glove.cpp reads it
  so); a counted "1 << (4 - rank)" past 4th is 1. Seen: a computer charging to level 4 and letting it go
  (throwaway log); 1090 steps of four in the ring.
- Bowling 2's 9 pins: the Pins option (10 pins / 9 pins, game 2's Normal games; Special hides with 9),
  one pin missing a frame in the original's order (1, 7, 10, 8, 6, 2, 9, 4, 3, 5), scored as the original (the
  missing pin counts as down). `--bowling-rule 1`. Seen: frames 1 to 3's racks.
- Not started: Bowling 2's Strike mode (20 frames of one ball, bowl_score_strike, bowl_show_strike_result's
  run banners and PERFECT, bowl_draw_strike_card), the ride and gutter cameras (mini_bowling_3.c's 19 modes),
  game 2's HUD layout, the lane's reflection (models 11, 16, 17).

## g2polish5 (2026-12-08)

- Bowling 2's Strike: the Play option (10 pins / 9 pins / Strike; `--bowling-rule 2`): twenty frames of one ball on
  a full rack, scored as bowl_score_strike (the pins down; a run of strikes on to PERFECT at 20), its own card
  (bowl_draw_strike_card: four frames, or all twenty with X and at the end, the total; pieces drawn at their zm
  size), the pinsetter's clearing run each ball. Seen: frame 1 of a capture (7 pins), the card, the banners' code
  only for runs.
- Bowling 2's replays are game 2's (bowl_roll, bowl_start_replay, bowl_replay): every roll that reached the pins is
  shown again from the throw with the high view over the side (modes 14/15), B rides on the ball (mode 16), A skips
  after a second; a strike first shows the two pin views, a spare one. After a replay the standing pins are racked
  where they stood (the original restores the fallen ones lying too). A fall gets the gutter view (mode 9).
- Bowling 2's camera is game 2's 19 modes where we have them, with its field of view eased per mode
  (Bowler::fov, scaled to the player's FOV setting by the view). Not ported: the C stick look-around while placing
  (mode 3; no C stick in PadInput), modes 4 to 6 (unused by the game's flow), the results' camera (17, 18).
- Game 2's HUD: help in dark boxes left and right as the original's (our prompt words; no "Change view" while
  placing, which is the C stick's), the card's bottom edge, the end card's title in words (MONKEY BOWLING 2 and the
  mode). Still game 1's: the start/result banners' look, the results page.
- Strike alone goes in rankData's third bowling table (records.cpp). Its prize-giving and fireworks were seen
  with `--end-at`; Bowling 2's Challenge alone goes in its own fourth table by patterns cleared (party22); the
  name-entry board that shows the tables isn't there.
- Not started: the lane's reflection (bowl_draw_stage_mirror: the stage's models but the lane, plus models 17 and
  11, or the bent lane's 16, drawn mirrored, which shows through the lane model 10). Our mirror surface shows the
  reflection instead of a model's layers; the lane needs its wood over the reflection.
## misc5 (2026-12-08): left over

- Race, both games: the results were compared (place points 10/7/3/1 and game 2's (count - rank + 1) * 2, an
  unfinished computer's points by its place, the 300/480 and 30 step waits) and match. Items and the computer
  racers' lines were compared (misc6): game 1's box place now draws from raceBoxPlaces (26 entries) for up to
  four racers; game 2's computers take the two hand-placed spots on stages 134 and 136 (straight on, no pull),
  their pull back to the line is across the ground only and off while any hit is on, the dash shouts stop while
  floating (hit bit 4), and they don't aim at a fallen or respawning racer. Box appear length 85 and speed 0.19
  read from main_loop .data 0x65758/0x6575C: as ours. Racers past four (ours) keep the weighted box places.
- Billiards 2's lag and replay (party21, party22): left over: the 3D ball turning in the lag gauge's box (and the
  power gauge's spin ball; ours is the cue ball's picture), the players' marks over the lag balls, the original's
  fitted field of view (fn_6_1B400, fn_6_1C344: our cameras stand nearer on its lines at the player's own), the
  ladder's character for the computer (bil_8B0; ours the seat's), the bonus opponent and its ring of balls, the
  confetti when the key ball tops out, a re-lag's camera in later ladder rounds (the original keeps the last
  overview values; ours is straight down), no lag in game 1 (its bil_lag, states 8-11).
- Target 2 and Dogfight alone keep records (records.cpp); Dogfight's only decide the name entry the original
  shows after the prize-giving, which we don't have.
- Game 2's backgrounds in View stage (misc10): they go on there, as game 1's. is_game_paused_and_in_view_stage
  is misnamed: it is 1 when paused (debugFlags 8) and the View event is *not* running, so the 24 bg_*.c ticks
  and ev_background_main's clock stand in the pause menu and go on in View stage (pause_menu.c starts
  EVENT_VIEW). misc6 had made the bonus sky and the others stand there; now every theme steps on
  `background_clock` (the world's steps plus View stage's), and the pause menu stands them with the world.
- Boat's podiums (misc9): done. Two seconds after its goal a boat goes up out of sight for 2 s with
  sparkles (states 8/9, the camera staying put to watch, mode 4), then onto its place's podium (states 10/11:
  boatPodiumPos, the WINSTAGE models' middles plus 2, falling onto it) with the orbit camera; the last of two
  or more drifts on. A view watching a podium boat draws the four WINSTAGE models and only the podium boats
  (and their apes and oars), the others only the rest. Ours: places 5 to 8 drift on as the last (there are
  four podiums). The goal camera in front of the boat (mode 2) is the original's; the free-follow camera
  starts from our chase camera's last step as its speed. `--end-at` on Boat now brings every boat home at
  once in seat order (the race then ends itself), so the podium can be captured.
- Bowling 2's commend ape (misc6): it is the original's choice. bowl_results' setup takes each lane ape's
  charaId (the player's monkey), ours monkey_of (the player's monkey); captures start on AiAi. What looked like
  another character is AiAi from frame 150 of his cheer wearing the prize over his head, as the original draws it
  (mini_commend.c g_something_with_rotation_not_aiai: joint 3, the head). Not changed.

- Shot's results (misc10, misc11): the tally is sh_draw_result's: bmp_gun2's banner 0x1403 (20 times as wide) behind
  MONKEY SHOT and the level, the eight lines' names and a column per player at resultPlaces, each line's best in
  yellow, the best total with sh_rainbow added (less 0x40 a channel), each player's plate (0x1402's quarter) at
  sh_hud_sight_put_lt's place; the boss's and combo points are always 0, as the original never adds to them.
  The stage and background are copied grey and drawn back at 0xCC times 0xFFFEF8 with the apes, targets and
  effects over them, in the results and while the stop watch holds (sh_draw_scene). The copy is the right way
  round: sh_draw_screen_copy's x1 is the right edge (-2000 (-1 - p) / p1 at z -2000), so u 1 there is no
  mirror. Ours: the copy is whole-size, not the original's half-size (a little sharper); past four players
  the columns narrow and 5P-8P show our badge (the original has four plates). The camera jumps to a place of
  the course's list every 4 s (sh_camera_result) and drifts a tenth of a step a step. The original waits in
  RESULT2 for A with no time limit, and so does ours: anyone playing can press it.
- Shot's intro (misc10, misc11): the title is sh_hud_title's over the first 5 s of the 15 s fly-in (SH_STATE_PERF):
  the camera starts 3 from the gathering place toward sh_init_stage's second point and turns round it 0x80 a
  step till 2.5 s are left (sh_camera_perf), then PERF2's 2.5 s ease to the path's start (sh_camera_perf2's
  n 0), then START's 3.5 s, READY at 3 s and GO at 1 s. A after 6.5 s (or in PERF2) or Start skips it: a
  quarter second to black, START fading back in; Start doesn't pause there. The apes (misc12, shot_intro.cpp,
  shot_apes.cpp): in their balls in a ring round the gathering place on motion 23 (scene 23 state 0, sub 1 at
  10 s left and at PERF2's start, sub 2 once it has played), turning from 7 s before PERF's end and faster, rising
  off at 5 s (sound 0x126, a sparkle every other step), then gliding to their places before the path's start
  (sh_ball_perf); the camera looks up as ball 0 rises and then at it. PERF2 holds them there bobbing; its first
  half second the camera goes 2 in front of the last ape (sh_camera_perf2's n 1: with a 2.5 s PERF2 the timer is
  never past 4 s, so n 2-4 are never reached in the original either). Not ported: the balls' stage collision
  in PERF (handle_ball_stage_coli); past 4 players ours ring 8 and two rows of four.

## Preview agent, 2026-12-09
- Monkey Baseball's stadium is drawn from its stage (stage 301, bbstage.c's bananaStadium): each group's models by
  name, the seven jump boards (groups 1-7) hinged up and down in their own motion a frame a step (bb_ramps_start /
  bb_ramps_main), the confetti cannons (NOCOLI_kamifunsya, never drawn before) and the sky at its background place.
  The boards' rise is the view's only; the world still switches its ramp boxes at once. The Monkey Dome (stage 302,
  mdl_monkey_dm) is not in: bb_get_stadium always gives the banana stadium here.
- All stages shows the pointed-at stage beside the list (src/screens/stage_preview.cpp): either game's, turning
  once in 20 s, its groups moving as in play, the stage alone on a plain sky (no background, bananas, effects or
  water). The stage's page (its runs) shows it only where the runs keep 500 of width (wide windows). Not timed on
  a 165 Hz display here: reading is on a thread and the upload a set a frame, as the menus' stages.
- Player-facing "Game 1"/"Game 2" now read SMB1/SMB2 (menu hints, All stages, theatre, leaderboards' courses).
- Split screen: the run news line ("Personal best") sits in the last view, under its stage name.

- Golf 2 (partyqa1): a ball can creep on a gentle slope for thousands of steps without stopping (hole 2, second shot); game 2's golf_ball_moving vs our stop_golf_ball (game 1's port) not worked out. Fight 2's results phase asks for fight_win; the original goes straight to the prize-giving (hyosho). Party-game play-through not reached: Fight 2's match end, Bowling 2's tenth frame and results, Golf 2 past hole 2, a Race 2 finish by the player.
- partyqa3: game 1's Fight, Bowling, Billiards and Golf have no prize-giving (start_party_commend is game 2 only);
  the originals all end in mini_commend_init's podiums (Fight with its RESULT board over them). Target, Golf and
  Billiards sounds still follow only the first seat's player on a machine. Bowling's position phase ignores the
  D-pad (as the original); a report of no input wasn't reproduced with two seats.
- Game 1's replay banner under the attract rankings is missing: ranking_screen.c u_show_some_ranking_sprite at 2160 ("RANKING" and the replay's floor, replay_banner_sprite_main/draw, replay_banner_format_floor; closed at 90 and on Start). Game 2's is in (screens/replay_banner2.cpp). Found by audit10.
- Game 1's party ranking (mini_ranking.c) is in for Bowling, Normal and Challenge (ranking1: world/name_entry1_party.cpp, screens/party_ranking1_screen.cpp, records_party1.cpp). Still missing: Target's (6-8), Golf's (11) and Race's time attack (0-5, its best-lap sixth row) tables on screen and their place checks (the tables and the disc's defaults are kept already); option.c's ranking pages (Options > Ranking's game 1 party pages, with the arrows); Challenge's "PTNS" icon pair not checked against Dolphin; the stick's 52/15 thresholds guessed onto our 60. docs/fidelity/party-finishes.md ranking1.
