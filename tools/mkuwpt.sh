#!/usr/bin/env bash
# mkuwpt.sh - the test programs for packaged programs (UWP): src/test/uwp -> build/obj/uwpt/*.APPX
# by the Retro Driver Consortium (initial development: ages2001)
#
#   tools/mkuwpt.sh CPPWINRT_INCLUDE [NAME...]
#
# CPPWINRT_INCLUDE: what Microsoft's cppwinrt.exe (NuGet Microsoft.Windows.CppWinRT, MIT licence) makes from the metadata of
# NuGet's Microsoft.Windows.SDK.Contracts:   cppwinrt -in WINMD_DIR -out CPPWINRT_INCLUDE
# (runs under Wine).  Needs mingw-w64's g++ (C++20) and python3 with Pillow.
set -eu
HERE="$(cd "$(dirname "$0")/.." && pwd)"; INC="$1"; shift; OUT="$HERE/build/obj/uwpt"; mkdir -p "$OUT"
for n in ${*:-coreapp}; do
    D="$OUT/$n"; rm -rf "$D"; mkdir -p "$D/Assets"; exe="$(sed -n 's/.*Executable="\([^"]*\)".*/\1/p' "$HERE/src/test/uwp/$n.xml")"
    libs="$(sed -n 's|^// libs: ||p' "$HERE/src/test/uwp/$n.cpp")"
    SND="${SND:-}"; libs="${libs//\$SND/$SND}"; ANGLE="${ANGLE:-}"; libs="${libs//\$ANGLE/$ANGLE}"; ADS="${ADS:-}"; libs="${libs//\$ADS/$ADS}"          # ANGLE: NuGet's ANGLE.WindowsStore, unpacked (glapp); ADS: headers cppwinrt.exe made from Microsoft.Advertising.winmd (adsapp)
    with="$(sed -n 's|^// with: ||p' "$HERE/src/test/uwp/$n.cpp")"; with="${with//\$SND/$SND}"; for f in ${with//\$ANGLE/$ANGLE}; do cp "$f" "$D/"; done
    for f in $(sed -n 's|^// xaml: ||p' "$HERE/src/test/uwp/$n.cpp"); do b="$(basename "$f" .xaml)"; python3 -I "$HERE/tools/mkxbf.py" "$HERE/src/test/uwp/$f" "$D/$b.xbf" "$OUT/$b.h"; done        # its pages
    what="$HERE/src/test/uwp/$n.cpp"; flags=(-std=c++20 -march=i686 -I"$INC" -I"$HERE/src/test/uwp" -I"$OUT" -D_WIN32_WINNT=0x0A00)
    if grep -q '^// clang:' "$what"; then               # compiled by clang (less memory), linked by g++
        G="$(ls -d /usr/lib/gcc/i686-w64-mingw32/*-posix | tail -1)/include/c++"
        clang++ --target=i686-w64-mingw32 $(for f in $libs; do case "$f" in -I*) echo "$f";; esac; done) -O1 -DUNICODE -D_UNICODE "${flags[@]}" -isystem "$G" -isystem "$G/i686-w64-mingw32" -isystem "$G/backward" -Wno-everything -c -o "$OUT/$n.o" "$what"; what="$OUT/$n.o"
    fi
    i686-w64-mingw32-g++ -O1 "${flags[@]}" -municode -mwindows -static -s -Wl,--major-subsystem-version,6 -Wl,--minor-subsystem-version,2 -o "$D/$exe" "$what" $libs -lole32 -loleaut32 -lruntimeobject
    cp "$HERE/src/test/uwp/$n.xml" "$D/AppxManifest.xml"
    python3 -I - "$D" <<'PY'
import sys
from PIL import Image, ImageDraw
d = sys.argv[1]
def pic(name, w, h):
    s = min(w, h); im = Image.new('RGBA', (w, h), (0, 0, 0, 0)); g = ImageDraw.Draw(im); x, y = (w - s) // 2, (h - s) // 2; u = s / 10
    g.ellipse([x + u, y + u, x + s - u, y + s - u], fill=(255, 176, 32, 255)); g.polygon([(x + 3.6 * u, y + 2.8 * u), (x + 3.6 * u, y + 7.2 * u), (x + 7.6 * u, y + 5 * u)], fill=(255, 255, 255, 255)); im.save('%s/Assets/%s.png' % (d, name))
pic('StoreLogo', 50, 50); pic('Square150x150Logo.scale-100', 150, 150); pic('Square44x44Logo.scale-100', 44, 44); pic('Square44x44Logo.targetsize-32', 32, 32); pic('Wide310x150Logo.scale-100', 310, 150); pic('SplashScreen.scale-100', 620, 300)
PY
    python3 -I "$HERE/tools/mkappx.py" "$D" "$OUT/$(echo $n | tr a-z A-Z).APPX"
done
