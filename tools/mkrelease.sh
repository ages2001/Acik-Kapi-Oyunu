#!/usr/bin/env bash
# mkrelease.sh - assemble the RetroExtender source+binary release zip
# by ages2001
set -eu
HERE="$(cd "$(dirname "$0")/.." && pwd)"
VER="$(grep -m1 -oE '\[0\.[0-9]+\.[0-9]+\]' "$HERE/CHANGELOG.md" | tr -d '[]')"
OUT="${1:-/home/claude/RetroExtender-$VER.zip}"
cd "$HERE"
rm -f "$OUT"
# ship: sources, headers, build, tools, docs, catalog, runtime registry,
# package recipes (NOT their multi-hundred-MB app payloads), prebuilt bins.
zip -rq "$OUT" \
    README.md LICENSE CHANGELOG.md STATUS.TXT \
    include src build tools docs catalog runtime profiles res \
    bin \
    packages/*/REXPKG.INI packages/*/PACKS.INI packages/*/*.JS packages/*/*.json \
    packages/*/src packages/*/defaults packages/*/distribution \
    -x '*.err' -x '*/__pycache__/*' -x '*.pyc' -x 'tools/osexp/*.raw' -x 'build/obj/*' -x 'build/obj' -x 'runtime/*/*.exe' -x 'runtime/*/*.EXE'
echo "$OUT  ($(du -h "$OUT" | cut -f1))"
unzip -l "$OUT" | tail -1
