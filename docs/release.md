# Releases

Builds are made by hand on a Linux machine with `scripts/release.sh`, when the owner wants one. No CI. Nothing is
uploaded by the script; the zips land in `build-release/` (git-ignored) and the owner decides what happens next.
Copied from the Phantom Crash port and cut down.

## Making one

```sh
export OPENMKB_TOOLS_SEED=FOLDER   # toolchains already fetched
scripts/release.sh                  # linux, windows and, with a macOS SDK for osxcross, mac
scripts/release.sh --only linux     # or windows, mac
scripts/release.sh --check FOLDER   # only the bundle checks, on a folder already made
```

It leaves in `build-release/`:

- `OpenMKB-linux/`, `-windows/`, `-mac/` (what a player unpacks) and a zip of each,
  `OpenMKB-<version>-<system>.zip`, plus a copy without the stamp, `OpenMKB-<system>.zip`: the name the site's
  `releases/latest/download/` links ask for.
- `symbols/<version>/`: debug symbols taken out of the binaries, for reading a crash later.
- `*-build/` (kept so the next release builds only what changed) and `tools/`.

Builds run under `nice -n 19`, `OPENMKB_JOBS` jobs (4). Library sources come from `OPENMKB_DEPS` (`../openmkb-deps`,
the same ones `scripts/build.sh` uses); without it they are fetched at the pins in `cmake/deps.cmake`.

The toolchains are Mans In My House's pins: llvm-mingw for Windows, osxcross with LLVM 22 for the Mac. `OPENMKB_TOOLS_SEED`
copies them instead of downloading. The Mac needs a macOS SDK that only a Mac can make
(`scripts/release.sh --only mac` says how); MIMH's seed has one.

## The version

`cmake/release.cmake`: `OPENMKB_GAME_VERSION`, bumped by hand. A release adds the commit (`-dirty` if the tree has
changes) and the day (UTC): `0.1.0-2026-12-08-9692d38`. `openmkb --version` prints `OpenMKB 0.1.0 2026-12-08 9692d38`
(`OpenMKB 0.1.0 dev` from a plain build), also in `VERSION.txt`, the Windows file properties and the Mac Info.plist. The
reports and the online build check read `build_info()` (`src/build_info.hpp`).

## What a bundle holds

The executable and its libraries (Linux: `libSDL3.so.0` beside it, rpath `$ORIGIN`; Windows: one static exe, no DLLs;
Mac: `Contents/Frameworks` with MoltenVK and the Vulkan loader), `shaders/*.spv`, the game's own `assets/` from git, the
notes (`README.txt`, `THIRD-PARTY.txt`, `VERSION.txt`, `LICENSE.txt`) and `licenses/`. Never anything from a disc. Two
checks stop the release:

- `check_bundle`: every file must be on that list; assets must be byte for byte what git has; disc-looking names
  (`.iso`, `.pack`, `.wav`, `.gltf`, `.png` outside `assets/` ...) fail.
- `check_paths`: `strings` over every binary finds no path of this machine. Release builds use `-ffile-prefix-map`
  (checkout becomes `.`, the build folder `build`, the library sources `deps`).

## What the other branches plug in

- **Renderer:** a release is built with `OPENMKB_RELEASE` defined (every target). Read `shaders/` and `assets/` from
  beside the executable (`SDL_GetBasePath`, `Contents/Resources` in the Mac app) when it is. Compile the shaders to
  `<build>/shaders/*.spv` and make `openmkb` depend on that target; the release builds only `openmkb`, then copies the
  `.spv` files. On Windows `cmake/mingw.cmake` already sets `Vulkan_INCLUDE_DIR` and `Vulkan_LIBRARY` before
  `find_package(Vulkan)`, and `cmake/release.cmake` delay-loads `vulkan-1.dll`: check for the loader in `main` before
  the first Vulkan call. On the Mac, `cmake/osxcross.cmake` and the release build the loader and ship MoltenVK.
- **zstd:** if it is a shared library the build makes, the Linux step copies it beside the executable by itself. Add
  `zstd:zstd` to the list in `copy_licenses` (it is already looked for).
- **curl:** `cmake/curl_windows.cmake` builds libcurl static with Schannel; include it on `WIN32` before linking, and
  use the system's on Linux and Mac (`find_package(CURL)`). The Linux step points the build at `libcurl.so.4`.
- **User files** (saves, settings, logs): `SDL_GetPrefPath("OpenMKB", "OpenMKB")` in a release.
- **Bug reports:** the address is read from `~/.config/openmkb/report_url` (one line) and passed as
  `-DOPENMKB_REPORT_URL=`. No file, no address in the build.

## The icon

`scripts/release/make_icon.py` draws a ball and writes `scripts/release/icon/openmkb.{png,ico,icns}` and
`src/window_icon.cpp` (the window's 64x64 copy). To use other art, save a 512x512 RGBA png over `openmkb.png` and run it
with `--from-png`.

## The site

`site/` is one static page. The name, the download address and the source address are in `site/site.conf` only;
`scripts/site.sh build` fills them in and writes `build-site/`. `scripts/site.sh preview` serves it on
`127.0.0.1:8700`. `site/fonts/` holds Fredoka and Nunito (SIL OFL, their licenses beside them), cut to Latin as woff2.
`site/shots/` holds headless 1920x1080 captures (`OPENMKB_CAPTURE_SCREEN=1920x1080 scripts/capture.sh ... --size
1920x1080`), as WebP up to 200 KB, each with a 640-wide `-t` thumbnail. No logos of SEGA, Amusement Vision or the
games as our own branding (the title screen shows them, so it isn't used), no tracking.

Putting it up (the owner, once): make a scoped Cloudflare token for Pages and save `CLOUDFLARE_ACCOUNT_ID` and
`CLOUDFLARE_API_TOKEN` in `~/.config/cloudflare/openmkb.env`; make the project once with
`npx wrangler pages project create openmkb --production-branch main`; then `scripts/site.sh publish` asks and
uploads. Static Pages only, never Workers.

## Putting a build up

1. Bump the version in `cmake/release.cmake`, commit, tag `v<version>`.
2. `scripts/release.sh` on a clean tree; look inside the zips.
3. On GitHub, make a release for the tag and attach the three `OpenMKB-<system>.zip` files (the unstamped names).
   The site's buttons point at `releases/latest/download/`.
4. Keep `build-release/symbols/<version>/`.

## The public repo

https://github.com/wegfawefgawefg/OpenMKB (GPLv3) is a separate history, as OpenPCrash's is: snapshots of this private
repo, never its commits (they carry session links and work notes). The first is one commit with no history. To make one:
clone the public repo into a scratch folder (or start an empty one), then `scripts/public.sh FOLDER`: it replaces the
tree with `git archive HEAD` (keeping `.git`), takes this machine's paths, scratch paths, the server's address and
other projects' names out of the docs, and lists what still matches (`/media/`, `/home/`, `/tmp/`, the server, session
links, private projects' names, swearing, the owner quoted word for word) and any file that looks like it came off a
disc. Docs say what the owner asked for in plain words, never his own words. Read that list, commit under the usual name with a plain message, and push. Only when the
owner asks. `site/shots/` goes along (pictures of the game running, as the site shows them).

The zips go on that repo's Releases page, never on the site: Cloudflare Pages takes files up to 25 MiB.

## Bug reports

There is no server for them yet (`docs/backlog.md`).
