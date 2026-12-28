#!/usr/bin/env bash
# mkrelease.sh - assemble the RetroExtender source+binary release zip
# by the Retro Driver Consortium (initial development: ages2001)
set -eu
HERE="$(cd "$(dirname "$0")/.." && pwd)"
VER="${REX_VERSION:-$(grep -m1 -oE '\[[0-9]+\.[0-9]+(\.[0-9]+)?(-[a-z0-9]+)?\]' "$HERE/CHANGELOG.md" | tr -d '[]')}"
OUT="${1:-/home/claude/RetroExtender-$VER.zip}"
cd "$HERE"
rm -f "$OUT"
# RetroExtender's own setup package: the SETUP folder users start from
rm -rf "$HERE/SETUP"
bash "$HERE/tools/mksetup.sh" "$HERE/SETUP" >/dev/null
# ship: sources, headers, build, tools, docs, catalog, runtime registry,
# package recipes (NOT their multi-hundred-MB app payloads), prebuilt bins.
# Not twice: what the build fetches again by itself (sources of Wine and Mesa,
# checked by their SHA-256) and the parts SETUP has already.
zip -rq "$OUT" \
    README.md MANUAL.md LICENSE CHANGELOG.md STATUS.TXT SETUP \
    include src build tools docs catalog runtime profiles res \
    bin \
    packages/*/REXPKG.INI packages/*/PACKS.INI packages/*/*.JS packages/*/*.json \
    packages/*/src packages/*/defaults packages/*/distribution \
    -x '*.err' -x '*/__pycache__/*' -x '*.pyc' -x 'tools/osexp/*.raw' -x 'build/obj/*' -x 'build/obj' -x 'build/*src/*' -x 'build/*src' -x 'runtime/gecko/*' -x 'runtime/gl64/*' -x 'runtime/*/*.exe' -x 'runtime/*/*.EXE'
# texts people read or edit on Windows: CRLF in the package (zip -l); what the
# build reads with a shell (*.sh, *.txt lists, patches) stays as it is
zip -lq "$OUT" README.md MANUAL.md LICENSE CHANGELOG.md STATUS.TXT docs/*.md packages/*/REXPKG.INI packages/*/PACKS.INI $(find profiles catalog -iname '*.ini' -o -iname '*.md')
rm -rf "$HERE/SETUP"
echo "$OUT  ($(du -h "$OUT" | cut -f1))"
unzip -l "$OUT" | tail -1
