#!/usr/bin/env bash
# A headless capture: the game in a private Xvfb (never the owner's display) on lavapipe (software
# Vulkan), dummy sound, no controllers, a scratch user folder. Xvfb is killed by pid afterwards.
#
#   scripts/capture.sh [--gpu] out.png [game arguments...]
#     --gpu   the real GPU instead of lavapipe (only after a shader is validated on lavapipe)
#   OPENMKB_CAPTURE_SCREEN  the Xvfb screen (default 2600x1500)
#   OPENMKB_CAPTURE_HOME    a user folder to keep between captures (runs, replays, settings): a run
#                           played by a script is kept there; by default the scratch one is thrown away
# Needs --frames (default 60 here) so the game runs without opening a pad.
set -uo pipefail
repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")"/.. && pwd)"
gpu=0
if [[ "${1:-}" == "--gpu" ]]; then
    gpu=1
    shift
fi
out="$1"
shift
display=":$((90 + RANDOM % 400))"
keep_home="${OPENMKB_CAPTURE_HOME:-}"
scratch="${keep_home:-$(mktemp -d "${TMPDIR:-/tmp}/openmkb-capture.XXXXXX")}"
mkdir -p "$scratch"
Xvfb "$display" -screen 0 "${OPENMKB_CAPTURE_SCREEN:-2600x1500}x24" -nolisten tcp >/dev/null 2>&1 &
xvfb_pid=$!
sleep 1
env_args=(DISPLAY="$display" SDL_VIDEO_DRIVER=x11 SDL_AUDIO_DRIVER=dummy XDG_DATA_HOME="$scratch"
    XDG_CONFIG_HOME="$scratch" LP_NUM_THREADS=2)
if [[ $gpu -eq 0 ]]; then
    env_args+=(VK_ICD_FILENAMES=/usr/share/vulkan/icd.d/lvp_icd.json)
fi
frames=(--frames 60)
for arg in "$@"; do
    [[ "$arg" == --frames ]] && frames=()
done
env -u WAYLAND_DISPLAY "${env_args[@]}" nice -n 19 \
    "$repo_root/build/openmkb" "${frames[@]}" --capture "$out" "$@"
status=$?
kill "$xvfb_pid"
wait "$xvfb_pid" 2>/dev/null
[[ -n "$keep_home" ]] || rm -rf -- "$scratch"
exit $status
