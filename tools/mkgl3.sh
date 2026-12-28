#!/usr/bin/env bash
# mkgl3.sh - a newer OpenGL (4.5) for programs that ask for version 3 or a core
# profile, beside OPENGL32.DLL (tools/mkgl.sh, OpenGL 2.1)
# by the Retro Driver Consortium (initial development: ages2001)
#
#   tools/mkgl3.sh [RUNTIME_DIR]      (default: runtime)
#
# Mesa 24.3.3 (MIT licence) in the 32-bit build of the project mesa-dist-win
# (Visual C++, C runtime inside), with LLVM 19: its processor driver is
# llvmpipe, which makes SSE2 code of the shaders and uses every processor.
# softpipe, which interprets them, is in it too, for processors without SSE2.
# Its DLLs get names of their own:
#
#   REXGL3.DLL     its OPENGL32.DLL: the wgl... and gl... functions
#   REXGAL3.DLL    LIBGALLIUM_WGL.DLL: Mesa itself and LLVM, 45 MB
#   REXGLA.DLL     LIBGLAPI.DLL
#
# rexwgl.c loads REXGL3.DLL when a program asks for such a context.
# Needs: curl, 7z, python3.
set -eu
HERE="$(cd "$(dirname "$0")/.." && pwd)"; OUT="${1:-$HERE/runtime}"; SRC="${REX_GL3_SRC:-$HERE/build/gl3src}"; G="$OUT/gl3"
V=24.3.3; F=mesa3d-$V-release-msvc.7z; U=https://github.com/pal1000/mesa-dist-win/releases/download/$V
H=a4372a320e3875a7ddf8c07de8dcb135bd3dc32bf55b1807d98d42527555e08f
mkdir -p "$SRC/x" "$G"
[ -s "$SRC/$F" ] || curl -fsSL -m 1800 -o "$SRC/$F" "$U/$F"
echo "$H  $SRC/$F" | sha256sum -c --quiet - || { echo "$F: not the file it was"; exit 1; }
7z e -y -o"$SRC/x" "$SRC/$F" x86/opengl32.dll x86/libgallium_wgl.dll x86/libglapi.dll > /dev/null
python3 -I - "$SRC/x" "$G" <<'PY'
import struct, sys
NEW = {b'libgallium_wgl.dll': b'REXGAL3.DLL', b'libglapi.dll': b'REXGLA.DLL'}
def names(src, dst):
    d = bytearray(open(src, 'rb').read()); h = struct.unpack_from('<I', d, 0x3C)[0]; n = struct.unpack_from('<H', d, h + 6)[0]; o = h + 24; sec = o + struct.unpack_from('<H', d, h + 20)[0]
    S = [struct.unpack_from('<IIII', d, sec + i * 40 + 8) for i in range(n)]                # virtual size, address, raw size, raw place
    def at(rva):
        for vs, va, rs, rp in S:
            if va <= rva < va + max(vs, rs): return rva - va + rp
    p = at(struct.unpack_from('<I', d, o + 104)[0]); seen = []
    while struct.unpack_from('<I', d, p + 12)[0]:
        q = at(struct.unpack_from('<I', d, p + 12)[0]); e = d.index(b'\0', q); old = bytes(d[q:e])
        if old.lower() in NEW: w = NEW[old.lower()]; assert len(w) <= len(old); d[q:e] = w + b'\0' * (e - q - len(w)); seen.append(old.decode())
        p += 20
    struct.pack_into('<I', d, o + 64, 0)                                                   # the checksum is not right any more
    open(dst, 'wb').write(d); print(dst.split('/')[-1], len(d), 'imports renamed:', ' '.join(seen) or '-')
a, b = sys.argv[1:3]
names(a + '/opengl32.dll', b + '/rexgl3.dll'); names(a + '/libgallium_wgl.dll', b + '/rexgal3.dll'); names(a + '/libglapi.dll', b + '/rexgla.dll')
PY
printf 'REXGL3.DLL, REXGAL3.DLL, REXGLA.DLL: Mesa %s, https://www.mesa3d.org (MIT licence), with LLVM 19.1.7,\r\nhttps://llvm.org (Apache licence 2.0 with LLVM exceptions), in the 32-bit build of mesa-dist-win,\r\n%s/%s\r\n%s (SHA-256)\r\nThe names of the DLLs in their import tables were changed by tools/mkgl3.sh; nothing else.\r\n' "$V" "$U" "$F" "$H" > "$G/SOURCES.TXT"
sed 's/\r$//; s/$/\r/' "$HERE/src/opengl/GL3LIC.TXT" > "$G/LICENCES.TXT"
ls -la "$G"
