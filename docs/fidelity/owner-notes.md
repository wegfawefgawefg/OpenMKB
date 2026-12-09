# What the owner has noticed (2026-12-08)

Things he saw while playing, or in longplays of the originals. Each one is a job. Mark it done here when it's fixed and he has seen the fix.

## Game 2
- World 2 (volcano): no flowing bright magma, no sparks flying around. Agent `lava` is working on it.
- Goal: the sparkle effect when you go through a goal is missing. Fixed, waiting for him to see (sparks): the LEVITATE sparkles now start as the ball goes through, not when it rises, and game 2's twinkle with its own model; game 1's too.
- Stage sparks are missing, the ones the original has in stages. In game 2's play the only stage-placed sparks are the fires' (effect.c BGBTMFIRE_PTCL, from bg_lava.c and bg_pot.c); the volcano's are in agent lava's branch (theme2_lava.cpp). The camp's (bg_pot) are the same effect and are left for that code.
- Speed sparks off the ball when it goes fast are angled wrong. Fixed, waiting for him to see (sparks): the streak's tail was found through one stage lean for both frames, pivoted about the ball between them, so every streak gained (lean - 1) x the ball's move, as long as the streak itself at speed, and they all stood upright. Now each frame's camera has its own lean about its own ball, as the original's; they fan out from the ball. Spawn, speed, colours and width were already the original's. Both games.
- Story board: it slides in. The original throws or rolls it in, with a flying capsule, a dancing 3D monkey, and the stage in a capsule. Fixed, waiting for him to see (board2): thrown in from the middle spinning, rocking to rest, balls knocked spinning, sounds 0x318/0x319; AiAi in 3D gliding to the cursor's stage in its five poses; the cursor's own stage behind with the slow camera passes; on A thrown off, tabs and bars out, stage grey, world's song at 30, fade to white.
- Waterfall (1-4): fixed (waterfall merge).
- Stage start: the letters of game 2's stage start must slide in exactly as the original's; the presentation has to match exactly. Compare game 2's hud.c (create_stage_loadin_text_sprites, sprite_loadin_stage_name_tick/_disp) frame by frame with ours. Ours reuses game 1's banner code and font (banners.cpp draw_floor_banner, asc_72x64). Check game 2's font 9, the positions, the easing, the timing, the exit. Add the missing "~ NAME ~" line under STAGE n. Check the fly-in camera too. Fixed, waiting for him to see (intro2): game 2's own silver font 9 (it is a different picture), its own letter code (banners2.cpp) frame for frame with hud.c, the "~ NAME ~" line growing in letter by letter in its handwritten style, the fly-in's turn and end height, READY a step later; GOAL is game 2's picture, JUMP TO STAGE, STAGE SCORE, FINAL STAGE.
- World 3 (the sea): the gently falling white particles, the marine snow (bg_wat2). In stages2.md it's marked missing. He expects things like it are missing everywhere, so every world's particles are on the list.
- A turning map-like marker with a pointer: probably the START sign below (a spinning marker with a pointer). If game 2's HUD also has a turning map/compass with a pointer, port that too.
- The spinning START sign with its arrow pointing where you start: game 1 draws it (stage_view.cpp draw_start). Game 2's play doesn't draw it at all; only View stage does. Find game 2's own rule in the decomp and port it. Fixed, waiting for him to see (intro2): stage_draw.c g_draw_start_position_marker: common model 77 over the start during READY, turning 512 a step the other way from View stage's, solid to 120 steps left, fading out by 60 (stage_things.cpp draw_start_sign2).

- Story: the cutscenes between worlds and the intro story are missing (menus2.md section 4: no cutscene player at all).
- The world select is wrong. In the original, after a world's ten stages its scene plays, then the next world's board is thrown in. Ours has a "Select a world" page (menus2.md row 78). Fixed, waiting for him to see (board2): the page is gone; Story opens on the board of the world in progress (as loading a save does), a finished world throws in the next one's board, and a story played through starts again at world 1. The scene between worlds waits for the cutscene player (its place is marked in world/course2.cpp finish_story_stage).
- Menu backgrounds and menu music: probably more of both than we have. menus2.md row 152 has each party-game row's own track cross-fading. The title song should be track 54. The stage and music behind the menus should change with the choice. Fixed, waiting for him to see (menuflow): each game 2 party game's own track crosses in over 60 steps once its row is taken and back out on B; Main Game's stage 201 and each party game's own stage behind its page, with their own camera shots; the title plays 54; every exit fades the music with the screen. The story board's stage-behind no longer hitches (read off the frame: longest frame 13.1 ms before, 2.8 ms after).

- The goal's party ball isn't solid: in the original the ball hits it (stars and sparks on impact). Ours passes through, so there's no hit effect.

## Menus (both games)
- Icons on menu rows looked off next to the originals: removed (747bc1c).
- Q/E tabs inside settings: removed; the Options page is the way in (747bc1c).
- The menus as a whole drifted from the originals' look and feel. Audit-menus2 has the details for game 2. Partly fixed, waiting for him to see (menuflow): rows grow in one after another, the taken row flies to the middle flashing, the trail of earlier choices along the top, the description types in, Options greys game 2's stage, B on the first page fades to the title, into play the screen and music fade to black over 60 (B takes it back before), the pause panel drops in with the face cursor, flash, sounds and fades out, the title's PRESS START light runs and it fades in. Still missing: the line of four 3D apes on the character select.

## Lag
- The story stage board lags badly as the owner moves across stages with the mouse (2026-12-08 evening). Found in the renderer (src/render/vk_resources.cpp, vk_device.cpp, vk_pipeline.cpp):
  1. Every frame with pending uploads ends in vk_end_once, which waits for the queue to go idle. That waits out the GPU's frame in flight, every time.
  2. Freeing any texture calls vk_forget_textures: it resets the whole texture descriptor pool and destroys every sampler, so every texture's set is rebuilt on the following frames. Moving the cursor evicts stages from the 4-stage cache, so this happens on nearly every move.
  3. Every buffer and image, staging included, gets its own vkAllocateMemory.
  Fix: uploads ride with the frame's own submit, or a timeline/fence without a queue idle; frees are deferred by frames in flight and drop only their own descriptor sets; memory is sub-allocated from big blocks; staging uses a ring. Measure the main thread's worst frame while sweeping the board with the mouse, before and after.

- Antialiasing ("Smooth edges", default 4x MSAA) is far too slow at 4K on a current desktop GPU (RX 9070 XT), so it was turned off there (msaa 1). 4x MSAA on RGBA8 should cost little on that card, so something in how we do it is wrong. Suspects: the resolve-then-copy of every scene; the mirror and made-picture passes all multisampled; pipelines or targets rebuilt; per-sample shading; blending-heavy full-screen quads at 4x. Profile it (GPU timestamps per pass, from the frame meter's queries), fix it, and set the default to whatever runs well on a Steam Deck.
- Done, waiting for him to feel it (gpu): the board lag's three causes and the antialiasing.
  - Uploads are recorded into one of two command buffers and go in the frame's own submit, under its fence: no queue idle, ever, outside captures and window resizes. Staging bytes come from a 64 MB ring (a buffer of its own past it, given back after the frame). Buffers and images are placed in 64 MB blocks (vk_memory.cpp; targets get a block each), so a stage is a handful of vkAllocateMemory, not two per texture. Frees wait for the submit after them; a freed texture gives back only the descriptor sets that name it, samplers stay. A made picture's clear goes with the uploads, and its resize drops only its own sets.
  - The board sweep (cursor across world 1's stages every 6 frames, 240 frames, 1280x720, lavapipe, main thread's work a frame, waits left out): before avg 2.9-3.6 ms, p95 7.2, worst 7.9 (222.7 ms the first run: pipelines compiled cold); after avg 2.0 ms, p95 3.0, worst 3.4. The per-frame queue idle was 0.2-2.6 ms on every frame with uploads (5.4 on the first); now none. A preview stage's upload on the main thread: 0.69 ms avg, 1.0 worst before; 0.25 avg, 0.54 worst after. Its read (disc, parse, decode) was already on its own thread: 70-180 ms on this loaded CPU, never on the main thread. GPU ms on lavapipe unchanged (about 127 a frame here).
  - Monkey Target's entrance menu (game 1's, --page target-rules) moving the rows: 1.9 ms avg, 3.0 worst before; 1.2 avg, 1.4 worst after; nothing loads there while moving, so the lag he saw there is the GPU's or the frame pacing's, not loading. At 4K its 3D is tiny (4 ms on lavapipe) and the 2D pictures over it are 100 ms on lavapipe: full-screen blended sprites.
  - Antialiasing, GPU ms per pass at 3840x2160 on lavapipe (relative only; lavapipe has no 2x, so 2x there is 1x), averaged over 10 frames: board 1x: mirrors 49, scenes 297, scale 2, sprites 69, total 417. Board 4x before: mirrors 94, scenes 494, total 659; after: mirrors 50, scenes 490, total 611. Target menu 1x: scenes 4, total 106; 4x: scenes 53, total 154 (the 4x clear and resolve of a 4K target). Game 2 stage 1: 1x scenes 555, total 573; 4x scenes 764, total 782.
  - What changed for 4x: the mirrors and made pictures are drawn one sample a pixel (they're half-size pictures the shaders read; game 1's mirror floors differ only in the reflections' edges), and when the samples change every pipeline in use is made again at once instead of one by one in the frames that show them. No per-sample shading, no target or pipeline rebuilt per frame, no resolve-then-copy per scene (one resolve per pass) were found. The scene pass's own 4x cost (x1.6 on lavapipe) is what's left; on his card the likely rest is blended overdraw at 4 samples (RDNA3 and 4 have no FMASK). His frame meter's GPU ms on the board at 1x and 4x would say.
  - Default "Smooth edges" is now 2x (Steam Deck: 1280x800 at 2 samples is 2M samples a frame). A count the device lacks goes to the next above it, so lavapipe captures stay 4x.
  - A play stage's load on the main thread (disc, parse, upload; 1280x720 lavapipe): game 1's stage 1 41-43 ms before, 16 ms after (the allocations were most of it); game 2's stage 1 12.5-12.9 before, 12.1 after.
  - Left: play-stage loads (load_stage_view, load_stage2_view) still read the disc on the main thread at the stage change, as above; the board's 3D ape is read on the main thread when the board opens (55 ms once). Moving those reads onto a thread is view/ and screens/ work, not the renderer's.
- Mouse Look mode snaps: about a second after the mouse stops, the camera snaps (the hand-back to the original camera), and when the mouse moves again it snaps again (the hand-over to the look camera). Fixed, waiting for him to see (mouselook): the look camera is now the original follow camera of the game being played, with only its yaw taken from the mouse. Height, distance, pitch and its easing are the original's, so a turn starts and ends exactly where the camera is. When the mouse rests for 0.25 s, the original's camera carries on from that yaw and swings back behind the ball at the original's own rates. The pitch the mouse adds (this machine only) eases back without a kick. The turn is drawn from the first frame the mouse moves. Before, the first step's movement was lost. Measured at --fps 165 (captures with --mouse-move): game 2's hand-back turned the view 3.3 to 3.7 degrees a frame for three frames, a jump of about 10 degrees in one step, because the look camera sat at game 1's height and pitch. Now it eases in at 0.16, then 0.6 degrees a frame, the original camera's own swing. While the mouse turns, the view turns 0.77 degrees a frame. At the hand-over the eye moves 0.046 a frame, before 0.134. Game 1's height already matched, so its only fault was the lost first step. Without the look bit the world is unchanged: stage captures are byte-identical with main.
  I chose the original camera with the mouse's yaw over an offset on top of the original camera. The ball is steered by where the camera faces. An offset on a camera still swinging by itself would turn the controls under a still mouse.

- The mouse wheel changed values on value rows: fixed (5b09eca). It only scrolls lists and moves the cursor now.
- Menus look like 60 fps on his 165 Hz screen. Their animations step at 60 and are drawn without blending between steps. Every menu, page, board and HUD animation should be drawn between steps like the 3D.
  Mostly fixed, waiting for him to see (menufps). Checked with --fps 165 frame strips (the change between each frame and the next; a clock stepped at 60 shows as frames with no change between ones with a big change):
  - Were stepped, now drawn between steps: the taken row's flight to the middle, its flash and the other rows' fade (main menu take: before 2 of every 3 frames unchanged, after every frame changes, easing down evenly); the pause panel's drop and its face cursor (before 35 of 55 frames unchanged, now none); the title's letters rolling in and the logos coming up (before every third frame moved 8 px, now every frame); game 2's menu stage camera behind the menus and the Options grey; the game 2 sunflower wreath's turn; the pages' pointing hand; game 2's STAGE n letters sliding in (the original's whole pixels at each step, blended between); the stage HUD's bomb swell and pieces, the time swelling away, the banana digits' jump, the falls face spin, game 2's clock ball turn, banana wobble, face wobble and stage plate bounce, BANANAS LEFT fading, 1UP; fight, golf and bowling HUD pulses and spins.
  - Already drawn between steps (checked): rows growing in, the trail, the typing (frame clock; letters stay whole), the story board (throw, ape, name, stage behind), the fades, the backdrops, the other HUD banners (READY, GO, GOAL and the rest take a fractional t).
  - The HUD's clocks are drawn the way its banners already were: the step's value plus the part of the next step, so captures (one step a frame) are unchanged: game 1 stage and course captures byte-identical with main.
  - Still stepped at 60: the Rush results board (rush_show), the Rush HUD's nudges, billiards, baseball and tennis HUDs (no alpha passed in), race_hud2's glows (sane1's file). The full-screen fade moves by uneven amounts because a sprite's alpha is 8 bits: 3 or 4 levels a frame at 165 fps.
- Loads on the main thread at a stage change (menufps): a play stage (both games) is read on its own thread and put up a set a frame beside the one shown; the last stage's picture stays up till the new one is in (from the menus there is nothing to keep: the screen is black then). Captures still read at once. Main thread's worst frame at a floor change (beginner, bot, 640x480 lavapipe, waits left out): 13.0 ms before, 2.0 ms after (spread over three frames). The story board's ape is read on its own thread: its main-thread cost 2.7 ms before (disc in cache here; 55 ms was measured cold), 0.57 ms after (the upload only).
- Monkey Target: the camera appears behind the ramp, and there is no island to land on. The controls feel wrong, mostly in Mouse look mode (Mouse Off is closer). Mouse look is the most important mouse mode, so it has to be right in every mode, not just courses. The island: fixed, waiting for him to see (sane1): game 2's targets were collided but never drawn (the original draws them by hand, pilot2_draw_targets); game 1's were fine. The camera behind the ramp and the controls are for `mouselook` (world/target_camera.cpp): in game 1 the play camera starts high behind the ball at the ramp's top.
  Mouse look part fixed, waiting for him to see (mouselook). Before, moving the mouse in Look mode pitched the view of every mode about the ball. It also set our camera bit in the controls, which every party game counted as a button held. Now the mouse does exactly what the original's C stick does in each mode, and nothing where the C stick turns no camera. Game 1's Target has none: with the mouse moving, its frames are byte-identical to Mouse Off's. Game 2's Target turns the view while gliding (held aside, springing back once the mouse rests). Golf: the C stick's look round the course. Billiards: the orbit about the cue ball. Game 2's bowling: the look along the lane while placing the ball, newly ported, which our bowling lacked. A pad's right stick is now its C stick in all of these. Before, no pad's C stick reached the party games at all. Race, Fight, Dogfight, Boat, Shot and game 2's other party games: the mouse does nothing (Fight 2's C stick aims punches; it isn't a camera). View stage keeps its own mouse look. Game 1's Target camera matches the decomp's pilot cameras line for line (start, follow, flight with the bank, landed circle). In captures, the start faces down the start platform's DOLE deck with the ramp behind the camera, and pushing forward rolls the ball toward the deck's edge. Whether the start direction or the ball's facing is wrong is left for the party-game sanity pass (0b), with the missing island.
- A sanity check of every party game. Pick up the stopped audit-party: play each party game of both games in captures and compare it with its decomp, starting with Target's missing island and camera.

- The dancing monkeys in the burger shop's windows (a background with a BURGER sign, a night scene) sometimes glitch: they go black, or the window draws as a black rectangle (the owner's screenshot showed black monkey silhouettes on lit windows). Find the background, check how the original draws those window sprites (alpha test or blend, texture animation, the alpha channel's format decode, e.g. RGB5A3, IA4 or CI8 with an alpha palette), and fix it. Fixed, waiting for him to see (sane6): it is game 1's Night (bg_nig, floors 21-29, 45-48, 135, 137; game 2's stage 137 too), BURGER CUBE and Rivet's diners. Each window frame is a black unlit model whose alpha is an I8 picture (the decode was right). Some frames' clear parts are 2 of 255, not 0, so they pass the alpha test and write depth over the whole window; we drew the frames before their diner, so the diner's window behind failed the depth test and the night showed through as a black rectangle. The original draws the diner first, then the frames (draw_bg_objects); now ours does too.

- Monkey Race: the bumpers on the track don't hit anyone. Check which game's race he means (probably both), and port the bumpers' collision from the decomp (stage bumpers / race items). Fixed, waiting for him to see (sane1): both games, plus game 2's map arrows pointing backwards and looping sounds going on in a pause. See party.md.

- Monkey Race: the map's arrows seem to point backwards and are sometimes in the wrong spot.
- The rolling sound at speed keeps looping while paused. Every looping sound should stop or duck on pause as the original does. Given to sane1.

## The queue (two agents at a time, in this order)
- Release blockers (owner 2026-12-09): (1) a domain for the game services, bought by the owner on Cloudflare Registrar; then DNS rooms./boards./site subdomains to the VPS and Pages, and room_service_default switched from the IP before the first public build. (2) Invade's Dark Souls clips (assets/sounds/invade) replaced with our own or CC0 sounds before the public build, ideally sounds of our own. (3) Privacy review of docs (and OpenPCrash).
- NEXT (owner 2026-12-09): game 1's Expert ending really has NO FLOOR: a ring of stone shows, but the round floor inside it is missing, so the monkeys roll on nothing. bugs1 misread it as the sky shot; find the ending stage's floor model/part that isn't drawn (stage for the Expert ending, its groups, flags, a part hidden by a pose or a reflective/transparent surface kind) and draw it. Also the falling stone gate not seen in the fall-banana shot (frames 540-720).
- Later (owner floated it): an updater. On launch, check the site's latest version file in the background; if newer, download that system's zip, check its signature/hash, and apply it on the next start (never mid-game); a Video/General row "Updates: On/Off" (default On). Fits release.md's releases/latest layout and the site. Mac: our builds are already ad hoc signed (release-mac.sh, no Apple account); the game downloads the update itself (no quarantine flag on its own downloads), swaps its .app and relaunches. If it runs translocated (started from Downloads without moving), it can't replace itself: show an Update button that opens the download page and says to move the game to Applications (an Update button on the Mac, the owner's idea). Not before the site/builds are public.
- NEXT (owner 2026-12-09, playing): (1) the All stages page: keep its lists and categories, shift the chooser left and add a live preview of the pointed stage on the right (the stage itself, animated/turning, like the story board preview), so players can see stages instead of having to know them by name. (2) Master Extra 9 played with no music. Check against the SMB2 decomp sound.c g_bgm_id_lookup_table (most bgIds are -1 = no track there; ours defaults to the jungle song) and game.c's Master/Extra music: what the original plays on each Master and Master Extra floor; match it, and say if the original really is silent there.
- NEXT FIRST (owner 2026-12-09, his screenshot of game 2 stage 1 at 1280x720): the HUD's top right spacing is off, and the layout has to work on every major screen format. The banana plate ends ~75 px from the right edge while SCORE starts ~25 px from the left: corner pieces aren't mirrored. Job: every HUD and screen laid out right on every major format: 4:3, 16:10 (Steam Deck), 16:9, 21:9, 32:9, 5:4, and tall/portrait windows, at UI 0.7-1.5. Match the original's 4:3 layout and its 16:9 mode (sprite widescreen_translation_x pivots, set_ui_widescreen_scale_mtx) exactly where they exist; beyond 16:9, keep corner pieces at the same margins from their corners and the middle centred. Covers both games' HUDs, the minimap, party HUDs, menus, banners, boards. Contact sheet per format.
  Plus, as Phantom Crash has them (owner floated it; port the idea from OpenPCrash's docs/settings.md "HUD WIDTH" and "ASPECT", docs/screens.md "Widescreen"): Video rows HUD WIDTH 0..100 by 10 (0 keeps the corner pieces in the 4:3 box, 100 at the window's safe edges; backgrounds still reach the edges; no change at 4:3) and ASPECT Wide / 4:3 (the 3D and 2D in the 4:3 box with bars, as the original's picture). View-only, never World.
  Done, waiting for him to see (screens). The cause: at 4:3 the banana plate was at 515, the original's spot only when Challenge's lives sit right of the face (hud_sprites.c create_hud_sprites: 515/559 for GAMETYPE_MAIN_NORMAL, else 544/584), so it stood 50 px in at 4:3 too; and every anchored piece moved the whole extra width, where game 2's 16:9 mode moves a piece pivoted at x by (x - 320) / 320 of it (sprite.c set_ui_widescreen_scale_mtx; the HUD's pivots are 96 and 544). Now: bananas and face at 544/584 unless the falls show (then 515/559 with the falls where the lives were); one rule for all anchored 2D (`anchor_shift`, render/sprite_frame.hpp): up to 16:9 the original's, past it the middle stays and corners keep their 16:9 margins (anchor 1, game 1's corners, keeps its 4:3 margins); on windows taller than 4:3 a HUD's pieces keep to the top or bottom edge by their third (draw.cpp `edge_y`), the minimap to the bottom right. Video rows Aspect (Wide / 4:3 with bars) and HUD width (0-100 by 10). Game 1 stage 1 at 4:3 byte-identical with main. Contact sheets (scratchpad screens/): sheet_r1_2560x720 (32:9), sheet_r1_720x1280 (portrait), sheet_r3_1280x800 (16:10), sheet_r4_1680x720 (21:9), sheet_r4_900x720 (5:4), sheet_r5b_1280x720 (UI 150); corner crops c_r1_wide1, c_r4, c_boat. Left: game 2's party HUDs (race, boat, baseball, billiards...) pivot each piece at its own x in 16:9 mode; ours keep their 4:3 margins (anchor 1), so at 16:9 they sit nearer the edges than the original's. Names over balls can still cover each other in split views.
  Done, waiting for him to see (screens2): game 2's party HUDs on the original's 16:9 pivots. Race and boat, which lay themselves out over each view, move a corner group in from the view's edge as a pivot 16 in would (`pivot_margin`, render/sprite_frame.hpp; a quarter view counts its pivots as the whole screen's, as the original); baseball at 96/544, tennis' board, billiards' top left and standings, fight's clock at 96 on theirs (bb_sprite.c, tn_sprite.c, mini_billiards_4.c, mini_fight_11.c); golf, soccer, shot, target and fight's panels, which the original never flags (its wide picture stretches them), each group where its own x goes; bowling's side pieces at their own x. Slides from off screen start past the window's edge (Target's wheel, the course's end rows), and Rush's board, flying monkey and praise follow the board where HUD width keeps it in. Names over balls: a faded name counts as placed, so a farther one under it hides rather than covering it (the names are ours, features.md; the original shows none over balls). Contact sheets per format (scratchpad screens2/): sheet_m1_WxH for 640x480, 1280x800, 1280x720, 1680x720, 2560x720, 900x720, 720x1280, with the cutscene dialog, both name entries, both staff rolls, both ranking boards, a prize-giving, game 2's Challenge HUD (`--course beginner2`), story board, theatre and stages. Not captured: the play points box (it needs a name typed in first).
- After tally2/rumble (polish15): done, waiting for him to see: the story board's game 2 half balls (they were pale because the original adds alpha after drawing them, g_stores_doubles2: 0.3 on the coloured half; the shell's light was right), Boat's markers never covering each other, Dogfight layout 4's list box, the bath steam, game 2's REPLAY banner, Golf 2's over-par white-out without the card. Left: the how-to's minimap and face moods, the replays' focus blur, Golf 2's over-par white-out showing hole 18's background only (state 0x2000).
- Next too (owner 2026-12-09): controller rumble everywhere the originals rumble (both decomps' pad rumble calls: hits, bumps, falls, goal, the staff roll's letter hits, party games), through SDL rumble, each machine's own pads only, from the view (never World). A Controls row "Rumble" On/Off, default On. Headless runs never open pads, so test via a logged rumble stream.
- Next (owner 2026-12-09): the play points tally after name entry, shown for looks (nameentry2.c / game.c smd_game_over_point_*, song 87, the box at 320,360), though nothing unlocks. Story keeps a running tally of bananas, falls ("deaths") and time across the whole Story, and its name entry after scene 11 is wired with Story's row and board layouts (nameentry2.c fn_1_126264) and records.cpp's story table.
  Done, waiting for him to see (tally2): after game 2's name entry (Challenge and Story) the white goes to black and the play points box comes up at (320,360) with song 87: "You received N Play Points." / "You now have a total of N Play Points." (or "You didn't get any"). The points are unlock.c's per goal (each course's floor table or Story's stage table, plus one more per goal in a row since the last retry); the total is this machine's, in records.txt, to 99999. The original's second page (what you can buy) is left out, since nothing is bought; A closes the box. Story keeps World::story_tally: each player's score and bananas at the last cleared stage (the balls start each stage with them, as the original's), every fall, and the time played (stages, board and scenes). After scene 11 comes Story's name entry: RANK NAME SCORE BANANA TIME, the row and the top five as fn_1_126264 and fn_1_1288FC, ranked by score into the story table; with no place the board still shows for five seconds, as the original's. Game 1 has no tally screen after its name entry: its SMD_GAME_OVER_POINT only comes up to spend 2500 points on continues, so it isn't ported. Pictures: scratchpad tally2.
- Next (owner 2026-12-09): nothing locked. Practice lists every floor of every course from the start; game 1 gets a Master entry on the main menu like game 2's (and Master Extra / the Extras reachable too). A cutscene theatre: watch any story scene, opening, world scenes, ending, staff roll from a menu. Enhancements: a "Cutscenes" On/Off row that skips them all (Start already skips one). Done, waiting for him to see (unlocks): see features.md "Nothing locked", "Theatre" and "Cutscenes". Pictures in the unlocks scratch folder.
- Next after that (owner 2026-12-09): an "All stages" list: every stage of both games (Master, Master Extra, the Extras, Story-only and bonus floors included), grouped by game and course/world, pick any and play it alone. Each stage shows the local best (kept per stage, per game, on this machine, with its replay) and the online board merged with it; pick any row to watch that run. Stage boards and .best.rpl already exist (backlog "Scoreboards"); this is the browser, local tables for every stage, and the merged view. Built, waiting for him to see (stagelist): first page > Stages (backlog "Scoreboards", All stages).
0. Running: the board lag and the antialiasing cost (`gpu`).
0a. Done (mouselook), waiting for him to see: Mouse look done right in every mode: seamless hand-offs on courses, plus Target's flight, the party games and the menus.
0b. Then: the party-game sanity pass, starting with Monkey Target (the island, the camera behind the ramp, the controls) and Monkey Race's bumpers that hit nobody.
0c. Then: menus and every 2D animation drawn between steps (full frame rate).
1. Running: `lava` (world 2's lava flow, embers, fires; the camera-facing particle piece; the game 2 background step).
2. Running: `sparks` (the fast-ball sparks' angle, the goal sparkle, stage sparks; game 1's too).
3. The stage start exactly as game 2's: letters, font, name line, fly-in, and the spinning START sign with its pointer in game 2's play.
4. Done (board2): the story board and world flow: the throw-in, the 3D ape and its poses, the stage behind washed white, the throw-off and the fade to white, world to world without a "Select a world" page.
5. World 3, the sea: marine snow, vent bubbles, the sea surface overhead, caustics, sails and ropes.
6. Mostly done (menuflow; the four 3D apes are left): Menu music and backgrounds: per-row tracks cross-fading, the title song, the stage behind changing with the choice, rows growing in, the pause menu's drop, face cursor and sounds, fades to black and white.
7. The story cutscene player: the intro story, the scenes between worlds, the ending. This is a large system.
8. The other worlds' backgrounds, one world per job: pot, washing machine, whale, clock tower, space, base, bonus, park.
9. Resume the game 1 audit and the party-games audit, then their fixes.
- sane6 (2026-12-08): the Night diners' window monkeys fixed (above); World 10's teal pulse and turning light; the pot's sun flare now hidden by what is in front (depth probes, a frame late, no stall) and laid out for the window's own shape. Left: the bonus stages (bns2's day and night light, star flares, the refracting glass, clouds drawn last; the probes are ready for the flares) and the story spa.

## QA sweep (qa2, 2026-12-08)

Every screen captured at the owner's settings: UI 0.7, FOV 110, camera distance 160, MSAA off, keyboard and mouse look,
in a 2576x1425 window and at 3840x2160. Pictures in the scratchpad's qa2 (scratch: copy
any worth keeping). The cause of most of the splits: HUDs draw with `Zoom::corners`, so every piece grows about the
corner of the third of the screen it sits in, and a group that reaches over a third's edge comes apart below UI 1.
`canvas.group_x/y` around the group fixes it.

Fixed (waiting for him to see):
- Party rules pages with six rows or more (Boat, Soccer): the last rows ran under the description bar. They close up
  as Tennis's. (pg_soccer-rules.png, pg_boat-rules.png; fixed: f_soccer_110.png)
- The menu font has no semicolon: descriptions showed a gap ("Five a side   the computer..."). It draws a comma.
  (pg_soccer-rules.png, pg_shot-rules.png)
- Monkey Target: the left column split apart (the wind number floated over the radar, the altimeter's 100 and 0 hung
  under the bar), and the PRESS strip sat left of its words. (p_target_400.png; fixed: v_target_400.png)
- Monkey Fight (both games): ROUND 1 came apart as "R   OUND   1"; the results table's ranks and faces parted from the
  names and bananas; the winner cards' badge and WINS likewise. (p_fight_400.png, p_fight2_400.png, p_fight_720.png;
  fixed: v_fight_400.png, v_fightres_690.png)
- Monkey Tennis's score board and Monkey Baseball's line score: the columns past the first third (Games, innings 7-9,
  R) stood outside their wood. (p_tennis_400.png, p_baseball_400.png; fixed: v_baseball_390.png)
- Game 1's ending speech box: the box's middle stopped at the words and its right end stood far off. Also the name
  entry's and the extra stage's boxes (same code). (e_end1_500.png; fixed: v_end1_510.png)
- By the same cause, from reading the code: GO TO THE / EXTRA STAGE letters and the Rush praise words now grow as one
  line (not captured).

Still open:
- Boot logos (attract2's): on game 1's PRESENTED BY SEGA, a black half disc with a flat top shows at the bottom middle
  for a few frames around 236-240 of `--attract 2`. (logo2_strip.png, title_w.png) Fixed (attract4): it was the AV ball
  rolling in from the camera, cut off by SEGA's opaque 512x512 picture drawn over it. SEGA and "logo plus" carry
  NLSPR_PERSP_SCALE (sprite flag 0x40000), so in the original they stand in the 3D at depth 301 and 300, behind the
  ball; they now go into the logo's scene as quads at that depth. The ball now rises from the bottom over SEGA, whole.
- Leaderboards: the title plank overlaps the top of the tall panel (ui.top 70; the comment says it is meant to).
  (pg_boards.png)
- Party rules rows: the letters touch the row's top edge at every UI size; the rows are thin for font scale 0.8.
  (pg_fight-rules.png, ref_fight.png at 1280x720 UI 1 is the same) Fixed (qa3).
- Monkey Race results: the fourth row shows an empty badge with no name or time while the rest are filled.
  (p_race_720.png) Fixed (qa3): it was the split, see below.
- Monkey Target results: the header reads "5 ROUND FLIGHT -" with a trailing dash. (p_target_720.png) Fixed (qa3).
- Game 2 prize-giving at FOV 110 / distance 160: the camera sits inside the flowers and the COM plate covers the
  winner. Probably the owner's camera settings applied to a fixed shot. (p_fight2_1080.png, p_baseball_1080.png)
  Checked (qa3): not his settings; the original's camera and tag placement, see below.
- Cutscenes: the speech tail's base reaches a third of the way into the window, behind the first line of words.
  Check against the original. (c_1_590.png) Fixed (qa3).
- Game 2 stages at READY: no ball in view until GO (the ball drops in). Check that this is the original's.
  (g2w1_300.png, g2fall_300.png) Checked (qa3): the original's.
- Cutscenes 5 and 1: the same tail shows through the translucent window over the words. (c_5_590.png) Fixed (qa3).
- Not reached by capture: fall-out and time-over banners (the scripted roll hit a wall), and the name entry (Beginner's
  ending with `--score 99999` still loops "Try a higher level" at frame 3000, v_name_2990.png).
- 3840x2160 checked for the main menu, Video, a game 2 stage and Dogfight split 2 (k_*.png): nothing new.
- Motion at 165 Hz: not captured beyond the per-frame shots; nothing jumped in the strips taken.

## QA sweep, second pass (qa3, 2026-12-08)

Pictures in the scratchpad's qa3 (scratch): `a_*` at UI 0.7, `l_*`/`l2_*` at UI 1.5, both
2576x1425 with his settings; the qa2 pictures above are the "before". Every HUD draw under `Zoom::corners` was logged
with its call site and the third it grew about, in every party game, both games' stages, Rush and the title; each call
site that grew about more than one third was read, and the ones that are one group were fixed.

Fixed (waiting for him to see):
- Every line of words with button pictures (`draw_prompt_words`), every shadowed line (`draw_words`, `draw_words_fit`),
  the footer strip and the text box now grow about their own place as one. This was the commonest split: Tennis's
  "Walk / Fast serve / Slow serve" line, Baseball's and Bowling's help lines, the fall-out Retry prompt. (a_tennis.png)
- Monkey Race results (game 1): the "empty fourth row" was the split: rows under a third of the way down grew about
  the bottom, the fourth row's badge and its words about different points. The rows grow as one now, and like the rest
  of the window's own 2D no bigger than at 100% (at 1.5 the eight rows ran off the bottom). Game 2's rows likewise.
  (p_race_720.png before; a_race.png, l2_race.png)
- Monkey Target results: the header is the original's "- 5 ROUND FLIGHT -" (pilot_draw_results writes a dash and the
  count in the disc's own four-glyph font, 0xB34); the one-player card's label and score plate were split apart
  (the face sat outside the plate). The sheet grows as one, no bigger than at 100%. (p_target_720.png before;
  a_target.png, l2_target.png)
- Monkey Target in flight: the row of five items top right parted at the third. The roulette grows about the middle
  as it slides in (it would jump as it crossed into the middle third).
- Monkey Billiards' racks and results table: columns parted (names, Points, 9s, Fouls). One group about the middle,
  no bigger than at 100%. (a2_billiards.png)
- Monkey Baseball's draw wheel: the fields jumped as they turned across a third. One group about the wheel's middle.
- Title: the (c) parted from "AMUSEMENT VISION,LTD. / SEGA" below UI 1. (a_title.png)
- FALL OUT when it flashes over play (Rush, multi ball) and 1UP move across the screen: they grow about their own
  place now, so they no longer jump where they cross a third.
- Cutscene speech tail: it stops at the edge of the window it enters. The original draws the tail first and the
  window at the same depth with GX_LESS, so the window doesn't draw over it and it is seen once (dialog.c
  dialog_draw_tail). (c_1_590.png before; a_cut1.png)
- Party rules rows: the words are 0.72 (were 0.8) and centred on the row, Start 0.85/0.78 (was 1.0/0.9): they no
  longer touch the wood. (pg_fight-rules.png before; a_fightrules.png)

Checked, as the original:
- Game 2 prize-giving: it already uses the original's own camera (camera_func_71, view.cpp: its own matrix and FOV 60);
  the player's FOV and distance don't reach it. The close-up past the flowers and the big COM tag (a 3D model 0.4 in
  front of the podium, commend_view.cpp) are the original's placement seen at 16:9.
- Game 2 stages at READY: ball_func_ready_main (both games) hides the ball and its monkey above the start; they drop in
  over the last 24 steps before GO. Same as ours.

Still open after qa3:
- Boot logo's black half disc (`--attract 2`, frames 236-240): fixed by attract4 (above).
  Frames captured: a_logo_234.png to a_logo_242.png.
- Not reached again: name entry (`--course advanced --score 99999 --end-at 60 --roll-from 99999` went back to the
  boot logos, a_name_700.png) and the fall-out / time-over banners (the scripted roll stayed on the floor,
  a_fallout_480.png). Both banners draw under the middle words' zoom (about the screen's middle), so UI 0.7 can't
  split them; FALL OUT and 1UP over play were fixed by reading.
- Smoothness at 165 Hz: not measured. The runs and the measuring script (per-frame mean difference, flags repeats
  and jumps) are in scratch qa3/smooth.sh and smooth.py; stopped for time.
- Monkey Fight's results at UI 1.5 not looked at (fight_hud.cpp groups them about the middle at any size).

## Text in its box (qa4, 2026-12-09)

His rule: text never overlaps, and sits fully inside its box or bar, evenly. Swept at UI 0.7 (his settings), 1.0 and
3840x2160 at 1.5; crops in the scratchpad's qa4 (`c_*_before.png` / `c_*_after.png`, scratch).
The common cause was the same as qa2/qa3's: under `Zoom::corners` each piece grows about the corner of its own third,
so a box and its words (or one line of words) that reach over a third's edge part below UI 1.

Fixed (waiting for him to see):
- Name entry 2: the help bar's two lines are one string a line apart, centred on the bar from draw_text's own line
  height. The whole screen (entry row, help bar, banner, top five) grows as one about the middle, no bigger than 100%.
- Game 2's staff roll result box: the box, its first line and the rest went three ways at 0.7 (the text hung out of
  the box's right side). Box, lines and the outro now grow as one about the middle, no bigger than 100%.
- The speech box (game 1's ending, its name entry's ENTER YOUR NAME!, game 2's how-to, Press Start, the name entry 2
  help boxes): its right end stood off from the rest below UI 1; now one piece. Our letters are as wide as their ink
  (the originals' had side room), so the first and last letters touched the round ends: 6 px of room each side.
- `draw_text` itself: under `Zoom::corners` a line's letters grow as one about where it is placed. Any long line over
  a third's edge (Billiards 2's FIRST MATCH and BREAK ACE, wide HUD numbers) came apart letter by letter.
- Billiards 2: each lag gauge grows about its own side; NAME BREAK SHOT is squeezed for 16-letter names.

Checked, fine as they are: Theatre and All stages pages (rows measured and squeezed), the Video, Controls and
Enhancements pages, the cutscene windows, the story board's plates, game 2's ranking (attract 11), game 1's name entry
bar. The prize-giving's CONGRATULATIONS / RANK IN letters are 3D models in the original's camera and place.
Not captured: Billiards 2's ladder intro and replay labels (fixed by the draw_text change, by reading), a stage board
with long names (laid out by measured widths in page_stages.cpp).
