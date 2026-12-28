#!/usr/bin/env bash
# mkgl64.sh - OpenGL 4.5 for x64 programs under REX64: SYSTEM64\OPENGL32.DLL
# by the Retro Driver Consortium (initial development: ages2001)
#
#   tools/mkgl64.sh [OUT]       (default: runtime/gl64; build64.sh copies it into SYSTEM64)
#
# Mesa 24.3.3 (MIT licence) in the 64-bit build of mesa-dist-win: the same
# archive as tools/mkgl3.sh.  llvmpipe draws in x64 code on every processor;
# only the finished picture goes to the 32-bit GDI.
#
#   OPENGL32.DLL   the wgl... and gl... functions
#   REXGAL3.DLL    LIBGALLIUM_WGL.DLL: Mesa itself and LLVM
#   REXGLA.DLL     LIBGLAPI.DLL
set -eu
HERE="$(cd "$(dirname "$0")/.." && pwd)"; OUT="${1:-$HERE/runtime/gl64}"; SRC="${REX_GL3_SRC:-$HERE/build/gl3src}"
V=24.3.3; F=mesa3d-$V-release-msvc.7z; U=https://github.com/pal1000/mesa-dist-win/releases/download/$V
H=a4372a320e3875a7ddf8c07de8dcb135bd3dc32bf55b1807d98d42527555e08f
mkdir -p "$SRC/x64" "$OUT"
[ -s "$SRC/$F" ] || curl -fsSL -m 1800 -o "$SRC/$F" "$U/$F"
echo "$H  $SRC/$F" | sha256sum -c --quiet - || { echo "$F: not the file it was"; exit 1; }
7z e -y -o"$SRC/x64" "$SRC/$F" x64/opengl32.dll x64/libgallium_wgl.dll x64/libglapi.dll > /dev/null
python3 -I - "$SRC/x64" "$OUT" <<'PY'
import struct, sys
NEW = {b'libgallium_wgl.dll': b'REXGAL3.DLL', b'libglapi.dll': b'REXGLA.DLL'}
def names(src, dst):
    d = bytearray(open(src, 'rb').read()); h = struct.unpack_from('<I', d, 0x3C)[0]; n = struct.unpack_from('<H', d, h + 6)[0]; o = h + 24; sec = o + struct.unpack_from('<H', d, h + 20)[0]
    assert struct.unpack_from('<H', d, o)[0] == 0x20B
    S = [struct.unpack_from('<IIII', d, sec + i * 40 + 8) for i in range(n)]
    def at(rva):
        for vs, va, rs, rp in S:
            if va <= rva < va + max(vs, rs): return rva - va + rp
    p = at(struct.unpack_from('<I', d, o + 120)[0]); seen = []
    while struct.unpack_from('<I', d, p + 12)[0]:
        q = at(struct.unpack_from('<I', d, p + 12)[0]); e = d.index(b'\0', q); old = bytes(d[q:e])
        if old.lower() in NEW: w = NEW[old.lower()]; d[q:e] = w + b'\0' * (e - q - len(w)); seen.append(old.decode())
        p += 20
    struct.pack_into('<I', d, o + 64, 0)
    open(dst, 'wb').write(d); print(dst.split('/')[-1], len(d), 'imports renamed:', ' '.join(seen) or '-')
a, b = sys.argv[1:3]
names(a + '/opengl32.dll', b + '/OPENGL32.DLL'); names(a + '/libgallium_wgl.dll', b + '/REXGAL3.DLL'); names(a + '/libglapi.dll', b + '/REXGLA.DLL')
PY
rm -rf "$SRC/x64"
printf 'OPENGL32.DLL, REXGAL3.DLL, REXGLA.DLL: Mesa %s, https://www.mesa3d.org (MIT licence), with LLVM 19.1.7,\r\nhttps://llvm.org (Apache licence 2.0 with LLVM exceptions), in the 64-bit build of mesa-dist-win,\r\n%s/%s\r\n%s (SHA-256)\r\nThe names of the DLLs in their import tables were changed by tools/mkgl64.sh; nothing else.\r\n' "$V" "$U" "$F" "$H" > "$OUT/GLSRC.TXT"
ls -la "$OUT"
