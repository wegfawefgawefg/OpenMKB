# Architecture

```
disc image ─ src/disc ─ src/formats ─┐
                        src/stage ───┴─ GameData (never changes)
                                            │
devices ─ src/input ─ Inputs ─ src/net ─ step_world(World) ─ src/world
                                            │
                              src/view, src/screens, src/audio
                                            │
                                  Frame ─ src/render ─ window
```

| Folder | Holds | May use |
|---|---|---|
| `src/math` | vectors, matrices, the originals' trig and square roots | nothing |
| `src/disc` | the player's disc images, read in place | nothing |
| `src/formats` | models, pictures, animation files to plain structs | math, disc/big_endian.hpp |
| `src/stage` | stage files to `Stage`; `GameData` | disc, formats, math |
| `src/world` | `World` and `step_world`: party, balls, rules, modes | stage, math |
| `src/input` | pads, keyboard and mouse to `PadInput` | world/inputs.hpp |
| `src/net` | parties: the host's world sent as snapshots, clients' guesses (docs/netcode.md) | world |
| `src/view` | the 3D picture: poses, monkeys, effects, backgrounds | world, formats, render/frame.hpp |
| `src/screens` | the 2D: HUD, menus, text | the same |
| `src/audio` | sounds and music | world, disc |
| `src/render` | Vulkan; draws a `Frame` | formats |
| `src/report` | bug reports | |

The first five build without a window (`-DOPENMKB_SIM_ONLY=ON`).

## The world

`World` is the whole game the party shares, menus included. Everyone steps the same world from the same inputs, so moving
through the menus as a group needs no extra work: the leader's pad moves the cursor in every copy. What is only
yours (settings, your monkey picker, the corner views) lives outside it in `State`, and reaches the world as a `Command`.

It is plain bytes, so a snapshot is a copy, its check a hash, and what goes to a client is its bytes XORed with the last
ones it holds.

A `Player` is a person; a `Ball` is a ball. A player can have many balls (multi ball), so nothing may assume ball
number = player number.

Cameras that steer (a ball rolls relative to the camera) are in the world. Cameras that only look are in the view.

## A frame

`main.cpp`: pump input, talk to the party (`session_update`), run fixed steps, build the `Frame`, draw it.

A step is `session_step`. Alone or hosting it steps the world once. On a client it steps its guess on once, or, when a
snapshot of the host's world has come, starts again from it and steps the inputs the host hasn't used yet (none while
the first world is still coming). The view, HUD and sound then get `State::seen` from `session_seen`: the world with the
cues that haven't been played yet, so nothing sounds twice when a tick is stepped again, and a correction eased out of
where the balls are drawn.

Menus: the party's are in the world (`src/world/menu.cpp`, drawn by `src/screens/menus.cpp`). A player's own pages are
`State::pages` (`src/screens/pages*.cpp`); while one is up that machine's pads do nothing in the world. A new game mode is
an item in `world/menu.cpp` and a `Screen`.

Both games' menus are one. The first page, Main game (every course of both) and Party games (every party game of both)
are shared, drawn in `src/screens/menus_front.cpp` with each item's own game's picture and its game's logo at the row's
left. A new party game is a `PartyGame` value (`src/world/world.hpp`; game 1's six, then game 2's twelve, rows of six),
`true` in `menu_ready`, a case in `take_item` opening its options page (`src/world/menu.cpp`), and its name and picture
in `party_name` and `draw_party_game` (`menus_front.cpp`). What was picked from the shared pages has its own game's look:
`src/screens/theme.cpp` says whose (`menu_theme`), and `Canvas::look2` turns `draw_wood`, `draw_title` and the pages'
rows into game 2's. Game 2's backdrop is its menu stage in 3D (`src/view/menu_stage.cpp`), drawn first by `main.cpp`;
game 1's is a picture over it. How much of each shows is `State::backdrop`, a spring stepped every frame in `main.cpp`:
on Main game and Party games it follows the game of the item under the cursor (game 1's garden grows away as game 2's
stage camera swings down from the sky), elsewhere on the shared pages the two take slow turns. The menu songs follow it
with `audio_music_cross`, which keeps the song before playing unheard so it comes back where it was.

2D: everything is drawn on the originals' 640x480 screen through a `Canvas` (`src/screens/draw.hpp`). The player's UI
size, `Settings::ui_scale`, is `Canvas::zoom`, applied in `draw_quad` and nowhere else, so a new HUD gets it by drawing
through the canvas. `main.cpp` sets it: a HUD grows about the corner of the screen's third it is in (`Zoom::corners`,
up to 200%, more in split views, but only as far as its corners have room in that view: `corners_zoom`), names
over balls about themselves, and menus, pages and whole-screen results about the middle, never past 100%. A group
that reaches into the next third sets `Canvas::group_x`, `group_y` so all of it grows about one corner. Pictures
of our own go through `canvas_sprite`, 3D in 2D through `draw_show_monkey`, both zoomed. All 2D is over all 3D: where 3D must lie on a picture (Story's stage board), the picture goes into the scene as a flat square (`src/screens/story_board.cpp`). Backdrops opt out. Lay words out by `text_width` (`src/screens/text.hpp`) or squeeze them
with `draw_words_fit`, with 16-letter names and 8 players in mind. A button is never written as a letter: words carry a
token for the game action, `"{accept} Choose"`, and `src/screens/prompts.hpp` draws the button, key or stick of the
device that seat used last (`src/input/prompts.hpp`), in pictures built in the discs' look (`glyphs.cpp`).

The minimap (`src/view/minimap.cpp`, one for each game: View::minimap and minimap1) is a scene after the first
view's, over its bottom right: add_view notes where the stage's and its things' models are, and the map copies them
into its own camera; it is stepped from `main.cpp` with the HUD's moment (a goal or fall closes it) and the seat's
accept (the zoom), and from the how-to (`screens/attract_howto.cpp`, by its script). The face and bubble on it are
quads `draw_minimap_face` puts into the map's scene, so the ring's depth hides them as the original's does.

Game 1's attract loop plays the disc's built-in replays (screens/attract_replay.cpp): a World of its own, filled
from the recorded frames by the title page's steps and never stepped by step_world, which the view draws in the
party's place while the title is up (main.cpp skips the party's view_step then; title.cpp gives the view the
party's world back when it ends). Its how-to (screens/attract_howto.cpp) is the same kind of World, but stepped:
it calls the stage's own parts (step_groups, step_ball, step_things, step_goals, the camera, step_monkey) with
the stage leaned by a recorded stick, so its ball really rolls; step_world isn't used because the how-to's
script, not the rules, decides what happens at the goal and a fall. The two opening demos (attract_demo.cpp,
attract_demo2.cpp) are the same again, run by their scripts. Game 2's draws its apes outside a ball, its banana and
its words itself (attract_demo2_draw.cpp), into the view's scene after view_frame; their characters and models are
kept in TitleAttract::cast2 between loops so they are read and put up once.

## The disc

There is no extraction. The game opens the images and reads files as it needs them.

## Game 2's monkeys (apes)

Game 2 rebuilt the monkey: a skeleton per character, motions per scene and a motion state machine (decomp2:
new_ape.c, ape_anim.c, ape_mal.c). `src/formats/ape2.*` reads the files: `skel.ska` (body skeletons),
`ape/<chara>_<scene>.mta` (body motions, falling back to `_main.mta`), `<chara>_hand.mta` (names only),
`<chara>_common.mal` and `<chara>_<scene>.mal` (state machines). Scenes are `ape_scene_names` (1 "main", 21
"futsal", ...; `ape_scene_number` by name). `ape_state_frames` gives a state's motion length from the plain data.

`src/view/ape2*` is one ape as plain structs, stepped by the view once a world step:
- `load_ape_character(ApeCharacter&, disc, renderer, chara, scene, detail, small)` once per character and scene
  (files and models), `start_ape(Ape&, files, shirt)` per ape.
- Each step, like the originals' modes: `ape_ask(ape, files, scene, state, sub)` (scene 0: the common MAL's
  states; the scene's own otherwise; the modes may also set `ask_scene/ask_state/ask_sub` directly as the
  original does), `ape_ask_frame`, `ape_ask_blend`, `ape_set_speed`, `ape_set_mirror_table` +
  `ape_set_mirrored`, `ape_sub_flags`, `ape.facing`, `ape.pos`, then `step_ape`. Read back with `ape_frame`,
  `ape_in_state`, `ape_in_sub`, `ape.flags` (0x2000: the motion has ended), `ape_motion_frames`.
- `draw_ape(ape, files, place, part, scene)`; `ape_bone_place` gives a body bone in the world (a hand, for what it
  holds).

The view owns this; it is not deterministic (slerp uses libm) and the world can't reach it. The skeleton player
itself (`src/formats/ape2_skeleton.*`) is below the world: unblended poses use only src/math, so GameData can
work out a bone's path once at load. Monkey Baseball's bat does that (`src/stage/bat_swing.*`: the bat's keys from
mkb2.baseball.rel, bone 2 through the swing, the bat's ends per hundredth of a frame); the world sweeps the table
(`src/world/baseball_bat.cpp`) and the view draws the bat on bone 2 by the same keys.
`src/view/apes*.cpp` puts them in the balls (`View::apes`, a `BallApes`): `ball_ape_scene` says which screens
(Monkey Boat, Baseball, Tennis, game 2's stages, Race 2, Fight 2, Target 2, Golf 2, Dogfight), `pose_ball_ape`
(apes_poses.cpp; the party games that roll in apes_party.cpp) asks each ball's ape for what its
mode's original asks (boat_ape.c, bb_*.c, tn_act.c, ball.c's u_choose_ape_anim), and `draw_ball_apes` draws them
with the oar, bat or racket in the right hand. Characters load on first draw (it has the renderer).
`Monkeys::apes` marks the balls whose game 1 monkey is left out; game 1's `draw_monkeys` still draws their balls.
Missing: the high details' face, hand and tail skeletons, part lists for anyone but the four at details 2 and 3
(docs/backlog.md).
