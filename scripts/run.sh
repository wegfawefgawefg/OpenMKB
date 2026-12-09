#!/usr/bin/env bash
# Build and play. Everything after goes to the game.
set -euo pipefail
repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")"/.. && pwd)"
"$repo_root/scripts/build.sh" openmkb
cd "$repo_root"
exec build/openmkb "$@"
