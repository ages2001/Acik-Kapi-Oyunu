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
# Visual C++ 6.0 SP6's own redistributable: MFC42.DLL and MSVCP60.DLL, which Windows 98 / 2000 brought first
VC6_SHA=c2eb91d9c4448d50e46a32fecbcc3b418706d002beab9b5f4981de552098cee7
get vcredist "https://download.microsoft.com/download/vc60pro/Update/2/W9XNT4/EN-US/VC6RedistSetup_deu.exe" VC6RedistSetup_deu.exe &&
    { echo "$VC6_SHA  $RT/vcredist/VC6RedistSetup_deu.exe" | sha256sum -c --status || { echo "  not the known file: VC6RedistSetup_deu.exe" >&2; rm -f "$RT/vcredist/VC6RedistSetup_deu.exe"; }; } || true
# the runtime DLLs REXLDR places beside programs (runtime/vcrt, tools/mkvcrt.py)
if [ -s "$RT/vcredist/VisualCppRedist_AIO_x86_x64.exe" ] && { [ ! -s "$RT/vcrt/VCRT.INI" ] || [ ! -s "$RT/vcrt/MFC42.DLL" ]; }; then
    python3 "$(dirname "$0")/mkvcrt.py" "$RT/vcredist/VisualCppRedist_AIO_x86_x64.exe" "$RT/vcrt" || echo "  FAILED vcrt" >&2
fi

echo "[*] OpenGL 3.x for OPENGL32.DLL (Mesa 24, MSYS2's 32-bit build)"
[ -s "$RT/gl3/rexgal3.dll" ] && echo "  have gl3/" || "$(dirname "$0")/mkgl3.sh" "$RT" >/dev/null || echo "  FAILED gl3" >&2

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
if [ ! -s "$RT/rosrt/comctl32.dll" ] || [ ! -s "$RT/rosrt/riched20.dll" ] || [ ! -s "$RT/rosrt/msi.dll" ] || [ ! -s "$RT/rosrt/sxs.dll" ] || [ ! -s "$RT/rosrt/hlink.dll" ] || [ ! -s "$RT/rosrt/msxml3.dll" ] || [ ! -s "$RT/rosrt/windowscodecs.dll" ] || [ ! -s "$RT/rosrt/rxsetup.dll" ] || [ ! -s "$RT/rosrt/atl100.dll" ] || [ ! -s "$RT/rosrt/stdole2.tlb" ] || [ ! -s "$RT/rosrt/glu32.dll" ]; then
    mkdir -p "$RT/rosrt"
    T="$(mktemp -d)"
    if curl -fsSL -m 900 -o "$T/ros.zip" "https://github.com/reactos/reactos/releases/download/$ROS_TAG/$ROS_ZIP"; then
        Z="$(command -v 7zz || command -v 7z)"
        "$Z" x -y -o"$T/iso" "$T/ros.zip" >/dev/null && "$Z" x -y -o"$T/x" "$T"/iso/*.iso reactos/reactos.cab >/dev/null &&
        "$Z" x -y -o"$T/cab" "$T/x/reactos/reactos.cab" comctl32.dll gdiplus.dll msimg32.dll usp10.dll \
             shlwapi.dll msvcrt.dll imm32.dll riched20.dll msftedit.dll \
             rpcrt4.dll ole32.dll oleaut32.dll cabinet.dll sxs.dll msi.dll msiexec.exe hlink.dll msxml3.dll \
             setupapi.dll atl.dll atl80.dll atl100.dll glu32.dll actxprxy.dll stdole2.tlb stdole32.tlb >/dev/null &&
        mv "$T/cab/setupapi.dll" "$T/cab/rxsetup.dll" &&   # (loaded by REXSHIM only, tools/mkrosdoor.py)
        python3 -I "$HERE/tools/droprossym.py" "$T"/cab/*.dll "$T"/cab/*.exe >/dev/null
        cp "$T"/cab/*.dll "$T"/cab/*.exe "$T"/cab/*.tlb "$RT/rosrt/" && echo "  have rosrt/ ($(ls "$RT/rosrt" | wc -l) DLLs)"
    else
        echo "  FAILED rosrt (ReactOS release)" >&2
    fi
    rm -rf "$T"
else
    echo "  have rosrt/"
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
