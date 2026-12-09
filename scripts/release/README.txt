OPENMKB
=======

OpenMKB plays Super Monkey Ball and Super Monkey Ball 2 (SEGA, GameCube,
2001 and 2002) on Windows, Mac and Linux, online with friends. It is a new
program that plays the games from your own discs: no part of either game
comes with this download.

OpenMKB is an unofficial fan project. It is not affiliated with or
endorsed by SEGA or Amusement Vision. Super Monkey Ball is a trademark of
its owner. No game content (stages, models, pictures, sounds or music)
comes with OpenMKB: all of it is read from your own discs.

The version you have is in VERSION.txt. Put it in any bug report.


YOU NEED YOUR OWN DISCS

Both games, the North American (USA) releases for GameCube:

  Super Monkey Ball     (USA)   disc id GMBE8P
  Super Monkey Ball 2   (USA)   disc id GM2E8P

as disc images you made from your own discs (.iso, .gcm, or .rvz packed
with Zstandard, as Dolphin makes them). OpenMKB reads them in place and
never copies anything out of them. Nothing is uploaded.

Pointing it at them: put both images in this folder, in your Downloads
folder or in your user folder (below), and OpenMKB finds them by itself.
Anywhere else, the first start shows "Where are your discs?": drop the two
files on the window, or walk to them in its list (arrow keys and Enter).
It remembers where they are.


STARTING IT

Windows: run OpenMKB.exe. Windows 10 or 11, 64-bit, with graphics drivers
that have Vulkan (most graphics cards and chips from 2016 on).

Linux: run ./OpenMKB from this folder. 64-bit, a recent distribution (glibc
2.38 or newer: Ubuntu 24.04, Fedora 39, Debian 13, Arch and newer), and the
Vulkan loader (libvulkan1 / vulkan-icd-loader) with Vulkan drivers from Mesa
or your GPU's maker.

Mac: open OpenMKB.app. Apple Silicon (M1 or newer), macOS 12 or newer.
UNTESTED: the Mac build is made on Linux and nobody has run it on a Mac
yet. Tell us whether it works.
Nothing to install: Vulkan (MoltenVK) is inside the app. The app isn't
signed by Apple, so the first time macOS says it can't check it:
  - macOS 15 and newer: try to open it, then System Settings, Privacy &
    Security, scroll down, "Open Anyway" beside OpenMKB.
  - macOS 12 to 14: right-click (or Ctrl-click) the app, Open, then Open.
  - Or, in Terminal, once:  xattr -dr com.apple.quarantine OpenMKB.app
If macOS says the app is "damaged", that's the same thing: use the xattr
line.


CONTROLS

Pads work as a GameCube pad would (A south, B east, X west, Y north, Z
on Back/Select, L and R the shoulders, Start; right stick click retries).
Keyboard, by default:

  tilt the stage       W A S D or the arrow keys
  half tilt (walk)     hold Left Shift
  A / B                Space / E
  X / Y                Q / F
  Z                    V
  L / R                Z / X
  Start (pause)        Enter
  retry                R
  fullscreen           F11 or Alt+Enter
  recentre pads        F9

Everything can be rebound, and the mouse can steer too: see Settings.
Up to 4 players on one machine (pads, plus the keyboard).


WHERE YOUR FILES ARE

Saves, settings and a log of each run:

Windows: %APPDATA%\OpenMKB\OpenMKB\
Linux:   ~/.local/share/OpenMKB/OpenMKB/
Mac:     ~/Library/Application Support/OpenMKB/OpenMKB/
         (in the Finder: Go, Go to Folder, and paste that)

Run logs are in logs/. Send the newest along with a bug report.
