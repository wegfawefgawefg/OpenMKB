# OpenMKB

OpenMKB plays **Super Monkey Ball** and **Super Monkey Ball 2** (GameCube, 2001 and 2002) as one game on Windows, Mac
and Linux. It is a new program, written from scratch, that plays both games the way the originals do: every course of
both, Story with its cutscenes, all the party games, at any resolution and well above 60 frames a second. It is online
first: a party of friends goes through it together, with high-score boards for every stage.

OpenMKB is an unofficial fan project. It is not affiliated with or endorsed by SEGA or Amusement Vision. Super Monkey
Ball is a trademark of its owner.

## You need your own discs

No game content is in this repository or in the downloads: no stages, models, pictures, sounds or music. OpenMKB reads
them from your own copies of both games, the North American (USA) releases:

| game | disc id |
|---|---|
| Super Monkey Ball (USA) | GMBE8P |
| Super Monkey Ball 2 (USA) | GM2E8P |

as disc images made from your discs: `.iso`, `.gcm`, or `.rvz` packed with Zstandard (as Dolphin makes them). OpenMKB
reads them in place and never copies anything out of them. Nothing is uploaded.

Put both images beside the program, in your Downloads folder or in your user folder, and OpenMKB finds them by itself.
Anywhere else, the first start asks "Where are your discs?": drop the two files on the window, or walk to them in its
list. It remembers where they are.

## Playing

Download the zip for your system from the [Releases page](https://github.com/wegfawefgawefg/OpenMKB/releases), unpack
it anywhere and run `OpenMKB` (`OpenMKB.exe` on Windows, `OpenMKB.app` on a Mac). The `README.txt` inside says what each
system needs and where saves go. The Mac build is made on Linux and hasn't been tried on a Mac yet.

Pads work as a GameCube pad would (A south, B east, X west, Y north, Z on Back/Select, L and R the shoulders, Start;
right stick click retries). The keyboard, by default:

| | key |
|---|---|
| tilt the stage | W A S D or the arrow keys |
| half tilt (walk) | hold Left Shift |
| A / B | Space / E |
| X / Y | Q / F |
| Z | V |
| L / R | Z / X |
| Start (pause) | Enter |
| retry | R |
| fullscreen | F11 or Alt+Enter |
| recentre pads | F9 |

Everything can be rebound in Settings, and the mouse can steer too. Up to 4 players on one machine.

## Building

Linux, with CMake, a C++20 compiler, the Vulkan headers and loader, and `glslangValidator`:

```sh
scripts/build.sh          # build/openmkb
scripts/run.sh            # runs it
```

Release zips for Linux, Windows and Mac are made on Linux with `scripts/release.sh` (`docs/release.md`). How the code
fits together: `docs/architecture.md`.

## License

GPLv3 (`LICENSE`). The libraries it is built with keep their own licenses (`scripts/release/THIRD-PARTY.txt`).
