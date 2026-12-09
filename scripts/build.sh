#!/usr/bin/env bash
# Build into build/. scripts/build.sh [cmake target...]; OPENMKB_JOBS sets the jobs (4).
# scripts/build.sh --world builds only the part with no window, into build-world/ (seconds, no SDL).
# Library sources already fetched in ../openmkb-deps are used instead of downloading them again.
set -euo pipefail
repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")"/.. && pwd)"
# worktrees side by side share one compiler cache
export CCACHE_BASEDIR="$(dirname "$repo_root")" CCACHE_NOHASHDIR=1
if [[ "${1:-}" == --world ]]; then
    cmake -S "$repo_root" -B "$repo_root/build-world" -DOPENMKB_SIM_ONLY=ON >/dev/null
    exec nice -n 19 cmake --build "$repo_root/build-world" -j"${OPENMKB_JOBS:-4}"
fi
if [[ ! -f "$repo_root/build/CMakeCache.txt" ]]; then
    options=()
    command -v ccache >/dev/null && options+=(-DCMAKE_C_COMPILER_LAUNCHER=ccache -DCMAKE_CXX_COMPILER_LAUNCHER=ccache)
    for dir in "$repo_root"/../openmkb-deps/*-src; do
        [[ -d "$dir" ]] || continue
        name="$(basename "$dir" -src)"
        options+=("-DFETCHCONTENT_SOURCE_DIR_${name^^}=$dir")
    done
    cmake -S "$repo_root" -B "$repo_root/build" "${options[@]}"
fi
nice -n 19 cmake --build "$repo_root/build" -j"${OPENMKB_JOBS:-4}" ${1:+--target "$@"}
