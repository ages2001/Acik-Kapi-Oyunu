#!/usr/bin/env bash
# mkgecko.sh - the engine that shows HTML pages for Wine's MSHTML.DLL (runtime/gecko)
# by the Retro Driver Consortium (initial development: ages2001)
#
#   tools/mkgecko.sh [RUNTIME_DIR]      (default: runtime)
#
# Wine Gecko 2.47.4 (32 bits), as the Wine project builds it from Mozilla's
# sources: Mozilla Public License 2.0, sources beside it on dl.winehq.org.
# Without the browser around it, films (MOZAVCODEC) and WebGL: what a set-up
# program's or a help window's pages need.  Every name is 8.3.  The folder is
# not in the repository (85 MB).
set -eu
RT="${1:-$(cd "$(dirname "$0")/.." && pwd)/runtime}"; G="$RT/gecko"
V=2.47.4; F=wine-gecko-$V-x86.tar.xz; U=https://dl.winehq.org/wine/wine-gecko/$V/$F
SUM=2cfc8d5c948602e21eff8a78613e1826f2d033df9672cace87fed56e8310afb6
[ -s "$G/XUL.DLL" ] && [ "$(cat "$G/VERSION" 2>/dev/null)" = "Wine Gecko $V" ] && { echo "have gecko/"; exit 0; }
T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT
if [ -s "${GECKO_TAR:-}" ]; then cp "$GECKO_TAR" "$T/$F"; else curl -fsSL -m 900 -o "$T/$F" "$U"; fi
echo "$SUM  $T/$F" | sha256sum -c --quiet
tar -C "$T" -xJf "$T/$F"; S="$T/wine-gecko-$V-x86"
mkdir -p "$G"
for f in xul.dll nss3.dll mozglue.dll lgpllibs.dll softokn3.dll freebl3.dll nssckbi.dll omni.ja VERSION; do cp "$S/$f" "$G/$(echo "$f" | tr a-z A-Z)"; done
printf 'Wine Gecko %s (x86), files as built by the Wine project, renamed to capitals only.\r\nLicence: Mozilla Public License 2.0, https://www.mozilla.org/MPL/2.0/\r\nBinary:  %s\r\nSources: https://dl.winehq.org/wine/wine-gecko/%s/wine-gecko-%s-src.tar.xz\r\nLeft out: the browser (browser/), MOZAVCODEC, MOZAVUTIL, LIBEGL, LIBGLESV2, dictionaries.\r\n' "$V" "$U" "$V" "$V" > "$G/SOURCES.TXT"
du -sh "$G"
