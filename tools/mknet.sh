#!/usr/bin/env bash
# mknet.sh - build REXNET.DLL: Internet, TLS, certificates and CryptoAPI for
# Windows versions that have none (NT 3.x; 95 and NT 4.0 without Internet Explorer)
# by the Retro Driver Consortium (initial development: ages2001)
#
#   tools/mknet.sh [OUT_DIR]             (default: runtime/net)
#   X64=0 tools/mknet.sh                 the 32-bit DLL only
#   X86=0 tools/mknet.sh                 the 64-bit DLL only (for REX64: SYSTEM64)
#   RN_TRACE=1 tools/mknet.sh            with Wine's TRACE lines (REX_TRACE + REX_NETTRACE=1)
#
# One file with, from Wine (LGPL 2.1 or later): wininet, winhttp, urlmon,
# crypt32, cryptnet, cryptui, wintrust, secur32 (SSPI: SChannel, Negotiate),
# bcrypt, rsaenh and advapi32's CryptoAPI, LibTomCrypt and zlib as Wine ships
# them; on mbed TLS (Apache 2.0 or GPL 2.0 or later) for TLS, keys and ciphers;
# with Mozilla's list of root certificates.
#
#   src/net/wine-net.patch    what is changed in the Wine sources, and why
#   src/net/rn*.c             the mbed TLS side of secur32 / bcrypt / crypt32, the C library
#                             functions used, entry point and trace
#   src/net/compat/           Wine's debug and "Unix library" headers, as plain C
#
# REXNET.DLL imports KERNEL32, USER32, GDI32, ADVAPI32 and what other system
# DLLs a module needs; like a program's DLL it is bound to REXSHIM for what
# the running system lacks (REXLDR, on first use).
#
# Needs: mingw-w64 (gcc, widl, windres), curl, tar, patch, python3.  Sources are kept in
# $REX_NET_SRC (default build/netsrc):
#   WINE_VERSION (11.0)     https://dl.winehq.org/wine/source/
#   MBEDTLS_VERSION (3.6.8) https://github.com/Mbed-TLS/mbedtls (tools/netsrc.py)
#   certdata.txt            https://github.com/mozilla-firefox/firefox, security/nss/lib/ckfw/builtins
set -eu
HERE="$(cd "$(dirname "$0")/.." && pwd)"
OUT="${1:-$HERE/runtime/net}"
SRC="${REX_NET_SRC:-$HERE/build/netsrc}"
WV="${WINE_VERSION:-11.0}"
MV="${MBEDTLS_VERSION:-3.6.8}"
G="$HERE/src/net"
MODS="crypt32 cryptnet cryptui wintrust wininet winhttp urlmon secur32 rsaenh bcrypt advapi32"
mkdir -p "$SRC" "$OUT"

# ---- sources ---------------------------------------------------------------
W="$SRC/wine-$WV"
if [ ! -d "$W/dlls/kernelbase" ]; then
    echo "[*] Wine $WV source"
    [ -s "$SRC/wine-$WV.tar.xz" ] || curl -fsSL -m 900 -o "$SRC/wine-$WV.tar.xz" "https://dl.winehq.org/wine/source/${WV%.*}.0/wine-$WV.tar.xz"
    L=""; for m in $MODS winecrt0; do L="$L wine-$WV/dlls/$m"; done
    tar -C "$SRC" -xJf "$SRC/wine-$WV.tar.xz" $L "wine-$WV/include" "wine-$WV/libs/tomcrypt" "wine-$WV/libs/zlib" "wine-$WV/libs/uuid" "wine-$WV/dlls/kernelbase" "wine-$WV/dlls/ole32" \
        "wine-$WV/COPYING.LIB" "wine-$WV/LICENSE" "wine-$WV/AUTHORS"
fi
M="$SRC/mbedtls-$MV"
[ -s "$M/FILES.TXT" ] || python3 -I "$HERE/tools/netsrc.py" mbedtls "$MV" "$M"
CD="$SRC/certdata.txt"
[ -s "$CD" ] || curl -fsSL -m 300 -o "$CD" https://raw.githubusercontent.com/mozilla-firefox/firefox/main/security/nss/lib/ckfw/builtins/certdata.txt

B="$SRC/build"; P="$B/wsrc"; mkdir -p "$B/gen" "$P"
# the modules, patched (again when the patch is newer)
if [ ! -f "$P/.done" ] || [ "$G/wine-net.patch" -nt "$P/.done" ]; then
    for m in $MODS winecrt0; do mkdir -p "$P/$m"; find "$W/dlls/$m" -maxdepth 1 -type f -exec cp {} "$P/$m/" \; ; done
    (cd "$P" && patch -s -p1 < "$G/wine-net.patch")
    # a name for debuggers in a field that critical sections of Windows NT have; on Windows 98 the address there is
    # the process heap's (+4), and the name went over the heap's list of free blocks
    for m in $MODS; do sed -i 's/^\(.*[ \t]\)[^ \t]*DebugInfo->Spare\[0\] *=.*;/\1;/' "$P/$m"/*.c; done
    # the rules of the security zones a Windows without Internet Explorer has not in its registry (urlmon.inf -> zonedef.h)
    python3 -I - "$P/urlmon/urlmon.inf" > "$P/urlmon/zonedef.h" <<'PY'
import re, sys
Z = ["LOCAL", "INTRANET", "TRUSTED", "INTERNET", "UNTRUSTED"]
for z, a, v in re.findall(r'^HKLM,"%ZONES_(\w+)%","([0-9A-F]{4})",0x1000[13],0x([0-9a-fA-F]+)\s*$', open(sys.argv[1], encoding="latin-1").read(), re.M): print("{ %d, 0x%s, 0x%s }," % (Z.index(z), a, v.lower()))
PY
    touch "$P/.done"
fi
python3 -I "$HERE/tools/mkroots.py" "$CD" "$B/ROOTS.BIN" "$G/coderoot.bin"

# the last error, thread and process numbers from KERNEL32, not out of the thread block (tools/mkwine.sh says why)
[ -s "$B/gen/winbase.h" ] || { sed 's/^#elif defined(__WINESRC__)$/#elif 0/' "$W/include/winbase.h" > "$B/gen/winbase.h"; }
COMMON="-O2 -ffunction-sections -fno-asynchronous-unwind-tables -fno-strict-aliasing -D__WINESRC__ -D_MSVCR_VER=0 -DDECLSPEC_IMPORT= -D_ACRTIMP= -D_CRTIMP= -D__WINE_PE_BUILD -fmacro-prefix-map=$P/="
[ -z "${RN_TRACE:-}" ] || COMMON="$COMMON -DRN_TRACE"
WINC="-I$G/compat -I$B/gen -I$W/include -I$W/include/msvcrt"

build() {   # <triplet> <subdir> <cpu flags> <entry symbol>
    local T="$1" D="$2" CPU="$3" ENTRY="$4" O="$B/$2${RN_TRACE:+-trace}" f b fl list
    mkdir -p "$O" "$OUT/$D"
    echo "[*] $D"
    # headers from Wine's IDL (fragments and what this widl cannot read are not needed)
    if [ ! -f "$B/gen/.$D" ]; then
        for f in "$W"/include/*.idl; do
            b="$(basename "$f" .idl)"; case "$b" in windows.*) continue;; esac
            "$T-widl" -h -I "$W/include" -I "$B/gen" -o "$B/gen/$b.h" "$f" 2>/dev/null || true
        done
        "$T-widl" -h -I "$W/include" -I "$B/gen" -o "$B/gen/urlmon_urlmon.h" "$P/urlmon/urlmon_urlmon.idl"
        for f in "$B"/gen/.x*; do [ ! -f "$f" ] || unlink "$f"; done
        touch "$B/gen/.$D"
    fi
    cc() {   # <object group> <flags> <source>...      only what is out of date
        local grp="$1" fl="$2" s o; shift 2; mkdir -p "$O/$grp"
        [ "$D" != x64 ] || fl="${fl//-fno-asynchronous-unwind-tables/}"      # (exceptions find their way by these tables there)
        for s in "$@"; do
            o="$O/$grp/$(basename "$s" .c).o"
            [ -f "$o" ] && [ "$o" -nt "$s" ] && [ "$o" -nt "$0" ] && [ "$o" -nt "$G/compat/rn_pre.h" ] && [ "$o" -nt "$G/rnmbed.h" ] && continue
            "$T-gcc" -c $CPU $fl -o "$o" "$s" || { echo "compile failed: $s"; exit 1; }
        done
    }
    module() {   # <module> <flags> <source>...
        local m="$1" fl="$2"; shift 2
        cc "$m" "$COMMON -w -Werror=implicit-function-declaration -Werror=int-conversion -DRN_DLLMAIN=${m}_DllMain -DRN_UNIX_TABLE=rn_${m}_funcs $fl -include $G/compat/rn_pre.h -I$P/$m $WINC" "$@"
    }
    local TC="-DLTC_SOURCE -I$W/libs/tomcrypt/src/headers"
    module crypt32  "-D_CRYPT32_" $(ls "$P"/crypt32/*.c | grep -v "/unixlib.c\|/rootstore.c\|/protectdata.c")
    module cryptnet "" "$P"/cryptnet/*.c
    module cryptui  "" "$P"/cryptui/main.c
    # WINTRUST's CryptSIP... are the ones for programs, cabinets and catalogs that CRYPT32's of the same names call
    fl=""; for f in GetSignedDataMsg PutSignedDataMsg CreateIndirectData VerifyIndirectData RemoveSignedDataMsg; do fl="$fl -DCryptSIP$f=wt_CryptSIP$f"; done
    module wintrust "$fl" "$P"/wintrust/*.c
    module wininet  "-D_WININET_INTERNAL_ -DZ_SOLO -DFAR= -I$W/libs/zlib" "$P"/wininet/*.c
    module winhttp  "-D_WINHTTP_INTERNAL_" "$P"/winhttp/*.c
    module urlmon   "-D_URLMON_ -DDllGetClassObject=urlmon_DllGetClassObject -DDllCanUnloadNow=urlmon_DllCanUnloadNow -DDllRegisterServer=urlmon_DllRegisterServer -DDllUnregisterServer=urlmon_DllUnregisterServer" \
                    $(ls "$P"/urlmon/*.c | grep -v "/usrmarshal.c")
    module secur32  "" $(ls "$P"/secur32/*.c | grep -v "/schannel_gnutls.c")
    module rsaenh   "$TC" "$P"/rsaenh/*.c
    module bcrypt   "$TC" "$P"/bcrypt/bcrypt_main.c
    module advapi32 "-D_ADVAPI32_" "$P"/advapi32/crypt.c
    # SHLWAPI's URL functions (NT 3.x has no SHLWAPI) and OLE32's bind context
    module wbase    "-I$W/dlls/ole32 -I$W/dlls/kernelbase" "$W"/dlls/kernelbase/path.c "$W"/dlls/ole32/bindctx.c
    module winecrt0 "" "$P"/winecrt0/exception.c "$P"/winecrt0/setjmp.c
    module zlib     "-DZ_SOLO -DFAR=" "$W"/libs/zlib/{adler32,crc32,deflate,inffast,inflate,inftrees,trees,zutil}.c
    module uuid     "" "$W"/libs/uuid/uuid.c
    module tomcrypt "-DLTC_SOURCE -DLTC_NO_TEST -DMP_32BIT= $TC" $(sed -n '/^SOURCES/,$p' "$W/libs/tomcrypt/Makefile.in" | grep -o '[a-z0-9_/]*\.c' | sed "s|^|$W/libs/tomcrypt/|") "$G/rnrc2.c"
    cc mbedtls "-O2 -D_CRTIMP= -fno-asynchronous-unwind-tables -w -DMBEDTLS_CONFIG_FILE=\"rnmbed.h\" -I$G -I$M/include -I$M/library" "$M"/library/*.c
    cc own "$COMMON -Wall -Wno-unused -Wno-unknown-pragmas -Wno-missing-braces -DMBEDTLS_CONFIG_FILE=\"rnmbed.h\" -DRN_UNIX_TABLE=rn_none -DRN_DLLMAIN=rn_none -I$G -I$P/secur32 -I$P/crypt32 -I$P/bcrypt $WINC -I$M/include" \
        "$G/rnmain.c" "$G/rnwin.c" "$G/rnmb.c" "$G/rnschan.c" "$G/rncrypt.c" "$G/rnsip.c" "$G/rnbcrypt.c"
    cc own "-O2 -D_CRTIMP= -fno-builtin -fno-tree-loop-distribute-patterns -fno-asynchronous-unwind-tables -Wall -Wno-unused" "$G/rncrt.c"
    # each module as one object that shows only its exports and what rnmain.c calls
    list=""
    for f in $MODS; do "$T-ld" -r -o "$O/$f.o" "$O/$f"/*.o; list="$list $O/$f.o"; done
    python3 -I "$HERE/tools/mknetdef.py" def "$P" "$T-nm" "$O/REXNET.def" "$O/keep.txt" $list
    for f in $MODS; do "$T-nm" "$O/$f.o" | awk '$2=="T" && $3 ~ /_DllMain(@|$)|urlmon_DllGetClassObject|(^|_)wt_/ {print $3}'; done >> "$O/keep.txt"
    for f in $MODS; do "$T-objcopy" --keep-global-symbols="$O/keep.txt" "$O/$f.o"; done
    "$T-ld" -r -o "$O/wbase.o" "$O"/wbase/*.o; list="$list $O/wbase.o"
    "$T-nm" "$O/wbase.o" | awk '$2=="T" && $3 ~ /^_?(ParseURLW|UrlCanonicalize[AW]|UrlCombine[AW]|UrlCompareW|UrlGetPartW|CreateBindCtx)(@|$)/ {print $3}' > "$O/keep2.txt"
    "$T-objcopy" --keep-global-symbols="$O/keep2.txt" "$O/wbase.o"
    "$T-ar" rc "$O/libtomcrypt.a" "$O"/tomcrypt/*.o; "$T-ar" rc "$O/libuuidw.a" "$O"/uuid/*.o
    # resources
    list2=""
    for f in crypt32/crypt32 cryptui/cryptui wininet/wininet urlmon/urlmon; do
        b="$O/$(basename "$f").res.o"
        (cd "$P/$(dirname "$f")" && "$T-windres" --preprocessor-arg=-w -I "$G/compat" -I . -I "$B/gen" -I "$W/include" -O coff -o "$b" "$(basename "$f").rc")
        list2="$list2 $b"
    done
    (cd "$B" && "$T-windres" -I "$HERE/res" -I "$B" -O coff -o "$O/rexnet.res.o" "$HERE/res/rexnet.rc")
    "$T-gcc" -shared -nostdlib -o "$OUT/$D/REXNET.DLL" $list "$O"/own/*.o "$O"/winecrt0/*.o "$O"/zlib/*.o "$O"/mbedtls/*.o "$O/libtomcrypt.a" "$O/libuuidw.a" \
        $list2 "$O/rexnet.res.o" "$O/REXNET.def" \
        -lws2_32 -lshlwapi -lole32 -loleaut32 -lshell32 -lcomdlg32 -limagehlp -liphlpapi -ldhcpcsvc -lcrypt32 -lrpcrt4 -lgdi32 -luser32 -ladvapi32 -lkernel32 -lntdll -lgcc \
        -Wl,-e,"$ENTRY" -Wl,--enable-stdcall-fixup -Wl,--image-base,0x5A000000 -Wl,--gc-sections -Wl,-Map,"$O/REXNET.MAP" -s
    ls -l "$OUT/$D/REXNET.DLL"
}
# 32-bit: plain Pentium code (no CMOV / SSE)
[ "${X86:-1}" = 0 ] || build i686-w64-mingw32   x86 "-march=i586 -mtune=generic" "_DllMainCRTStartup@12"
[ "${X64:-1}" = 0 ] || build x86_64-w64-mingw32 x64 "-mcmodel=small" "DllMainCRTStartup"

cp "$W/COPYING.LIB" "$OUT/WINELGPL.TXT"; cp "$W/AUTHORS" "$OUT/WINEAUTH.TXT"; cp "$M/LICENSE" "$OUT/MBEDTLS.TXT"
cat > "$OUT/SOURCES.TXT" <<EOF
REXNET.DLL - Internet, TLS, certificates and CryptoAPI for Windows versions without them (RetroExtender, by the Retro Driver Consortium (initial development: ages2001))

Built by tools/mknet.sh from:

  Wine $WV: wininet, winhttp, urlmon, crypt32, cryptnet, cryptui, wintrust, secur32, bcrypt, rsaenh,
      advapi32 (crypt.c), kernelbase (path.c), ole32 (bindctx.c), winecrt0, libs/tomcrypt, libs/zlib, libs/uuid
      https://dl.winehq.org/wine/source/      GNU Lesser General Public License 2.1 or later (WINELGPL.TXT)
      changed by src/net/wine-net.patch of the RetroExtender sources
      (LibTomCrypt: public domain / WTFPL; zlib: zlib licence)
  mbed TLS $MV        https://github.com/Mbed-TLS/mbedtls
      Apache License 2.0 or GNU General Public License 2.0 or later (MBEDTLS.TXT); used under the GPL
  Mozilla's root certificate list (certdata.txt of the Firefox sources, NSS)
      $(python3 -I "$HERE/tools/mkroots.py" "$CD" "$B/ROOTS.BIN" "$G/coderoot.bin")
  src/net/ of the RetroExtender sources (GPL 2.0)

REXNET.DLL as a whole is distributed under the GPL 2.0; its Wine parts stay under the LGPL 2.1 or later.
You may replace it with your own build: tools/mknet.sh rebuilds it from the sources named above.
EOF
echo "[*] done: $OUT"
