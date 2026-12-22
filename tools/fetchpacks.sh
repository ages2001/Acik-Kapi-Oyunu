#!/usr/bin/env bash
# fetchpacks.sh - download the GitHub-released runtime-pack payloads into
# runtime/<id>/ so REXSETUP's apply_packs() can run them on the target.
# by ages2001
#
# RetroExtender does not redistribute these third-party binaries; this script
# fetches each from its own GitHub release at build/package time.  DirectX's
# June 2010 end-user runtime is a Microsoft file (not a GitHub release); drop
# directx_Jun2010_redist.exe into runtime/dxjun2010/ yourself, or pass its URL
# in $DXJUN2010_URL.
set -eu
HERE="$(cd "$(dirname "$0")/.." && pwd)"
RT="$HERE/runtime"

get() {   # <id> <url> <filename>
    local id="$1" url="$2" fn="$3" dir="$RT/$1"
    mkdir -p "$dir"
    if [ -s "$dir/$fn" ]; then echo "  have $id/$fn"; return; fi
    echo "  fetch $id/$fn"
    curl -fsSL -m 600 -o "$dir/$fn" "$url" || { echo "  FAILED $id ($url)" >&2; return 1; }
}

echo "[*] VC++ Redistributables AIO (abbodi1406/vcredist)"
VC_TAG="${VCREDIST_TAG:-v0.107.0}"
get vcredist "https://github.com/abbodi1406/vcredist/releases/download/$VC_TAG/VisualCppRedist_AIO_x86_x64.exe" \
    VisualCppRedist_AIO_x86_x64.exe
# the runtime DLLs REXLDR places beside programs (runtime/vcrt, tools/mkvcrt.py)
if [ -s "$RT/vcredist/VisualCppRedist_AIO_x86_x64.exe" ] && [ ! -s "$RT/vcrt/VCRT.INI" ]; then
    python3 "$(dirname "$0")/mkvcrt.py" "$RT/vcredist/VisualCppRedist_AIO_x86_x64.exe" "$RT/vcrt" || echo "  FAILED vcrt" >&2
fi

echo "[*] .NET Framework 2.0-3.5 for Windows 9x (itsmattkc/dotnet9x)"
get dotnet9x "https://github.com/itsmattkc/dotnet9x/releases/download/continuous/dotnet9x.exe" \
    dotnet9x.exe

echo "[*] .NET Framework 4.8 for Windows 98 (11EJDE11/dotnet48-win98)"
# the dotnet48-win98 payload is produced from that repo's build; clone + build
# it there, or drop its installer into runtime/dotnet48-98/.
[ -n "${DOTNET48_URL:-}" ] && get dotnet48-98 "$DOTNET48_URL" "$(basename "$DOTNET48_URL")" || \
    echo "  (set DOTNET48_URL to its release asset, or build from 11EJDE11/dotnet48-win98)"

echo "[*] DirectX End-User Runtime June 2010 (Microsoft)"
[ -n "${DXJUN2010_URL:-}" ] && get dxjun2010 "$DXJUN2010_URL" directx_Jun2010_redist.exe || \
    echo "  (Microsoft file; set DXJUN2010_URL or drop directx_Jun2010_redist.exe into runtime/dxjun2010/)"

echo "[*] REXFONTS: fonts for scripts the old systems have none for"
# DejaVu Sans / Bold / Mono (Latin Extended, Greek, Cyrillic, Arabic, Hebrew,
# Armenian, Georgian, Lao ...; DejaVu licence), GNU FreeSerif (Indic scripts,
# Thai, Ethiopic ...; GPLv3 with font exception) and WenQuanYi Zen Hei
# (Chinese, Japanese kana, Korean Hangul; GPLv2 with font embedding
# exception).  Result: runtime/fonts/ with 8.3 names and the licence texts,
# for  tools/mkpkg.py --fonts runtime/fonts
if [ ! -s "$RT/fonts/WQYZEN.TTF" ]; then
    mkdir -p "$RT/fonts"
    T="$(mktemp -d)"
    if curl -fsSL -m 600 -o "$T/dejavu.zip" "https://github.com/dejavu-fonts/dejavu-fonts/releases/download/version_2_37/dejavu-fonts-ttf-2.37.zip" &&
       curl -fsSL -m 600 -o "$T/freefont.zip" "https://ftp.gnu.org/gnu/freefont/freefont-ttf-20120503.zip" &&
       curl -fsSL -m 600 -o "$T/wqy.tgz" "https://downloads.sourceforge.net/project/wqy/wqy-zenhei/0.9.45%20%28Fighting-state%20RC1%29/wqy-zenhei-0.9.45.tar.gz"; then
        mkdir -p "$T/x" && (cd "$T/x" && unzip -qo ../dejavu.zip && unzip -qo ../freefont.zip && tar xzf ../wqy.tgz)
        cp "$T/x/dejavu-fonts-ttf-2.37/ttf/DejaVuSans.ttf"      "$RT/fonts/DEJAVU.TTF"
        cp "$T/x/dejavu-fonts-ttf-2.37/ttf/DejaVuSans-Bold.ttf" "$RT/fonts/DEJAVUB.TTF"
        cp "$T/x/dejavu-fonts-ttf-2.37/ttf/DejaVuSansMono.ttf"  "$RT/fonts/DEJAVUM.TTF"
        cp "$T/x/dejavu-fonts-ttf-2.37/LICENSE"                 "$RT/fonts/DEJAVU.TXT"
        cp "$T/x/freefont-20120503/FreeSerif.ttf"               "$RT/fonts/FREESER.TTF"
        cp "$T/x/freefont-20120503/COPYING"                     "$RT/fonts/FREEFONT.TXT"
        python3 "$HERE/tools/ttcsplit.py" "$T/x/wqy-zenhei/wqy-zenhei.ttc" 0 "$RT/fonts/WQYZEN.TTF"
        cat "$T/x/wqy-zenhei/COPYING" > "$RT/fonts/WQYZEN.TXT"
        echo "  have fonts/ ($(ls "$RT/fonts" | grep -c TTF) fonts)"
    else
        echo "  FAILED fonts" >&2
    fi
    rm -rf "$T"
else
    echo "  have fonts/"
fi

echo "[*] ReactOS runtime DLLs (reactos/reactos 0.4.15 release; LGPL / GPL)"
# comctl32 6 / gdiplus / msimg32 / usp10 / shlwapi / msvcrt / imm32 / riched20 / msftedit for the
# systems that lack them (NT 3.x, Windows 95): tools/mkpkg.py --rosrt runtime/rosrt
ROS_TAG="${ROS_TAG:-0.4.15-release}"
ROS_ZIP="${ROS_ZIP:-ReactOS-0.4.15-release-1-gdbb43bbaeb2-x86-iso.zip}"
if [ ! -s "$RT/rosrt/comctl32.dll" ] || [ ! -s "$RT/rosrt/riched20.dll" ] || [ ! -s "$RT/rosrt/msi.dll" ] || [ ! -s "$RT/rosrt/sxs.dll" ] || [ ! -s "$RT/rosrt/hlink.dll" ] || [ ! -s "$RT/rosrt/msxml3.dll" ] || [ ! -s "$RT/rosrt/urlmon.dll" ] || [ ! -s "$RT/rosrt/windowscodecs.dll" ] || [ ! -s "$RT/rosrt/cryptnet.dll" ]; then
    mkdir -p "$RT/rosrt"
    T="$(mktemp -d)"
    if curl -fsSL -m 900 -o "$T/ros.zip" "https://github.com/reactos/reactos/releases/download/$ROS_TAG/$ROS_ZIP"; then
        Z="$(command -v 7zz || command -v 7z)"
        "$Z" x -y -o"$T/iso" "$T/ros.zip" >/dev/null && "$Z" x -y -o"$T/x" "$T"/iso/*.iso reactos/reactos.cab >/dev/null &&
        "$Z" x -y -o"$T/cab" "$T/x/reactos/reactos.cab" comctl32.dll gdiplus.dll msimg32.dll usp10.dll \
             shlwapi.dll msvcrt.dll imm32.dll riched20.dll msftedit.dll \
             rpcrt4.dll ole32.dll oleaut32.dll cabinet.dll sxs.dll msi.dll msiexec.exe hlink.dll msxml3.dll urlmon.dll \
             windowscodecs.dll libjpeg.dll libpng.dll libtiff.dll \
             crypt32.dll wintrust.dll rsaenh.dll cryptnet.dll >/dev/null &&
        cp "$T"/cab/*.dll "$T"/cab/*.exe "$RT/rosrt/" && echo "  have rosrt/ ($(ls "$RT/rosrt" | wc -l) DLLs)"
    else
        echo "  FAILED rosrt (ReactOS release)" >&2
    fi
    rm -rf "$T"
else
    echo "  have rosrt/"
fi

echo "[*] Root certificates for the CRYPT32 of rosrt/ (Mozilla's list, MPL 2.0, from the PyPI package certifi)"
if [ ! -s "$RT/rosrt/cacert.pem" ]; then
    T="$(mktemp -d)"
    python3 -m pip download -q --no-deps --only-binary :all: -d "$T" certifi &&
        python3 -I -c 'import glob,sys,zipfile; open(sys.argv[2],"wb").write(zipfile.ZipFile(glob.glob(sys.argv[1]+"/*.whl")[0]).read("certifi/cacert.pem"))' "$T" "$RT/rosrt/cacert.pem" &&
        echo "  have rosrt/cacert.pem" || echo "  FAILED cacert.pem" >&2
    rm -rf "$T"
else
    echo "  have rosrt/cacert.pem"
fi

echo "[*] FATNT - FAT driver with long file names for Windows NT 3.1 - 4.0 (ages2001/FATNT, GPLv3)"
# for LongNames=1 packages on a FAT volume of NT 3.1: tools/mkpkg.py --fatnt runtime/fatnt
if [ ! -s "$RT/fatnt/bin/fatnt.sys" ]; then
    rm -rf "$RT/fatnt"
    git clone -q --depth 1 https://github.com/ages2001/FATNT "$RT/fatnt" && rm -rf "$RT/fatnt/.git" &&
        echo "  have fatnt/ ($(ls "$RT/fatnt/bin" | wc -l) files in bin/)" || echo "  FAILED fatnt" >&2
else
    echo "  have fatnt/"
fi

echo "[*] Universal CRT, app-local (Microsoft redistributable files, from the official Firefox ESR installer)"
# for VC++ 2015+ programs that expect the system's UCRT: tools/mkpkg.py --ucrt runtime/ucrt
FFX_VER="${FFX_VER:-115.45.0esr}"
if [ ! -s "$RT/ucrt/ucrtbase.dll" ]; then
    mkdir -p "$RT/ucrt"
    T="$(mktemp -d)"
    if curl -fsSL -m 900 -o "$T/ff.exe" "https://download-installer.cdn.mozilla.net/pub/firefox/releases/$FFX_VER/win32/en-US/Firefox%20Setup%20$FFX_VER.exe"; then
        Z="$(command -v 7zz || command -v 7z)"
        "$Z" x -y -o"$T/x" "$T/ff.exe" 'core/ucrtbase.dll' 'core/api-ms-win-*.dll' >/dev/null &&
        cp "$T"/x/core/*.dll "$RT/ucrt/" &&
        printf 'ucrtbase.dll and api-ms-win-*.dll: Microsoft Universal C Runtime, redistributable\r\nfiles (app-local deployment), taken unchanged from the official Firefox %s\r\nwin32 installer: https://download-installer.cdn.mozilla.net/pub/firefox/releases/%s/\r\n' "$FFX_VER" "$FFX_VER" > "$RT/ucrt/SOURCES.TXT" &&
        echo "  have ucrt/ ($(ls "$RT/ucrt" | grep -ci dll) DLLs)"
    else
        echo "  FAILED ucrt (Firefox installer)" >&2
    fi
    rm -rf "$T"
else
    echo "  have ucrt/"
fi

echo "[done] payloads under runtime/<id>/ ; REXSETUP applies them per PACKS.INI tier ranges."
