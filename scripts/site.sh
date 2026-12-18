#!/usr/bin/env bash
# The site (site/): scripts/site.sh build | preview [port] | publish. See docs/release.md, "The site".
#   build     site/ into build-site/, with the name and links from site/site.conf filled in
#   preview   build, then serve it at http://127.0.0.1:8700 (or the port given) until ctrl-c
#   publish   build, then upload build-site/ to the Cloudflare Pages project in site/site.conf. This is the
#             one step that puts anything on the internet; it asks first. Never run it unasked.
set -euo pipefail
repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")"/.. && pwd)"
site="$repo_root/site"
out="$repo_root/build-site"
source "$site/site.conf"

build() {
    rm -rf "$out" && mkdir -p "$out"
    cp "$site/style.css" "$out/"
    cp "$repo_root/scripts/release/icon/openmkb.png" "$out/icon.png"
    [[ -d "$site/shots" ]] && cp -r "$site/shots" "$out/shots"
    [[ -d "$site/video" ]] && cp -r "$site/video" "$out/video"
    [[ -d "$site/fonts" ]] && cp -r "$site/fonts" "$out/fonts"
    sed -e "s|{{NAME}}|$NAME|g" -e "s|{{DOWNLOADS}}|$DOWNLOADS|g" -e "s|{{SOURCE}}|$SOURCE|g" \
        "$site/index.html" > "$out/index.html"
}

case "${1:-}" in
    build) build ;;
    preview)
        build
        echo "site: http://127.0.0.1:${2:-8700}"
        exec python3 -m http.server "${2:-8700}" --bind 127.0.0.1 --directory "$out"
        ;;
    publish)
        build
        # the Cloudflare token for this project: its own scoped one (Pages: Edit), in this file
        env_file="${OPENMKB_CLOUDFLARE_ENV:-$HOME/.config/cloudflare/openmkb.env}"
        [[ -f "$env_file" ]] || { echo "site: no $env_file (CLOUDFLARE_ACCOUNT_ID, CLOUDFLARE_API_TOKEN)" >&2; exit 1; }
        set -a; source "$env_file"; set +a
        read -r -p "site: upload $out to Cloudflare Pages project $PAGES_PROJECT? [y/N] " answer
        [[ "$answer" == y ]] || { echo "site: not uploaded"; exit 1; }
        # a static Pages project (never Workers); the project is made once by hand, docs/release.md
        npx --yes wrangler@4.110.0 pages deploy "$out" --project-name "$PAGES_PROJECT" --branch main
        ;;
    *) sed -n '2,6p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'; exit 2 ;;
esac
