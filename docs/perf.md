# Performance

The first optimisation pass (docs/plan.md "Optimization", 2026-12-09). What was measured, how, the numbers before
and after, and what is left. Machine: Ryzen 9000-series desktop pinned to one core (`taskset -c 6`, `nice 19`),
RX 9070 XT on RADV (Mesa 25.2). Build: RelWithDebInfo (-O2), as released.

## How

- **World step**: a throwaway harness (not in the repo) links `libopenmkb_world.a`, builds worlds with `init_world`,
  sets players `here`, calls the mode's `start_*`, and steps 3600 steps (billiards 7200) with pads that change every
  20 steps from a fixed random sequence. It times each `step_world` and hashes the last world (`hash_world`): the
  hash must not change, which is the byte-identical check besides the captures and netsoak.
- **Frames**: the game with `env -u DISPLAY -u WAYLAND_DISPLAY SDL_VIDEO_DRIVER=offscreen` (a headless Vulkan surface
  on the real GPU, no window), 1920x1080, every frame drawn, a local patch to main.cpp logging per frame: the CPU
  before drawing (input, steps, view step), `draw_screens` (view and 2D build), `renderer_draw` less its waits
  (record and submit), the GPU's own timestamps, draw and sprite counts, and uploads. Medians of frames 30-700.
- **Memory**: VmRSS sampled every half second, `/proc/PID/smaps` by mapping, and glibc's `mallinfo2` (heap in use
  against heap size) through game 1's attract loop (`--attract 1`, 400000 frames: its replays, rankings, demos and
  movie over and over, each loading stages).
- **The checker**: a throwaway that reads a replay, opens the discs and calls `replay_result`, timed; and
  `build/openmkb_replay` itself under `/usr/bin/time`.

## World step (us, one core)

| World | median before | after | worst before | after |
|---|---|---|---|---|
| Course 1 Beginner, 1 player | 4.0 | 3.4 | 255 (a stage load) | 232 |
| Course 1 Beginner, 8 | 18.3 | 14.2 | 39 | 27 |
| Course 1 Beginner, 8 x 8 balls (64) | 115 | 87 | 227 | 152 |
| Course 1 Expert, 64 balls | 103 | 80 | 176 | 128 |
| Course 2 Beginner, 1 | 3.4 | 2.9 | 6 | 5 |
| Course 2 Beginner, 8 | 20.7 | 16.4 | 44 | 37 |
| Course 2 Beginner, 64 balls | 128 | 99 | 244 | 169 |
| Course 2 Expert, 64 balls | 118 | 91 | 192 | 129 |
| Race 2, 8 | 99 | 65 | 146 | 94 |
| Race 1, 8 | 77 | 52 | 117 | 80 |
| Fight 1, 8 | 16.0 | 12.2 | 35 | 22 |
| Fight 2, 8 | 211 | 91 | 455 | 213 |
| Dogfight, 8 | 53 | 20 | 104 | 38 |
| Billiards, 2 (shots and their replays) | 0.4 | 0.3 | 80 | 65 |
| Staff roll 1, 4 | 160 | 5.6 | 191 | 21 |
| Staff roll 2, 4 | 7.9 | 6.4 | 18 | 16 |

Every world well under the 1 ms target; 64 balls under 0.1 ms. The first step of a mode parses its stage from the
disc inside the step (`find_stage`): 0.3-0.5 ms for a course stage, 2 ms Race 1, 5 ms Race 2 and Fight 2.

What changed:
1. Game 2's stage collision asked whether each animated group was near the ball four times, once in each pass
   (faces, sides, corners, shapes), from the same position. Now once (`collide.cpp`). Fight 2 211 to 166, Dogfight 53
   to 36.
2. Game 1's staff roll counted each of 200 bananas' z up from the first, every step and every frame (`roll_banana_z`
   in a loop: 20000 iterations). Now each from the one before. 160 to 8.
3. `std::fma` without `-mfma` is a call into libm (a fifth of the time in the busiest functions, and every float
   register spilled around it). The math functions that fuse (`transform_point`, `transform_vector`,
   `inverse_point`, `inverse_vector`, `multiply`, `to_mtx`, `arc_tangent`, `dot_normalized`, the inverse root) are
   also built for FMA (`fma_clone`, `src/math/vec.hpp`): GCC/Clang's `target_clones`, the machine picking at load.
   `fma` is exactly rounded, so the bits are the same. Only x86 Linux (ELF ifuncs), which includes the Steam Deck;
   Windows still calls libm, ARM has the instruction anyway. Tried and dropped: an inline exact fused-multiply-add in
   doubles (round to odd, checked bit-identical on 200 million random triples) was 1.5x slower than the call.

## Frames (ms, medians; 1920x1080, real GPU off-screen)

Frames in flight: one, on purpose (`renderer_draw`'s comment): the CPU builds frame N's view and 2D while the GPU
draws N-1, then waits for N-1's fence before writing buffers and recording. With FIFO the game waits for the
present of the frame before (`VK_KHR_present_wait`), so input is at most a frame from the screen. Nothing in this
pass changes that.

| Scene | build before | after | record before | after | GPU before | after | draws |
|---|---|---|---|---|---|---|---|
| Menus (Main game) | 0.01 | 0.01 | 0.03 | 0.03 | 0.09 | 0.09 | 99 sprites |
| Menus (Party games) | 0.01 | 0.01 | 0.03 | 0.03 | 0.08 | 0.08 | 265 sprites |
| Course 1 Expert 5 | 0.03 | 0.03 | 0.14 | 0.11 | 0.24 | 0.21 | 89 models |
| Course 2 Beginner | 0.02 | 0.02 | 0.09 | 0.08 | 0.18 | 0.16 | 63 |
| Course 2 Expert 21 | 0.03 | 0.03 | 0.12 | 0.10 | 0.23 | 0.19 | 86 |
| Master 2 floor 3 | 0.03 | 0.03 | 0.16 | 0.12 | 0.29 | 0.27 | 162 |
| Game 2 stage 30 | 0.03 | 0.03 | 0.11 | 0.09 | 0.21 | 0.18 | 100 |
| Staff roll 1 | 0.03 | 0.03 | 0.17 | 0.13 | 0.24 | 0.23 | 169 |
| Staff roll 2 | 0.06 | 0.05 | 0.07 | 0.06 | 0.15 | 0.13 | 99 |
| Story scene 1 | 0.60 | 0.04 | 0.10 | 0.08 | 0.35 | 0.19 | 70 |
| Race 2 | 0.03 | 0.03 | 0.15 | 0.13 | 0.31 | 0.27 | 178, 2 views |
| Fight 2, 8 | 0.02 | 0.02 | 0.14 | 0.11 | 0.26 | 0.22 | 127 |
| Dogfight, 8 | 0.05 | 0.05 | 0.13 | 0.11 | 0.27 | 0.22 | 213 + 136 quads |
| Billiards | 0.04 | 0.04 | 0.10 | 0.08 | 0.18 | 0.18 | 99 |
| Boat | 0.05 | 0.05 | 0.15 | 0.14 | 0.32 | 0.31 | 209 + 610 quads |

The CPU before drawing (steps and the view's step) is 0.02-0.05 ms, 0.13 Dogfight, 0.19 Boat, 0.21 Race 2. A whole
frame's CPU is under 0.4 ms everywhere on this machine, so 165 Hz has room many times over; the GPU's 0.1-0.35 ms
here suggests a few ms on a Steam Deck at 2x MSAA (the default). No scene uploads anything per frame once loaded
(counted per frame, frames 30 on).

What changed:
4. Story scenes read game 2's font from the disc, decoded it and uploaded a new texture every frame
   (`draw_cutscene_screen` called `build_font2`; the text's own lookup already loads it once), and the old ones
   were never freed: 700 KB of GPU memory a frame through every scene. Build 0.60 to 0.04 ms, GPU 0.35 to 0.19.
5. A shape whose pipeline and set of pictures are those already bound doesn't bind them again (`vk_scenes.cpp`).
   Recording 10-25% less; the GPU a little less.

## Memory

Peak resident memory of each run above (KB, whole process incl. the Vulkan driver and LLVM, 45 MB):

| Scene | before | after |
|---|---|---|
| Menus (Main game) | 175340 | 155348 |
| Course 1 Expert | 189620 | 156572 |
| Course 2 Expert | 191572 | 167448 |
| Master 2 | 200540 | 168416 |
| Race 2 | 192144 | 163920 |
| Dogfight | 279844 | 263004 |
| Boat | 191544 | 169204 |

Across loads: through the attract loop resident memory grew 188 to 327 MB over 400000 frames (more with every
loop) while glibc's heap in use stayed 58-77 MB: not a leak but a heap in pieces. glibc's mmap threshold moves up
after the first big buffer is freed (the prompt glyphs' 36 MB of floats at boot), so every later load buffer up to
32 MB came from the heap, which never gives back the middle. Now `main` fixes the threshold at 1 MB and calls
`malloc_trim(0)` once when a stage has been put up (glibc only). The same run: 142-160 MB and flat. The trim costs
1.2-2.8 ms, once, the frame after a stage is up (during its fly-in). The heap in use still creeps ~15 MB over the
whole run (characters and replays kept once read).

## Loading

- Stage files are read and decoded on a worker (`std::async`, view.cpp); the main thread then puts the stage's models
  and pictures on the GPU in one frame: 8.6 ms (course 1), 18 ms (course 2 Expert), 26 ms (Race 2). Race 2 also has
  a 9 ms frame at 150 when its apes load on first draw. These are hitches at a stage's start, not yet spread over frames
  (perf1's numbers; the second pass below).
- The world parses a stage (`find_stage`) inside the first step that needs it: 0.3-0.5 ms a course stage, 5 ms Race 2.
- Boot is under 0.5 s to the title.

## The checker

`openmkb_replay` on a game 1 stage run (789 steps): 0.9 ms opening the discs, 1.8 ms playing it (2.3 us a step), 0.01
s and 6 MB for the whole process. A course of ten floors is about 50 ms; the longest run allowed (an hour, 216000
steps) about 0.6 s.

## Loading, second pass (2026-12-09)

Measured as perf1's frames, but with loads as a player gets them (on their threads, not the captures' read-at-once),
every frame logged across the change, the worst frame's CPU work (all but the waits for the GPU and the display).

| Change | worst frame before | after |
|---|---|---|
| Course 1 Expert 5 comes in | 9.5 | 1.7 |
| Course 2 Expert 21 comes in | 18.4 | 3.7 |
| Race 2 comes in | 27-41 | 4.7 |
| Race 2's frame 150 (bank_com's first draw) | 9.5 | under 0.9 |
| Course 1 floor 1 to 2: the goal's step | 0.27 | 0.16 |

The stage's own sets were already put up one a frame. What made the long frames was everything else read in the
stage's first frame:
1. The HUD's picture banks were read from the disc and decoded on first draw: bank_com 7-10 ms, bank_com2 6 ms,
   nml2 1 ms, a party game's own 1-6 ms. `read_banks_ahead` (screens/draw.cpp) starts reading the banks the play
   screen draws from on their own threads as soon as its stage starts coming in, and puts one up a frame once read;
   a bank still being read when first drawn is waited for (no picture pops in late). All 36 banks are 60 MB decoded,
   so only the screen's own are read, not all of them.
2. The stage's last set and its first draw were one frame: it now goes in on the frame after its last upload
   (`StageLoad::up`). One frame later than before (6 ms at 165 Hz); captures still read and put up at once.
3. Monkey Race's models (`read_race_ahead`) and the balls' apes (`read_ball_apes_ahead`) are read on their own
   threads while the track comes in (15 ms of it); the first frame only puts them up.
4. The heap trim (1.2-2.8 ms) runs once the stage's first frame is submitted, in the wait for the next.
5. The world: `read_stages_ahead` (world/step.cpp) reads the stages the next steps may ask for on their own threads
   (the floors each goal leads to; on the Race and Fight rules pages the track or ring picked), and `find_stage`
   takes them as read: the same function on the same bytes, so the world is byte-identical (worldbench hashes,
   the determinism captures, netsoak). A course floor's parse (0.1-0.5 ms, 6.5 ms Course 2 Expert's first) leaves
   the step; a race or fight started from its rules page no longer parses its 5 ms stage in the step. Starting
   one from the command line still does. Stages read ahead but never played are kept, as every read stage is.

Still in one frame: the stage's first draw (up to 3.7 ms: the sets that draw lazily and first pipelines) and the
race's 7 sets put up together (4 ms).

## Third pass (2026-12-09)

Measured as the second pass (loads on their threads, every frame logged, the worst frame's CPU work). Per pass GPU
times from timestamps written between the passes (a throwaway patch).

### The party games' first frames

| Game | worst frame before | after |
|---|---|---|
| Target 1 / 2 | 21 / 18 | 2.2 / 2.0 |
| Bowling 1 / 2 | 6.3 / 7.0 | 1.8 / 2.6 |
| Billiards 1 / 2 | 40 / 31 | 4.5 / 3.3 |
| Fight 1 / 2 | 17 / 19 | 1.4 / 1.7 |
| Dogfight | 143 (with the glyphs) | 1.8 |
| Soccer | 26 | 4.6 |
| Shot | 26 | 7.0 |
| Boat | 21 | 1.5 |
| Golf 1 / 2 | 1.3 / 4.5 | 0.9 / 1.7 |

Besides these, Target, Bowling and Dogfight had a 128-143 ms frame at their first prompt: the glyphs, below.

1. `SetsAhead` (view/sets_ahead.cpp) holds model sets and apes being read and decoded on their own threads. Each
   party view's loader takes its set from it (waiting if still reading) or reads it then, as before.
   `read_party_ahead` (view/party_load.cpp) starts the screen's reads when its stage starts coming in;
   `put_up_party` puts up one loader a frame (each of the four apes its own frame) after the stage's last set and
   before the stage is shown. Captures do it all at once in the same frame as before: their pictures are the same
   bytes. Bowling 2 read m_bowl2 twice; once now.
2. Shot's 7 ms is one set of 133 pictures (init/m_gun2_N) put up in one frame: the copying into the staging ring
   and making the images. Billiards' 4.5 is m_bill and m_bill2 together. Splitting a set's upload over frames is
   what is left.

### The painted banks

The prompt glyphs, the 5P-8P badges and game 2's font 3 are painted in code. They now go through `read_bank` like
the disc's banks, started on their own threads right after the discs open (`read_painted_banks`, before the view
loads) and put up one a frame as they come in. The glyph sheet's halo is spread from the mark's pixels with its
falloff in a table, and the cells are painted four at once: the same bytes (hashed), 139 ms to 91 ms on its
threads. The title's first frame: 141 ms (perf1) to 14 ms, of which the title's own banks read on first draw
(bank_com 8 ms, a few of 1-3 ms) and its stage. No prompt waits for the glyphs in play.

### GPU per pass (us, medians, 1920x1080, 2x MSAA, RX 9070 XT)

| Scene | pictures | mirrors | scene | blit + sprites | to window | total |
|---|---|---|---|---|---|---|
| Title | 5 | 1 | 23 | 41 | 16 | 89 |
| Master 2 floor 3 | 25 | 1 | 223 | 31 | 15 | 299 |
| Game 2 stage 30 | 6 | 1 | 159 | 27 | 14 | 212 |
| Game 2 stage 80 | 6 | 1 | 104 | 21 | 11 | 152 |
| Course 1 Expert 5 (sea mirror) | 6 | 40 | 194 | 26 | 14 | 280 |
| Story scene 1 | 5 | 1 | 166 | 13 | 9 | 194 |
| Race 2 | 6 | 1 | 214 | 22 | 12 | 256 |
| Bowling 2 (lane mirror) | 7 | 88 | 208 | 32 | 15 | 351 |
| Attract replays (focus blur) | 5 | 1 | 40 | 23 | 12 | 89 |

"pictures" are the scenes drawn into pictures (the minimap's stage, the HUD's 3D), "scene" every view and its
refraction copy. The worst frame of any is 0.4 ms. Nothing is wasted that can go without changing the look: the
mirrors are drawn at half size already, and Bowling 2's mirror redraws the whole lane scene as the original's
does (it is bound by its draws more than its pixels: 88 us at full scale, 71 at half). The one pass that could go
is "to window", 10-16 us: the sprites go onto an image of the window's size that is then copied to the window,
instead of straight onto the window's own image.

Settings, Bowling 2 and Master 2 (total us):

| | Bowling 2 | Master 2 |
|---|---|---|
| 2x MSAA, 100% (default) | 351 | 299 |
| no MSAA | 332 | 260 |
| 4x MSAA | 386 | 320 |
| render scale 75% | 284 | 221 |
| render scale 50% | 234 | 178 |
| no MSAA, 75% | 270 | 203 |

What a weaker GPU faces, scaled by its shader throughput (a guess, not measured): an integrated Radeon 780M is
about a tenth of this card, so about 3 ms a frame at 1080p for the heaviest scenes, fine at 165 Hz with 2x MSAA.
A Steam Deck is about a thirtieth, at half the pixels (1280x800): the scene pass about 3-4 ms, the whole frame 4-6
ms, under its 60-90 Hz with room. The settings that cut the most there are render scale (75% takes a quarter off,
50% a half of the scene pass) and MSAA off (a sixth of the scene pass); the mirror stages (Bowling 2, game 1's sea
stages) cost the most per frame and gain the least from both.

### Windows FMA

Not done. GCC's `target_clones` needs ELF ifuncs; MinGW has none, and no MinGW is installed here to try one. The
portable ways, both the same bits (`fma` is exactly rounded): (a) two copies of the hot math, one built with
`target("fma")`, picked at boot with `__builtin_cpu_supports("fma")` through a function pointer: a pointer held
somewhere (a global, against the style rules) and an indirect call per transform, which costs about what the libm
call does; (b) build the Windows release with `-march=x86-64-v3` (FMA, AVX2: every CPU since 2013-2015 and the
Steam Deck), with a plain message at boot on an older CPU. (b) is the one worth doing; it is a release decision
(it drops pre-Haswell CPUs), so it is left to the owner.

## Left

- Shot's gun set (133 pictures, 7 ms) and Billiards' two sets (4.5 ms) still go up in one frame each: a set's upload
  split over frames would take them under 4.
- The title's first frame reads its banks then (14 ms at boot, before anything moves).
- The sprites' extra copy to the window (10-16 us a frame here).
- Windows FMA: building the Windows release for x86-64-v3 (above).
