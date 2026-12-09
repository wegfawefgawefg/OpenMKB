# OpenMKB (working name)

A PC reimplementation of two GameCube ball games (2001 and 2002) as one game, on SDL3 and Vulkan. It plays like the
originals, but it is **online first**: a party of friends goes through it as one group (`docs/features.md`). Never assume
one machine, four players or taking turns. How the code fits together: `docs/architecture.md`. The queue: `docs/plan.md`.

The spec is the two matching decomps, the SMB1 decomp (game 1) and the SMB2 decomp (game 2). Their C is the truth; start
with their `docs/findings.md`. Port what the code does, in plain code. Never bring over its matching hacks, its globals
or its `unk` names.

Lots of what we need is already written in the owner's other games. Copy it, then cut it down to what this game uses:
the Phantom Crash port (OpenPCrash, github.com/wegfawefgawefg/OpenPCrash: renderer, input, reports, release) and Mans
In My House (online, parties, settings). Read only; never edit those.

## Style: C+-

Structs, free functions, switches. Low abstraction, easy to step through in a debugger.

- No classes with methods, inheritance, virtual functions, templates of our own, managers, factories, interfaces,
  callbacks where a call does, singletons or globals. `std::vector`, `std::string`, `std::array` and lambdas used on the
  spot are fine.
- Data is a plain struct with public fields; a function takes what it needs as arguments: `step_ball(Ball&, ...)`.
- Files of 300-500 lines, named for what they hold, in the flat folders that exist. No `utils`, `common`, `game.hpp`.
- `main.cpp` is the loop, in paragraphs with a terse lowercase comment each (`// run fixed steps`). Same inside long
  functions. Comments say what, not history. Early returns; no deep nesting.
- Names are words: `fall_out_y`, not `unk14`. Numbers that mean something get a name; coordinates can stay numbers.
- A ported function has one line above it: `// decomp: name` (`// decomp2: name` for game 2).
- Don't build for later. No option, hook or layer that nothing uses today.
- No tests, test suites or checking scripts. Building, captures and playing are the check.

## Simulation

- 60 Hz fixed step, the originals' own rate. `World` (`src/world/world.hpp`) changes only in `step_world`, from inputs.
  In `src/math`, `src/stage` and `src/world`: no SDL, sound, drawing, wall clock or pointers kept in `World`.
- Floats, and they must come out the same on Linux, Windows and Mac. No `sin`, `sqrt` or other libm: `src/math` has the
  originals' versions. Where the original fuses a multiply and add (inline asm in `mathutil.h`), call `fused`. No
  unordered containers, no `long`, total orders for every sort.
- Keep the originals' order of events within a frame.
- `src/view`, `src/audio` and `src/screens` follow the world and never change it.

## Assets

Everything new we make (scoreboards, the lobby, settings, announcements) is built from the discs' own pictures, sounds,
fonts and models. Nothing from a disc is ever committed. Images: `../gc-tools/discs/`.

## Working

- Own only the folders your job names. Need a change elsewhere? Make it as small as it can be and say so in your report.
- Never run on the owner's display. Headless: `scripts/capture.sh` (Xvfb, lavapipe, `WAYLAND_DISPLAY` unset, no
  controllers, dummy sound, user folder in scratch). One game at a time, `nice -n 19`, builds `-j4`. Kill only by pid.
  `rm` only on literal paths.
- Look at every capture yourself before saying something works. "It builds" is not "it works".
- Say plainly what is missing, faked or untested. A stub left in must be in the report and in `docs/backlog.md`.
- Commit small and often on your branch. Never push.
