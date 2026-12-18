# Game 2 stages: what moves, glows and flies (fidelity checklist)

Audit of 2026-12-08. Scope: everything on screen during game 2's story, challenge and practice stages that is
not the ball, the monkey or the HUD: the worlds' background code (bg_*.c), stage effects (effect.c), texture
animation, stage objects, light and fog. The truth is the SMB2 decomp's src; file:function below is in that
folder. "Ours" was checked in src/view, src/stage and src/render of this repo and by captures
(`scripts/capture.sh out.png --game 2 --stage N --frames 400/430`, and View stage through the pause menu).

Status words: **done** (as the original), **partial** (some of it, or faked), **missing**, **wrong** (we do
something else). Size is scope: **S** one small function's worth, **M** a part with its own state and draw, **L** a new renderer
feature or several cooperating parts.
In each group the most visible gaps come first.

## What game 2 stages draw today

- `src/view/stage2_view.cpp`: background and foreground objects with their keyframe motion (one clock: the
  world tick), one texture scroll per object (StageFlipbookAnims +0x10) and per anim group (0xD8), goals,
  switches (pulsing glow), wormholes (fade near the camera), stage fog with its keyframes, stage 340's
  hand-drawn box, the stage light's keyframes (animate_stage_light, stage 140 only). Fog and light run on the
  groups' clock (`stage_time`, the original's u_stageTimer), and a stage with no loop reads their keys at the
  step count itself, not in seconds, as animate_stage_fog and animate_stage_light do.
- `src/view/stage2_by_hand.cpp` (2026-12-17): what g_handle_hardcoded_special_case_stages and
  g_special_load_for_st348 draw by hand. Stages 15 and 229: stage model 6 (229: 52) dropped along the world's light
  from 16 spots that follow group 1, black at alpha 0.5; 30 and 263: common model 103 at 0.4 under each group with
  spheres; 320: stage model 79 under every group but the first, turned and sized by the group's id. All depth tested
  without depth write and pulled 0.99 (0.95) toward the eye. Stage 348: the shells (models 3-7) in two lots, the
  ones the ball is beyond sorted as if at the ball's place x 1.1 and the rest at x 0.9 (in camera space), each lot in
  the original's order by where the eye and ball are in group 1. Checked against Dolphin (`smb2-place.py`, below):
  15's disc shadows on the floor match (the first pairs were matched by the platforms' height, as the discs seemed
  about 30 frames apart: that was the placement, see "Stage clocks" below; placed after the start, at the same clock
  they match); 348's shells match at play start and 3 s in; 30 shows no shadow in
  either from the slope (the discs are under the balls' plate); 320's train was not caught in view.
- Dolphin placement for side by sides: `../the SMB1 decomp/tools/dolphin/scripts/smb2-place.py PREFIX --stage N
  [--place=X,Y,Z,YAW,SPEED] [--play F] [--wait W] [--every E --count C]` (the same placement as `--place`; give
  negative numbers as `--place=...`). Dolphin field = ours frame + about 58 at the same HUD clock (ours `--place
  360` and `--frames 411` against `--play 420 --wait 49`). Stage 140 shows no frame in Dolphin by the debug select.
- Stage clocks against Dolphin (2026-12-17, RAM read every field from the debug select: stages 15, 30 and 320; game 1
  from Beginner 1 started from the menus). The debug select goes through smd_game_ready_init like a course does, so
  the clocks are the same either way. Game 1 matches (u_stageTimer + HUD clock = 3719). Game 2: (1) the groups'
  frames are 360 at READY's last step and 361 at GO's (the intro frame, 360 - submodeTimer, stops when info flag 8
  is cleared), ours holds 360 for GO too, so our groups run one step behind the HUD clock on every game 2 stage
  (group frame + clock: 3960 there, 3959 ours); (2) u_stageTimer (our stage_time: fog, the stage light, background
  objects on the stage timer) is 360 at GO in game 2 (360 - submodeTimer through READY), ours 120 as game 1, so 240
  steps behind; generator_view adds the 240 back by hand. Both are stage play (src/world/groups.cpp, groups2.cpp),
  left for the owner (backlog, "Game 2's stages"). Stage 15 starts the ball on the fast-forward switch (mode 3, group
  id 1): the drop touches it on READY's last frame (the original collides balls with switches whatever the ball's
  state) and the discs run at double speed from GO's next step, in both. Ours `--place 360` comes before that touch
  and leaves the discs at single speed, while Dolphin's `--play 420` lands just after it, so placed side by sides of
  15 drift apart; place after about frame 400 (Dolphin `--play` 460 or more).
- `src/view/wormhole_view.cpp` (2026-12-17): rend_efc_wormhole.c. Each frame, when a surface is in view, the
  background, stage and things are drawn again from the wormhole nearest the camera turned onto its destination
  (camera x T_src x Ry(0x8000) x T_dest^-1), into a 512x512 picture of only the screen part the surfaces cover,
  near plane at the nearest surface (the original's proj[6] = rect.z), no balls, no wormhole frames. The surface
  (WORM_SURFACE) shows it at the screen place times (0x7F, 0x8F, 0xEF), alpha 0.2 + model_near_camera_alpha, gone
  under 0.045 of the view's half height; culled from behind, where the frame's black plate shows. A ball within 20 radii of the nearest one's plane throws off fragments
  (common 43-49) and rings (43), drawn into a 128x128 screen picture whose red bends the view (1/8 of it, in
  texels of a 128-across copy) and adds common model 94 through them. The flash after going through (fn_1_DF5FC,
  fn_1_E2164, fn_1_E23B4: 240 down by 4 a step to 64, the last picture turned round, tinted (0xDF, 0xE1, 0xEF) and
  laid over the next frame through model 94's red): ours has no last picture to feed back, so it darkens the view
  by what that feedback leaves of a still view, through the same mask. Dolphin's is darker in the first frames,
  with a sharper light oval in the middle: approximate.
- `src/view/generator_view.cpp`: generators (g_draw_generator_models, common model 35; only stage 195, three in group 7,
  drawn only when the stage header's own generator count (0x9C) is not 0: it is 3 there). Checked in Dolphin
  (2026-12-17, `the SMB1 decomp/tools/dolphin/scripts/smb2-pokes.py stage 195`): the original draws them, and at the stage
  start they are a tall red spike (sy keys 1, 10, 1), a green dot and a see-through blue ellipse. The first port showed
  three flat red discs because it ran them on our stage_time, 0 at READY's start, so every key read its first value; the
  original runs them on stageInfo.unk0, held at 360 through READY and going on from there in play (fixed on `pics`).
  Not the same as Dolphin yet: the READY fly-in's framing of stage 195 differs from ours. Its green "A" discs are its
  five switches (SWITCH1_* at z -8.5): the stage has no model ending in BUTTON_P/S/R/FF/FR, so find_button_models
  falls back to common model 92, which ours now does too (2026-12-17, minimap icons included). Its mirror floor is in
  (below).
- `src/view/stage2_mirror.cpp`: game 2's flat mirrors (rend_efc_mirror.c; g_init_rendefc_for_stage: the main game,
  a stage whose header lists mirrors). The models are read per group (stage file group 0x84 count, 0x88 list of 0xC;
  the decomp's field names unk8C/unk90 are SMB1's). While one is in view, the background, things, balls, apes and
  effects are drawn mirrored in the level plane at the first header mirror's middle into a 640x448 picture (not the
  stage: g_draw_stage draws nothing with polyDisp's flag 4; GX has no clip plane), then each group's mirror models in
  its place with `SurfaceKind::flat_mirror`: the picture at the screen place added to the lit colour (CPREV + TEXC,
  alpha kept), or on shapes with layers in its place, bent by (alpha + blue - 256) / 6 texels of the first layer at
  uv 0. Made pictures may now be 640 across. Checked with Dolphin on stage 195 (play start and the ball placed at
  (5, 0.5, 22) and (-9.5, 0.5, 14), yaw 0): the rainbow floor, the mirrored trees, goal and timer match; its MIR
  models have no layers. Stage 159 differs (backlog). Game 1's mirrors (stages 92, 103, 110) are unchanged, pixel
  for pixel.
- Stage 159's lane mirror (MIR_STAGE179_NEW: two triangles at y -0.376 over the lane top at -0.391, z -15.9 to 5.1,
  translucent, vertex colour (255, 255, 253, 51), no layers so avdisp gives it flag 0x80 and a pass-through stage,
  0x100 so the vertex alpha is the alpha) shows nothing in Dolphin; ours shows the reflection and a glow under the
  ball. Checked in Dolphin (2026-12-17, state smb2-stage-159-play.sav, its four vertex alphas poked in RAM): 0x33
  nothing, 0x40 barely, 0x80 a pale film (about 0.36 of white over the wood) with a glow under the ball, 0xC0 most of
  the way, 0xFF opaque white; depth is not it. The copied picture's alpha (TEXA, which the TEV stage multiplies in)
  is 255 everywhere when Dolphin copies to RAM (RGB8_Z24 EFB), and the lane is the same with copies to RAM or to
  textures. With the vertex colour poked black the lane darkens by about the same amount whatever its colour
  (alpha 0.2: -52 -53 -57), which plain alpha blending of (CPREV + TEXC) can't give. The cause is not found; ours
  is unchanged (backlog).
- Game 2's wavy mirror on Bowling 2's lane (stage 159; rend_efc_wavy_mirror_init, make_wavy_mirror_texture,
  make_wavy_mirror_bump_texture, draw_wavy_mirror_surface; view.cpp add_bowling2_reflection, bowling_view2.cpp
  draw_bowling2_mirror, SurfaceKind::wavy_mirror). The scene is drawn reflected about y -0.39 (the stage switch:
  159 and 179 -0.39, 138-140 -0.4, else 0.02) into a 640x224 copy. A bump is drawn from MIR_STAGE179_NEW and MIR_NEW
  (or the bent SOFT_LNE_MIR_NEW_vtx): common model 97's picture at (0.5 + n.x, 0.5 + n.y) / (1 + n.z), n the
  model's normal with y dropped, turned by the view, copied GB8 and read as IA8. The same models are then drawn
  with the copy at the screen place, bent through GX_ITF_8/GX_ITB_STU and the matrix (0, 1.6, 0; 1.2, 0, 0) (s
  from the bump's green, t and u from its blue), colour the copy alone, alpha the constant 0x20 (no colour
  channel, so the vertex colour and alpha don't count), blended SRCALPHA/INVSRCALPHA. Ours had game 1's wave
  mirror there, at 0x60 about y 0.02, so the reflection was three times as strong and set too far down. Checked
  with Dolphin (scratch wavy/dolphin/bowl2.py: sel_ngc's menu_start_bowling as RAM pokes, game type 7, submode
  0xAB; ours `--bowling2 --aspect 4:3`, frame 400 against 400 fields after the poke) at the position select:
  the reflected rocket's columns and the facade fall at the same places on the lane, the strength matches. The
  special mode (bowlingSettings at main_loop lbl_1_bss_1700: mode 2, its level) was shot in both but the lane
  picks differ, so the bend on a bent lane isn't compared. Stage 159's flat-mirror puzzle (above) is not explained
  by this: in the main game g_init_rendefc_for_stage takes the flat mirror for a stage with header mirrors before
  the wavy one, so the wavy code never runs there; in Bowling, where the lane is actually played, its mirror
  models go through the wavy mirror and their vertex alpha 0x33 is never used.
- Monkey Boat's water and its wavy mirror (138-140; boat_wave.c, rend_efc_mirror.c's game type 10 paths;
  src/view/boat_water.cpp, view.cpp add_boat_reflection, SurfaceKind::boat_water and boat_mirror, 2026-12-17).
  The water is the stage's WAVE_GRIDnn_NODISP_vtx models, which are in no stage model list: the stage never draws
  them, so ours had no water at all and the milky green was the river bed. Their material is three layers (the
  128 wave picture multiplied, the same picture added, a 32 grey blob at uv 2 multiplied) on the vertex colour,
  vertex alpha 0 at the banks to about 0x46, blended SRCALPHA/ONE. fn_14_14334 slides layers 0 and 1 from uv 0
  (0.002 and -0.002 across, 0.00375/0.007/0.01 down a frame) and bends both through TAR_IND_MAP_B at 4 x uv 0 +
  4 x the third scroll (0.001/0.002/0.003), matrix (0, 0.03, 0; 0, 0, 0.03), no bias; the waves and whirlpool
  dips move the vertices (in the vertex shader, from the grids' own vertices, up to six dips at once of the
  world's eight). Before the water, rend_efc draws the same grids 0.02 lower showing the reflection at 0x40,
  SRCALPHA/INVSRCALPHA, writing depth; on the boat the surface's indirect stage 0 is overwritten by a second one,
  so the bump is never used: the bend is TAR_IND_MAP_B at uv 0 + (0, 0.002 a frame), matrix (0, 0.2, 0; 0, 0, 0.2),
  no bias. The reflection (fn_14_469C) is the apes, the stage's group 8 alone, lifted 300 while the real camera is
  over the water, and the boats, about y -0.4 (140: the watched boat's water less 0.4), over the clear colour; that
  blue under the 0x40 is most of the water's colour. Grid 19 on 140 has neither bend nor reflection; FALL01-03
  are drawn slid, unbent, when the camera is under y -3. The boats' hulls draw in their place
  (avdisp_draw_model_unculled_sort_none), so they show under the water as the original's do. Checked with Dolphin
  on all three courses (scratch boatwater/dolphin/boat.py, COURSE 0 to 2 poked into boatMenuSettings at main_loop
  lbl_1_bss_1708) at fields 600 and 1200 against ours at 316 and 916: blue with the white streaks on all three.
  Not done: the frustum test (only the 140/150 reach is), fn_14_13144's moving only grids near a camera or ball
  (ours moves all every frame), the water's own items (draw_items) in the reflection. Ours is a touch whiter
  than Dolphin's on Flower Garden Side.
- Balls whose middle is under the plane are left out of the reflection (ball_draw.c); their apes are still drawn,
  as the original's.
- Wormhole fronts (stage 28, 5-1; Dolphin 2026-12-17, ball placed in front of each and rolled through): wormhole 0
  ((-15, 10, -50), yaw 0) and 1 ((0, 0, -154), yaw 0x8000) face -z and +z; from the front the surface shows the far side
  tinted blue, and the ball's approach throws pale blue rings across it. Compared side by side with ours (`--place`,
  below; the Dolphin side by RAM pokes of ballInfo[0] and cameraInfo[0] from smb2-stage-28-play.sav): the far side,
  its tint and the rings match; both frames are drawn, wormhole 1's at the platform's end from the start too. The
  missing effect reported on 5-1 was from a build before the far side went in (07bc7e9). The flash after going
  through was missing: now in, approximate (above).
  `--place F,X,Y,Z,YAW,SPEED` (captures): at frame F player 1's ball is put at X Y Z rolling SPEED a step along YAW
  degrees, the camera behind it; wormhole 1 from the front is `--game 2 --stage 28 --place 420,0,0.5,-146,0,0.2`,
  wormhole 0 `--place 420,-15,10.5,-60,180,0.2`.
- `src/view/jungle_water.cpp`: bg_jun2's waters (the only world whose bg_*.c is ported).
- `src/view/theme2_lava.cpp`, `theme2_lava_air.cpp`: bg_lava ported (2026-12-08, see World 2). The old
  stand-in slide is gone.
- `src/view/theme2_sea.cpp`, `theme2_sea_air.cpp`: bg_wat2 ported (2026-12-08, see World 3).
- `src/view/theme2_pot.cpp`, `theme2_pot_air.cpp`: bg_pot ported (2026-12-08, see World 6).
- `src/view/theme2_whale.cpp`, `theme2_whale_water.cpp`: bg_whale (2026-12-08, see World 4).
- `src/view/load_stage2.cpp`: the theme's light (BgLightInfo) and a hand-set background sun for themes 17, 23
  and 26.
- Game 2's per-theme hooks (`stage2_view.cpp`): `start_stage2_theme` (from load_stage2_view),
  `step_stage2_theme` (view_step after each world step, and View stage's own steps while the world stays),
  on the background's own clock (`background_clock`: the world's steps plus View stage's while the world
  stands, since the original's backgrounds go on in View stage and stand only in the pause menu;
  is_game_paused_and_in_view_stage is 1 when paused and the View event is *not* running),
  `draw_stage2_air` (what follows a viewer's camera, from add_view and View stage). Each player's camera
  (`Stage2Eyes`, the players' then View stage's) is stepped, so split screen and corner views each get their
  own. Lava (17) is the first theme on them; jungle's waters start there too. A new world adds a case in
  each.
- Effects (`effects.cpp`) are game 1's: they run for game 2 stages too, but no game 2 theme spawns any.
- `effects_draw.cpp:244` (lens flare) switches on `StageView::background`, game 1's place number; for game 2
  it is never set. Game 2's theme is now `StageView::theme`; the bumper extras use it (theme 17 done).

Skinned background models (LAV_DRAGON_LAVA_, WA2_SHIP_HO, WA2_ROPE, WHA_WAVE_A_skin, BUB_WASH_*,
POD_LEAVES_) are drawn without bones, i.e. frozen in their rest pose. The renderer already skins GMA models
(`ModelDraw::first_bone`, `Model::rest_inverse`); only the bone motion is missing.

## Shared renderer features

| feature | who needs it | ours | size |
|---|---|---|---|
| Camera-facing textured quads in 3D, additive or alpha, colour per quad, stretched along screen motion (a streak) | lava embers, wat2 bubbles and marine snow, pot vapour | done: `Scene::quads` (`Quad` in `frame.hpp`: corners in camera space, uv per corner, colour, add or alpha, depth test without write, drawn after the scene's models; `Quad::mask`, a second picture's alpha, for WA2_SNOW's two). The streak itself is built in the view (`theme2_lava_air.cpp:add_streak`, `theme2_sea_air.cpp:add_streak`). `Quad::fog` takes the scene's fog by depth: on for wat2's snow and bubbles (wat2_particle_gx_setup); off for the embers, vapour and steam, which the originals draw with fog off (g_something_with_raster_state(0)). Snow, bubbles, embers and the sea's stage and background caustics are left out with two or more views (`split_view`: a scene smaller than the window, corner views too) | - |
| Full-screen textured quad, additive, with a scrolling indirect warp and an alpha per corner | lava glow (no warp, two passes), pot steam, bubble steam | done: `Quad::whole_view`, `Quad::bend` (an indirect picture with its own uv and GX rows), `Quad::corner_alpha` (pot steam) | - |
| Texture matrix per layer (offset, scale, turn), set per draw | lava surfaces and falls (layer 0 V offset), pot foam, spa2 clouds, wat2 lamps, whale caustics | partial: `ModelDraw::uv_scroll`, one offset for the whole model | S |
| Indirect warp of a model's layers by another texture, its own texture matrix, two warp layers | lava (LAV_YOUGAN_INDMAP_A, 2 layers), wat2 sea surface, gear river | done: `SurfaceKind::two_bends` (alpha, blue, green through a 2x3 GX matrix per layer, each with its own offset); `warp` and `ripple` for the one-layer cases. `max_surfaces` is 32 | - |
| Caustics env map on stage, background and ball (light picture x warped pattern) | wat2 (stage, bg, ball), whale (bg) | done for wat2: `SurfaceKind::sea_caustics` (pattern bent by a second picture, times a third by facing; surfaces have three pictures now) and `sea_light` with `ModelDraw::adds` for the ball's added pass; the whale's as `SurfaceKind::light_map` | - |
| The ball's shell and highlight (ball_draw.c ball_envmap_func: the world specular layer's two stages as a shell of the shell colour, its look turned half round on the inside; the outside multiplied by BALL_EDGE's picture) | every ball in game 2 | done: `SurfaceKind::ball_shell` and `ball_shine`, view/ball.cpp draw_ball2 (ball2) | - |
| Mirror render of chosen objects into a texture, sampled through screen projection with an indirect warp | gear river (128x128, + sun highlight layer), whale water (512x256, + pattern + specular) | done: `Frame::reflections` and `SurfaceKind::mirror` for game 1's mirrors; the whale's and the gear river's as `Scene::pictures` mirrors of their chosen objects, bent (`theme2_whale_water.cpp`, `theme2_gear.cpp`) | - |
| Screen copy behind a model, bent by the model's normal map (refraction) | bubble bubbles, bubble spa (story), bns2 glass | done for the bubbles: `screen_copy` (`frame.hpp`), a half-size copy of the scene drawn so far; shapes that show it are drawn last, the scene pass split round the copy (`vk_frame.cpp`). The bns2 glass too (`theme2_bonus.cpp`: the same `refract` surface, its own first picture bending the copy and the shine by `layers[1]`); the spa not yet | - |
| Render passes that make textures from models (offscreen 2D) | whale wave pattern, bubble spa ripples, pot leaf shadows, spa2 arm shadow, spa2 dome specular | partial: `Scene::pictures` (park shadow, whale pattern and mirror, `Scene::aspect` for a view's shape squashed); the pot's leaf shadows still do without (`SurfaceKind::leaf_shadow`); bubble, spa2 not yet | M |
| Projected texture onto stage/background (shadow map from a fixed projection) | pot leaf shadows, spa2 arm shadow, park PAR_PLANE shadows, bg model shadows | done for the park: a scene draws its own pictures first (`Scene::pictures`, `made_picture(n)`, orthographic with `Scene::ortho`), and a `Shadow` with a `picture` lays it on the shadow-taking models through `place`, with GX's 2x box copy to I4 and the gradient falloff in the shader (`shadow_picture`, `shadow_falloff`). The pot and spa2 do not use it yet | - |
| Skinned models posed per frame | lava falls, wat2 sails and ropes, whale water, bubble laundry, pot leaves | done in the renderer; lava and wat2 posed; skinned models keep their bones' parents (`Model::bone_parents`); the rest missing (per theme below) | - |
| Lens flare with occlusion test (read depth at points, fade by what was seen last frame) | pot sun (20 rings), bns2 stars | done for the pot: `Scene::probes` (`DepthProbe`, a camera-space point and a key) become a 3-pixel square each in an occlusion query after all the scene draws; `renderer_probes` gives the last finished frame's answers after the frame fence the renderer waits on anyway, so no stall; main.cpp copies them into `View::probes`, `Stage2Eyes::probes` hands them to the steps. Cutscenes ask none (the pot falls back to on the screen). The bns2 stars the same way (`theme2_bonus.cpp`) | - |
| Light colours and directions changing per frame | electric (teal pulse, turning light 4), bns2 (day/night), whale (mouth open/shut) | partial: the whale's (`light_whale`), the base's (`light_base`) and the bonus stages' (`light_bonus`); electric's teal pulse | S |
| Per-object draw override in the background list (theme draws its own objects, the base skips them: flag bit 16) | every theme below | missing: `draw_object` draws every object the same | S |

## Suggested split (independent jobs, by files)

Each theme gets its own file in src/view (`theme2_lava.cpp`, ...) with its state struct, a start, a step
(from `view_step`, after the world step; view only) and a draw (from `draw_stage2`). The only shared edits are
one call each in `stage2_view.cpp` and `view.cpp`, and one member in `Stage2View`. Job 1 owns the renderer;
the others start with what needs no new primitive (models, bones, scrolls, lights) and take the primitives as
they land.

1. **Renderer primitives** (`src/render/*`, `frame.hpp`, shaders): 3D quads/streaks, the full-screen warped
   quad with corner alphas, per-layer texture matrices, two-layer indirect warp, render-to-texture passes,
   screen-copy refraction. Then the effects that only need them: lava embers, wat2 snow and bubbles.
2. **Fire: volcano and camp** (`theme2_lava.cpp`, `theme2_pot.cpp`, the fire-spark effect in `effects.cpp`):
   bg_lava all parts, bg_pot fires, vapour, steam, soup, leaves, wind, flare, the lava bumper ring.
3. **Water: sea floor, whale, jungle leftovers** (`theme2_sea.cpp`, `theme2_whale.cpp`): bg_wat2 and
   bg_whale all parts.
4. **Bubbles, park, gear** (`theme2_bubble.cpp`, `theme2_park.cpp`, `theme2_gear.cpp`): bg_bubble,
   bg_park's shadows, bg_gear's river.
5. **Space colony, base, bonus, stage-wide** (`theme2_space.cpp`, `theme2_bonus.cpp`, `stage2_view.cpp`,
   `load_stage2.cpp`): bg_spa2, bg_electric, bg_bns2, and the "All worlds" rows (late models, clocks, light
   groups, hard-coded stage shadows), plus the game 2 effects rows not owned by job 2.

## Worlds and themes

Story worlds from `src/world/course2.cpp`, themes from background.c's stageBackgrounds.

| world | story stages | theme (bgId) | code | also in challenge |
|---|---|---|---|---|
| 1 Jungle Island | 201-204, 1-6 | 19 JUN2 | bg_jun2.c | 221-224, 261-264 |
| 2 Volcanic Magma | 7-16 | 17 LAVA | bg_lava.c | 291-299 |
| 3 Under the Ocean | 231-239, 17 | 18 WAT2 | bg_wat2.c | 231-239 |
| 4 Inside a Whale | 18-27 | 32 WHALE | bg_whale.c | 301-310 |
| 5 Amusement Park | 28-37 | 20 PARK | bg_park.c | 206-210, 226-229 |
| 6 Boiling Pot | 38-47 | 21 POT | bg_pot.c | 241-250, 266-269 |
| 7 Bubbly Washing Machine | 281-289, 48 | 25 BUBBLE | bg_bubble.c | 281-289 |
| 8 Clock Tower Factory | 49-58 | 24 GEAR | bg_gear.c | 271-279 |
| 9 Space Colony | 59-68 | 22 SPA2 | bg_spa2.c | 211-215, 251-255, 311-325 |
| 10 Dr. Bad-Boon's Base | 341-350 | 23 ELECTRIC | background.c bg_electric_* | 216-220, 256-260, 326-340 |
| bonus stages | - | 26 BNS2 | bg_bns2.c | 205, 225, 230, 240, 265, 270, 280, 290, 300 |

Not used by any game 2 story, challenge or practice stage: the SMB1 themes 2-16 (bg_jungle, bg_water,
bg_sunset, bg_space, bg_sand, bg_storm, bg_bonus, bg_pilot, bg_master, bg_end). They are game 1's and are
covered by its own audit. bg_guest.c is only billiards and soccer spectators (minigames). bg_park's plain
functions (themes 35, 37) are cutscenes.

Story courses set modeCtrl.courseFlags 0x04000000; several themes start dimmer or add parts with it (noted
per row). "Split screen" below is modeCtrl.unk30 >= 2, as the decomp's findings read it.

## World 2: volcano (theme 17, bg_lava.c, LAV_ models)

Capture: stage 7 play and View stage. Ported 2026-12-08 (`src/view/theme2_lava.cpp`, `theme2_lava_air.cpp`):
the lava churns, the dragon's fall ripples, embers stream round the camera, the screen glows, the wall fires
flicker and throw sparks. Checked by captures of stages 7-16 and 297, View stage of 7 and 297, and 165 Hz
frame runs. Not compared against the real game side by side.

| original | on screen | ours | size |
|---|---|---|---|
| bg_lava.c:lava_draw_embers, lava_embers_tick, lava_embers_init | 96 orange streaks (LAV_FIRE_POWDER_A texture, additive, colour 0.85/0.48/0.3 x alpha) in an 8-unit cell tiled 3x3x3 around the camera, each stretched from where it is to where it was last frame on screen; up to 15 units away, fading at 14-15 and under 1. Rise (+0.0005/frame), jitter, life 30-210 frames, fade in 20%/frame and out over the last 15. More of them where the ground drops away (four raycasts 8 units out from the camera; +0.25 each), and a wind springs toward the drop. Fade as the camera moves fast. Off in split screen (unk30 >= 2); uses camera 0 only | done; off in split screen, each view with its own set; the wind's x+z bug kept | - |
| bg_lava.c:lava_draw_glow, lava_glows_tick, lava_glows_init | Full-screen additive quad of LAV_YOUGAN_LIGHT_A per camera, colour (1.2, 1.15, 1.0) x brightness. Brighter the higher the camera is above the ground below (raycast; full 24 units up) and when looking down, dimmer looking up; follows on a spring. A second, vertically flipped pass fades in near the ground. Texture drifts with the view direction and pulses its scale 1 +- 0.1. Story courses (flag 0x04000000) start at 0.375 | done, a spring per viewer from its own camera (the world's camera, without the player's own look turn) | - |
| bg_lava.c:lava_envmap_scroll, bg_lava_disp (surfaces), bg_lava_init, bg_lava_tick | Up to 24 LAV_LAVABASE_/LAV_LAVA_/LAV_LAVA_FUNSUI_ surfaces: random start offset, own scroll speed u -0.0021, v -0.0042 per frame (x 0.9-1.1), V offset in the texture matrix of layer 0, and an indirect warp by LAV_YOUGAN_INDMAP_A: layer 1 matrix [[0,0.6,0],[0,0,0.6]] scrolled with the V offset, a second layer (when the model has 2+ TEV stages) offset (0.2v, 1.2v) with [[0,0.1,0],[0,0,0.7]]. The lava visibly churns | done (`SurfaceKind::two_bends`; drawn unsorted as the original's sort_never; a LAV_LAVA_FUNSUI_ matches twice and is drawn twice, as in the original). Moves in View stage too, as the original's | - |
| bg_lava.c:lava_fire_deferred_draw, lava_fires_tick, lava_fires_init, lava_draw_fires | Up to 16 LAV_FIRE_ objects: the object itself is not drawn; instead 4 LAV_FIRE_A flames each grow (width to 1-1.5, height 0.75-1.25 x t) and fade over the second half of an 18-frame cycle, staggered by a quarter, each with a random turn; plus a LAV_FIRE_GROW_ glow, flickering 0.95-1.05, pulled toward the camera by its radius so the ground does not cut it. Depth-sorted, no depth write | done; each flame and the glow sort on their own centres, not as one order-table node | - |
| bg_lava.c:lava_fires_tick (sparks) + effect.c BGBTMFIRE_PTCL (type 0x16) | Each fire throws a spark (LAV_FIRE_POWDER_B model) about twice a second: life 30-150 frames, size 4 x object scale x (1-2), up at 0.5-1.5 x scale.y, spinning; sparks rise, jitter, grow toward their size, flicker and fade over the last 15 frames (see Stage effects) | done in `theme2_lava.cpp` (a fixed pool of 128, not `effects.cpp`), so bg_pot's can share it | - |
| bg_lava.c:lava_draw_falls, lava_falls_tick, lava_fall_init_bones | LAV_DRAGON_LAVA_ skinned lava fall: each bone scales 1.15 + 0.15 (sin a1 + sin a2) and turns (y 768, x 1280 x the sines) on two phases spread along the chain, speeds 384-768 and 24-48 per frame, so the fall ripples; same scroll and indirect warp as the surfaces. Only the first fall is drawn in practice (a loop-variable bug in the original) | done: posed per frame from the skin's rest matrices (`Stage2View::skins`), the first fall only as the original | - |
| stobj.c:stobj_bumper_bgspecial_draw (theme 17) | A glowing ring (common model 94, tint 1/0.95/0.8) faces the camera in front of each bumper, scaled by the hit size, pulsing; 5% smaller every other frame | done (`stage_things.cpp:draw_lava_ring`, from `StageView::theme`); seen only from afar (stage 297 is the only volcano stage with bumpers) | - |
| load_stage2.cpp light; background.c bgLightGroups (6/7) | The theme's light groups 6 and 7 for stage and background | partial: we read BgLightInfo and set a hand-written background sun (0.55/0.4/0.4); light groups 6/7 not read | S |

## World 1: jungle (theme 19, bg_jun2.c, JUN_ models)

Capture: stage 1. Waterfalls bend and drift; looks right. Compared with Dolphin at play start (2026-12-17): the falls behind the
goal and their colour match (a still; the bend's motion was not compared).

| original | on screen | ours | size |
|---|---|---|---|
| bg_jun2.c:jun2_waters_draw, jun2_envmap_water, jun2_waters_tick, jun2_waters_init, jun2_water_deferred_draw | Up to 16 JUN_WATER0*/JUN_SPLA_EDGE_* objects bent by their own first texture, drifting; see-through ones depth-sorted without depth write; warp off in split screen; splash edges unwarped in one-screen ord-table draws | done (`jungle_water.cpp`) | - |
| stobj.c:stobj_bumper_bgspecial_draw (theme 2 in SMB2's numbering) | The bird (JUN_PIYO) pops out of bumpers when hit | not applicable to game 2 jungle: SMB2's bumper extras go to themes 2, 9, 17 (findings: "the extras to 2, 9 and 17"); theme 19 has none | - |
| bg_jun2.c:jun2_model_find_proc | JUN_SMOKE_SCREEN_A is found and never used | nothing to do | - |

## World 3: sea floor (theme 18, bg_wat2.c, WA2_ models)

Ported 2026-12-08: `src/view/theme2_sea.cpp` (current, sails, ropes, caustics, sea top) and `theme2_sea_air.cpp`
(vents' bubbles, lamps and glows, marine snow), on the view's own seed, stepped with the world and on in View stage
(still in the pause menu), as the original's tick. Checked by captures of stages 231, 232, 235 and
238 (`--fps 60`, consecutive frames, and View stage). Differences: the vents' bubble rate looks only at the players' cameras without the stage tilt. Since
2026-12-08 snow, bubbles and the stage and sail caustics are off in split screen and the particles take the fog,
as the original's.

| original | on screen | ours | size |
|---|---|---|---|
| bg_wat2.c:wat2_envmap_stage, wat2_envmap_bg, wat2_envmap_ball, wat2_add_caustics_tev, wat2_caustics_tick, wat2_light_assign | Caustics on everything: the KAIMEN texture warped by WA2_SUIMEN_TEST_HI_CONT (ind 0.2; bg 0.15), two layers drifting on sines (scales 1/9 and 0.078, wobble +-10%), times a light gradient (WA2_LIGHTMAP_GRAD) by facing, added to the stage and background; added (ONE, ONE) to the ball at 3x scale. Stage and bg only with one screen | done: stage (models, goals, wormholes), the sails (the only bg objects with flag bit 24), each ball's outside (game 2's own, ball_draw_callback's model; ball2); also in split screen | - |
| bg_wat2.c:wat2_bubblers_tick, wat2_bubbles_tick, wat2_draw_bubbles, wat2_bubble_deferred_draw | WA2_POKOPOKO vents whose y scale > 1 emit bubbles in proportion to (scale.y - 1) and how big the vent looks on screen; bubbles float up (-0.008 gravity), follow the current, grow to 1-4.5 x the WA2_SNOW size, live 120-195 frames, drawn as camera-facing streaks to pos - 2 vel, depth-sorted. Up to 512. Off in split screen | done (sorted among themselves, after the scene's models; on in split screen) | - |
| bg_wat2.c:wat2_snow_tick, wat2_snow_deferred_draw | Up to 128 marine snow flakes in a 10-unit cube tiled 3x3x3 around the camera, drifting with the current, sinking slightly, stretched by motion, fading out at 10-11 units; how many follows the stage clock (1 - time left). Game type 9 keeps 8 | done (none at the start: it builds up as the clock runs; off the courses it swells on a sine) | - |
| bg_wat2.c:wat2_envmap_surface, wat2_draw_surface | WA2_KAIMEN sea surface overhead: position-generated texture coordinates drifting with the bg timer, warped by WA2_SUIMEN_TEST_HI_CONT (ind [[0.2,-0.01,0],[0,0.2,0.1]] x 1/2) | done: `SurfaceKind::sea_top` (the lit colour times the bent picture) | - |
| bg_wat2.c:wat2_sails_tick, wat2_sail_deferred_draw, wat2_sail_init_bones, wat2_sails_init | Up to 4 skinned WA2_SHIP_HO sails: bones are point masses on springs, gravity, pushed by the current; billow. With caustics | done | - |
| bg_wat2.c:wat2_ropes_tick, wat2_draw_ropes, wat2_rope_init_bones | Up to 12 skinned WA2_ROPE ropes swaying in the current, 98-102% of their length, twisting | done | - |
| bg_wat2.c:wat2_sails_tick (current) | One current for the stage: swings between a low and a high speed, sways sideways, turned by WA2_SHIP's rotation; speeds up 1.5-2.5x once at 11 seconds left. Drives bubbles, snow, sails, ropes | done (as the original, only on stages with sails) | - |
| bg_wat2.c:wat2_draw_lights | Each vent: a lamp (WA2_POKO_LIGHT, its texture scrolling with the vent's own u/v swing) and a glow (common model 95, 3.5 x radius) pushed toward the camera; a second glow on top when scale.y > 1, grey min(1, 0.75 (scale.y - 1)). Drawn also in split screen | done (common.gma is loaded with the stage for model 95) | - |
| bg_wat2.c:wat2_obj_find_proc (WA2_FISH) | Found by prefix, nothing done with it | done (nothing to do) | - |

## World 4: inside the whale (theme 32, bg_whale.c, WHA_ models)

Ported 2026-12-08 (`src/view/theme2_whale.cpp`, `theme2_whale_water.cpp`): the water's bones swell and
ride over the WAVE_BALLs, the light follows the mouth, the balls' shells are blue (ball_set_shell_color on game 2's own balls, ball2); the water shows its mirror bent by
its wave pattern with its shine; the light map drifts over the `_ltmp` objects. Checked by captures of stage
18 (play, a `--fps 60` movie with frames 2 apart, debug views of the pattern and mirror pictures).

| original | on screen | ours | size |
|---|---|---|---|
| bg_whale.c:whale_wave_bones_tick, whale_wave_init_bones, whale_balls_tick, whale_draw_wave | WHA_WAVE_A_skin water: every bone bobs on three sines (amp 20-40) with a phase running along the surface, turns and scales a little, and is pushed up and aside by the WAVE_BALL_ spheres riding the water | done (`step_bones`; poses blended between steps); WAVE_BALL_ hidden as the original. The balls' world place is tested against the bones in the water's space, as the original does | - |
| bg_whale.c:whale_wave_gx_setup, whale_wave_deferred_draw, whale_make_refl_tex, whale_make_pattern_tex, whale_efc_draw, whale_wave_tick | The water shows a mirrored render of the whale's insides (512x256, black fog) bent by a wave pattern made each frame (WHA_WAVE_PAT_C twice, scrolling, 256x256), plus a specular map (WHA_WAVE_SPEC_A) and the pattern added; additive-style blend | done (`theme2_whale_water.cpp`: two `Scene::pictures` a view, drawn at the view's own shape squashed (`Scene::aspect` -1); `SurfaceKind::whale_pattern` and `whale_water`, the model's own unskinned normal in the shader; layers and shine offset blended between steps). Differences: the mirror is lit by the scene's lights, not light group 5; the camera's projection offset (sub28.unk28/2C) is not applied, as nowhere else; in every view, also split | - |
| bg_whale.c:whale_light_tick, whale_light_init | As the mouth (WHA_MOUTH_A) opens (its y), the ambient and light 1 move from a dark blue set (0.0625/0.075/0.1 ambient on normal courses) to light (0.4 grey, light 1 white) and back, on slow rates | done (`light_whale`: the scene's ambient and its first light, the stage's sun; Story's lighter set) | - |
| bg_whale.c:whale_envmap, whale_caustics_tick, whale_light_assign | Caustics on the background: WHA_LIGHTMAP_A warped by WHA_WAVE_PAT_B (ind 0.4), two layers drifting, faster while the mouth is open | done (`SurfaceKind::light_map`). The stage writes TEVREG1 and is the last TEV stage (no post colour on background objects), and the TEV gives out the last stage's register, so the `_ltmp` objects (no layers, vertex colour, SRCALPHA/ONE) show the light map alone, unlit, at their vertex alpha; avdisp's own REG1 use (the two-stage view specular) comes before it and is overwritten | - |
| bg_whale.c:bg_whale_init | Ball shell tinted (0x5B, 0x9C, 0xC1) inside the whale (ball_set_shell_color); white again after | done (`tint_whale_balls`: every shell draw's colour; the original tints only the shell's texture stage) | - |

## World 5: amusement park (theme 20, bg_park.c, PAR_ models)

Ported 2026-12-08 (`src/view/theme2_park.cpp`): the planes' shadow, the only thing bg_park.c adds. Checked by a
`--fps 60` movie of stage 28 (the shadow crossing the stage's far end in the fly-in) and View stage.

| original | on screen | ours | size |
|---|---|---|---|
| bg_park.c:park_shadow_init + background.c g_draw_bg_model_shadows | Up to 8 PAR_PLANE objects (the flying planes) cast projected shadows (64x128 I4) on the stage, rendered from the light; not on stages 229 and 30 | done (`theme2_park.cpp`: the box and ball round the planes, the picture drawn white from the light, the size and fog fade, 0.75 x (1 - ambient)); one view only, as the original. The visibility test of the shadow's reach is only "in front of the camera" | - |
| background.c animate_bg_objects | Everything else in the park is keyframed background objects | done (as all bg objects; see "All worlds" for clocks) | - |

## World 6: boiling pot (theme 21, bg_pot.c, POD_ models)

Ported 2026-12-08 (`src/view/theme2_pot.cpp`, `theme2_pot_air.cpp`), on the view's own seed, still while the
world stands outside View stage. Checked by captures of stages 38, 40, 42, 44, 46 (play, `--fps 60` frames, View
stage orbiting 38). Differences listed per row.

| original | on screen | ours | size |
|---|---|---|---|
| bg_pot.c:pot_fire_deferred_draw, pot_fires_tick, pot_draw_fires | Up to 8 POD_FIRE_ fires: four flames of the fire's own model growing and fading in turn (as lava's), no glow; the object itself is not drawn still | done (lava's `step_lava_fire`, `draw_lava_flames`); each flame's alpha is its own, where the original's set_alpha carries over to the next flame | - |
| bg_pot.c:pot_fires_tick (sparks) + effect.c BGBTMFIRE_PTCL | A spark (POD_FIRE_POWDER_A) every 30 frames per fire, size 0.6 x scale x (1-2) | done (lava's spark pool and draw) | - |
| bg_pot.c:pot_vapour_tick, pot_vapour_deferred_draw, pot_draw_pods | 16 puffs per pot (POD_SUIJOKI_ texture, additive camera-facing quads) rise, drift with the wind, grow then shrink, spin, fade; fade out as the camera comes over the pot. Some stages (0x27, 0xF2, 0xF3, 0xF7, 0xF9, 0x10B, 0x10C) show them only in some passes | done: additive quads, no fog, fading over the pot by the eye through the pot's own (scaled) turn as the original's rigid inverse; off on the listed stages (their flag-1 passes are not ours) | - |
| bg_pot.c:pot_steam_deferred_draw, pot_steam_tick, pot_draw_steam | Screen steam (POD_YUGE_A): full-screen additive quad warped by itself, per camera, strong near a pot and near the ground, pushed by the wind. Story courses start at 0 | done: `Quad::bend` (GX's indirect rows on alpha, blue, green less 128) and `Quad::corner_alpha`, its picture turned over as the original's corners; it steps for each viewer, also for View stage's camera while the world stands, as the original's | - |
| bg_pot.c:pot_pod_deferred_draw, pot_pods_tick, pot_pods_init | The soup (POD_POD_SUIMEN_A) darkens toward a random colour with added brightness as the clock runs out; the foam (POD_POD_AWA_A) scrolls and squashes (scale 1 - 0.7 heat) | done: both drawn at the pot, sorted as one at the soup's middle, no depth write; the foam's slide and squash through `ModelDraw::uv_scale_v`; the soup's added brightness goes to its alpha as the original's post-add colour | - |
| bg_pot.c:pot_flare_deferred_draw, pot_flare_init | Sun flare: 20 POD_RENZ_FREA_ rings in a four-turn spiral around POD_SUN_, each faded by a depth read at its point (last frame's), plus a big glow over the sun that grows as more rings are seen | done: a depth probe per ring at the sun's front (its centre + the unscaled model radius toward the eye, the original's fn_1_118164 depth), asked in the draw and read a step later; the ring turn's sx, sy are the original's (proj[1] x / z: negative right of the middle, which ours had the other way) over the view's own width (`EffectViewer::aspect`), not 16:9. As in the original, with the camera nearer the sun than its model's radius (stages 41, 44 in play: 2750 against 3098) no ring is seen, so no flare | - |
| bg_pot.c:pot_leaves_tick, pot_leaves_deferred_draw, pot_leaves_init | POD_LEAVES_ (skinned) sway, each bone on three sines whose speed and size grow with the wind | done | - |
| bg_pot.c:pot_make_shadow_tex, pot_envmap, pot_light_assign, pot_shadow_tick | Up to four POD_SHADOWMAKE_ leaf-shadow textures swaying with the wind, multiplied into one 128x128 texture each frame and projected from above onto the background objects | done without the texture pass: `SurfaceKind::leaf_shadow` multiplies up to three pictures (stage 38 has two) straight from the projection, on the flag-0x01000000 objects (rock, stove, table, tents, glasses, firewood, pots, trees); not the RGB565 128x128 blur | - |
| bg_pot.c:bg_pot_tick (wind) | Wind switched on and off at random every 0-4 s, toward a direction picked at load, 0.25-1 strength; drives leaves, shadows, vapour, steam | done | - |

## World 7: washing machine (theme 25, bg_bubble.c, BUB_ models)

Capture: stage 282 (48, 281, 284 and 288 have no BUB_WASH_TS, so no bubbles, as the original). Ported
2026-12-08 (`src/view/theme2_bubble.cpp`); checked by stills at 1200 frames and a `--fps 60` movie of the intro
fly-over (bubbles drifting and bending the roof and fence behind them, the laundry hanging and swinging).

| original | on screen | ours | size |
|---|---|---|---|
| bg_bubble.c:bubble_bubbles_tick, bubble_bubbles_deferred_draw, bubble_envmap | Up to 64 BUB_BUBBLE spheres rise from BUB_WASH_TS, drift with the swirl, wobble (height springs, width = size^2/height) and roll; drawn as refraction: a half-size copy of the screen bent by the bubble's normal map, fading in from depth 5 to 15. More bubbles as the clock runs out | done: `screen_copy` (a half-size copy of the scene drawn so far; what shows it is drawn last, the scene pass split round the copy) and `SurfaceKind::bubble`. The bubbles come out round the maker's middle turned as a direction (its place left out), as the original's tf_vec does. Differences: the copy is made after all the scene's sorted shapes, not at the bubbles' place in the order; the fade multiplies after the TEV, not before | - |
| bg_bubble.c:bubble_cloth_tick, bubble_draw_cloths, bubble_cloth_init, bubble_current_tick | Laundry (BUB_WASH_T_SHIRT, _TOWEL, _SKIRT, _SHEET, up to 16, skinned) flaps: bones on springs, gravity, pushed by the swirl current | done | - |
| bg_bubble.c:bubble_draw_spa, bubble_spa_envmap, bubble_make_ripple_tex, bubble_spa_tick (story courses only) | BUB_SPA water: ripples (scene models 17-19) spread where the monkey's hands, feet and head meet the water and at random every 16 frames, drawn into a 128x128 texture that bends a screen copy behind the water | missing: it follows a cutscene's ape (joints at y -320) and the scene file's ring models; `screen_copy` is there for it | L |
| bg_bubble.c:bubble_steam_draw, bubble_steam_tick (story only) | Screen steam (scene model 20's texture) near the spa, warped, additive | done: view/theme2_bubble_spa.cpp step_spa_steam, draw_spa_steam (`Quad::bend`, `corner_alpha`), the effects model 20 picture as the ripples' (polish15) | - |

## World 8: clock tower factory (theme 24, bg_gear.c, GEAR_ models)

Capture: stage 49 (the river is out of the window, past the town). Ported 2026-12-08 (`src/view/theme2_gear.cpp`);
checked by a `--fps 60` movie of the fly-over and a still with the shader showing the mirror alone (the bridge's
arches mirrored under it). No stage has GEAR_SUN: the sun is always the fixed point scaled by GEAR_SKY.

| original | on screen | ours | size |
|---|---|---|---|
| bg_gear.c:gear_mirror_render, gear_river_draw, gear_envmap_river, gear_river_tick | GEAR_RIVER shows a 128x128 mirrored render of GEAR_SKY, GEAR_GROUND*, GEAR_CATSLE*, GEAR_SKY_UP, GEAR_BRIDGE* bent by two drifting GEAR_RIVER_TEST layers, with a shimmer factor and the sun's reflection (common model 95's texture) placed at the sun mirrored in the river | done: a `Scene::pictures` mirror as the whale's (drawn at 128x128, not 256x256 copied at half) and `SurfaceKind::gear_river`. The sun's shine is not seen in our captures (its place depends on the view); its picture repeats, so the original's s - 1.5 lands mid-picture | - |
| bg_gear.c:gear_sun_tick | Where the sun is for the highlight (GEAR_SUN, or a fixed point scaled by GEAR_SKY) | done | - |

## World 9: space colony (theme 22, bg_spa2.c, SPA_ models)

Capture: stage 59, the fly-over (`--fps 60` movie) and the overview at 620 frames. Ported 2026-12-08
(`src/view/theme2_space.cpp`); the shadow checked with a still that paints the shadow picture over the colony (the
arm's shape falls on the ring and town).

| original | on screen | ours | size |
|---|---|---|---|
| bg_spa2.c:spa2_cloud_deferred_draw, spa2_clouds_tick | Up to two SPA_CLOUD_STAR_ star-cloud layers, texture drifting (+-0.0017/frame), each drawn twice: dim (0.2, 0.2, 0.25), then 15 units up full bright; once in mirror passes | done (the drift through `uv_scroll`, so only on layers marked to scroll) | - |
| bg_spa2.c:spa2_render_shadow, spa2_envmap_shadow, spa2_draw_objs | The rotating arm's shadow (SPA_CORO_SHADOW_A rendered orthographically from light 0 into 320x224) multiplied onto the colony parts (arms, centre, dome, rings) | done: a `Scene::pictures` orthographic view from light 0 fitted to the box's corners (kept as the stage loads), `SurfaceKind::colony_shadow` (colour x (1 - picture)); 320x224 drawn, not 640x448 copied at half | - |
| bg_spa2.c:spa2_render_dome_spec, spa2_draw_dome_boxes | Dome highlight: DOME_SPEC models rendered four times a quarter turn apart into 128x128, added onto the DOME_BOX models; stages 254, 311, 314, 318, 320, 321, 324 leave out parts B and C | done (`SurfaceKind::dome_light`). Difference: the shine models are not darkened by the arm's shadow (a made picture can't read another) | - |
| bg_spa2.c:bg_spa2_disp | Background light group 4 | done: group 4 is LIGHT_GROUP_DEF_GMAT, a copy of the default group (light.c s_u_lightGroupSomethings), so the colony is lit by the stage's light and the theme's ambient, as ours is (theme 22 has no background sun). Stage 59 compared with Dolphin at play start: same | - |

## World 10: Dr. Bad-Boon's base (theme 23, background.c bg_electric_*)

Compared with Dolphin at stage 341's play start (2026-12-17): same teal walls and pool light. Capture: stage 341 (`--game 2 --stage 341 --fps 60`, frames 330-420: the walls' green goes 84 to 54 and back). Ported 2026-12-08 (`src/view/theme2_base.cpp`).

| original | on screen | ours | size |
|---|---|---|---|
| background.c:bg_electric_disp | Both background light groups' (6, 7) ambient pulses between teal (0x00, 0x99, 0x7F) and dark teal (0x00, 0x59, 0x4C), a 3 s sine | done (`theme2_base.cpp:light_base`): the background and foreground objects take it as their own ambient (`ModelDraw::own_ambient`), smooth between steps; the stage keeps the theme's | - |
| background.c:bg_electric_tick | Pool light 4 (the background's own light, s_bgLights theme 23: (0.75, 1, 0.9), rot x -20608) turns about y, one turn per 10 s | done (`light_base` turns `background_sun`) | - |

## Bonus stages (theme 26, bg_bns2.c, BNS_ models)

Ported 2026-12-08 (`src/view/theme2_bonus.cpp`). Checked by --fps 60 movies of stage 205: day to night at
frames 700-1000 (the sky turns at 13 s, night 15-28 s, stars lit 18-29 s), the fly-in at night with the
clocks moved on by a throwaway edit, and the glass beside the old magenta-lit vase. Not compared against the
real game side by side, but for stage 205's play start by day against Dolphin (2026-12-17): same.

| original | on screen | ours | size |
|---|---|---|---|
| bg_bns2.c:bns2_sky_tick, bns2_sky_init | Day and night follow BNS_SKY's turn: light 4's direction turns with it, light 1 and the ambient move between day white and night blue on springs | done (`theme2_bonus.cpp` step_sky, light_bonus): the sun eases from the table's magenta, its way 0.1 a step toward the turned sunDir; light 1 and the background's ambient spring as the original, blended between steps | - |
| bg_bns2.c:bns2_stars_draw, bns2_flares_draw | Up to 32 BNS_STAR_LIGHT stars drawn, then each flares (its own model again, bright, turned with its screen position, 0.5-1 size) by how much of two test points was seen last frame (depth reads) | done: stars draw writing no depth, sorted; each viewer's two probes a star (offsets from a fixed seed, as RAND_FLOAT's) ease its brightness; the flare is drawn last, depth ALWAYS. Brightness is kept per viewer (the original's is one for all cameras) | - |
| bg_bns2.c:bns2_glass_draw | BNS_GLASS objects refract what is behind them (half-size copy, tinted 0xD0/0xD0/0xF0, three indirect scales) | done: `SurfaceKind::refract` with indScale0 and indScale2 from the glass's own first picture. The shine is always common 95 (fn_1_993C takes a shape's own env layer if it has one; not checked for BNS_GLASS); the light is the background's sun | - |
| bg_bns2.c:bns2_clouds_draw | BNS_SKY_KUMO_ clouds drawn after the other background objects | done: Sort::none after the background | - |

## All worlds: stage and background drawing

| original | on screen | ours | size |
|---|---|---|---|
| stage_draw.c:draw_late_stage_models, g_draw_collision_triangles | Stage models with flag 0x8 are drawn late through the ordering table, depth test on, no depth write, with their group's texture scroll | missing: `stage2_view.cpp` draw_group skips flag-8 models entirely (`if (id < 0 \|\| (model.flags & 8)) continue;`). Which stages have them was not checked | S |
| background.c:animate_bg_objects (clocks) | Each background object picks one of four clocks by animFlags bits 14-15 (0 and 3: background timer; 1: counts while the stage timer runs, reset otherwise; 2: counts in game submode 0x3B), or the stage timer itself with flag 1<<6 | partial: every object runs on the world tick (`stage2_view.cpp` draw_object) | S |
| background.c (bg light groups 11+n, bits 28-31 of the object flags), bgLightGroups | Background objects can carry their own light group; themes 17, 23, 26, 34 use light groups 6/7 for stage and background | missing: one stage light and one hand-set background sun | M |
| background.c:g_draw_bg_model_shadows (from polydisp.c draw_stage_shadows) | Background models cast projected shadows (the park's planes use it) | done for the park (the only world that registers a group) | - |
| stage_draw.c:g_handle_hardcoded_special_case_stages: g_smth_hardcoded_for_meltingpot (30, 263), g_smth_hardcoded_for_totalitarianism_and_meltingpot (15, 229), g_smth_hardcoded_for_trainworm_and_nintendo (320) | Hand-placed shadows: a dark disc (common model 103) under each anim group with collision spheres (30, 263); a shadow model dropped along the light from 16 spots (15: stage model 6, 229: model 52); a shadow (stage model 79) under every group but the first (320) | done (`stage2_by_hand.cpp`, 2026-12-17); 15 compared with Dolphin | - |
| stage_draw.c 340 and 348 special models | Box sides seen from outside; Melting-Pot style shells ordered by eye and ball | done (`draw_special` for 340; `draw_stage348_shells` sorts 348's two lots by the ball as the original, 2026-12-17; compared with Dolphin) | - |
| stage_draw.c anim group texture scroll (0xD8); background object scroll (StageFlipbookAnims +0x10) | Scroll in texture units a second | done (`slide`) | - |
| stage_ev.c animate_stage_fog | Fog keyframes | done (`set_fog`, on the groups' clock since 2026-12-17; no fog stage compared with Dolphin) | - |
| stage_shadow.c | Goals, wormholes and flag-1 stage models cast texture shadows (one screen; a white circle in split screen); tint 0.75 x (1 - background ambient) | not checked in this audit | - |

## Stage effects (effect.c and its spawners) during play

| original | on screen | ours | size |
|---|---|---|---|
| effect.c:effect_bgbtmfire_ptcl_main/_draw (type 0x16), spawned by bg_lava.c:lava_fires_tick and bg_pot.c:pot_fires_tick | Fire sparks: a model (LAV_FIRE_POWDER_B / POD_FIRE_POWDER_A) facing the camera, turned by rotZ (spin slowing x0.98), size growing 10%/frame toward its target, x(0.8-1.0) flicker; rise (vel.y += 0.024, drag 0.99) with a jitter as big as the speed; colour (0.85, 0.48, 0.3) x flicker 0.1-1, fading over the last 15 frames (green and blue faster, so they redden); no depth write | done for lava and the pot (`theme2_lava.cpp`: LavaSpark, step_lava_sparks, draw_lava_sparks; the pot keeps its own pool) | - |
| stobj_goal.c:stobj_goalbag_coli | Hitting the goal bag: two rings of stars (type 5) 16 + 16 x impact, at most 24, and sparks 12 + 12 x impact, at most 18, on the bag's surface; the second ring half as fast | missing: our party ball isn't solid to the ball, so there's no impact. The ring we threw when it opened is gone (the original throws none then) | S once the bag is solid |
| stobj_goal.c:open_goalbag + effect.c paperfrag | 160 paper pieces (130/100/70 in competition with 2/3/4 players), life 210-270, models 0x46-0x4A picked at random, size 0.5-1, half to all of (bag radius - paper radius) out from the middle in a random way, moving with the ball that opened it | done for 160 (`effects.cpp` add_party_burst, 2026-12-08); the bag's own move is not added; the competition counts are not used | S |
| ball.c:ball_set_strongcoli_efc (COLIFLASH, COLISTAR_PARTICLE, COLI_PARTICLE), ball_set_highspeed_efc; effect.c:effect_coli_particle_* | Hard knock flash, stars and sparks; sparks off a fast ball: a line from the spark back 1.5 x its move on the screen in a frame, last frame's camera (with its own stage lean about its own ball) for the tail, 1.5-4.5 px of 640, additive, bright head (255 x 0.9/0.8/0.4) to dim tail (96/88/8); first shown a frame after it is made | done (`effects.cpp`, `effects_draw.cpp`; fixed 2026-12-08: the streak was taken through one lean for both frames, which stood every streak upright at speed) | - |
| ball.c:ball_effect (LEVITATE), effect.c:effect_levitate_*; game.c:smd_game_extra_tick | Goal sparkles: from the moment the ball goes through, one every other frame, every frame as it rises; each drifts down onto the floor and shrinks there. Game 2's: common.gma model 38 (CROSS_LIGHT), 60-74 frames, size and alpha twinkle on a 10-13 frame period, 0.1875 grown by the square root of its distance. Every 3 frames under the ball in the Extra intro | done for the goal (`effects.cpp`, 2026-12-08); the Extra intro's not checked; competition's every-4th-frame rule not used | - |
| item_coin.c, effect.c get_banana / holding_banana | Banana picked up flies to the counter | done (`stage_things.cpp`) | - |
| stobj.c bumper hit ring (common model 94), switches' glow, goal tape (LCD timer from common models 50-59/78-87) | as in the original | done for bumpers, switches and tape (`stage_things.cpp`, `stage2_view.cpp`, `goal_view.cpp`) | - |
| effect.c PIYO | Stars round a dizzy monkey's head: spawned only by scene_ape.c (story scenes), not during stage play | out of scope | - |
