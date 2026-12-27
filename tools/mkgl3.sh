#!/usr/bin/env bash
# mkgl3.sh - a newer OpenGL (3.3) for programs that ask for version 3 or a core
# profile, beside OPENGL32.DLL (tools/mkgl.sh, OpenGL 2.1)
# by the Retro Driver Consortium (initial development: ages2001)
#
#   tools/mkgl3.sh [RUNTIME_DIR]      (default: runtime)
#
# Mesa 24.3.3 (MIT licence) in the 32-bit build of the MSYS2 project: linked
# against MSVCRT.DLL, without LLVM, so its processor driver is softpipe, which
# interprets shaders.  Its two DLLs get names of their own:
#
#   REXGL3.DLL     its OPENGL32.DLL: the wgl... and gl... functions
#   REXGAL3.DLL    LIBGALLIUM_WGL.DLL: Mesa itself, 17.7 MB
#   REXPTHR.DLL    LIBWINPTHREAD-1.DLL (MIT licence)
#   REXGH.DLL   src/opengl/rexgh.c instead of libsystre, libtre, libintl,
#                  libiconv, zlib and libgcc
#
# rexwgl.c loads REXGL3.DLL when a program asks for such a context.
# Needs: curl, tar with zstd, python3, i686-w64-mingw32-gcc.
set -eu
HERE="$(cd "$(dirname "$0")/.." && pwd)"; OUT="${1:-$HERE/runtime}"; SRC="${REX_GL3_SRC:-$HERE/build/gl3src}"; G="$OUT/gl3"
U=https://repo.msys2.org/mingw/mingw32
P="mingw-w64-i686-mesa-24.3.3-1-any.pkg.tar.zst 81ffa1aef2f7b7152547d1c77786c21a5a31e0bc68f0d83758ae8628aa742a24
mingw-w64-i686-libwinpthread-git-12.0.0.r747.g1a99f8514-1-any.pkg.tar.zst 98c3deccf54869f4b0c98fdb22fb73e88cabb7fba0fdba85bbb1b2437d788171"
mkdir -p "$SRC/x" "$G"
echo "$P" | while read -r f h; do
    [ -s "$SRC/$f" ] || curl -fsSL -m 900 -o "$SRC/$f" "$U/$f"
    echo "$h  $SRC/$f" | sha256sum -c --quiet - || { echo "$f: not the file it was"; exit 1; }
    tar --zstd -xf "$SRC/$f" -C "$SRC/x" --wildcards 'mingw32/bin/opengl32.dll' 'mingw32/bin/libgallium_wgl.dll' 'mingw32/bin/libwinpthread-1.dll' 'mingw32/share/licenses/*' 2>/dev/null || true
done
python3 -I - "$SRC/x/mingw32/bin" "$G" <<'PY'
import struct, sys
NEW = {b'libgallium_wgl.dll': b'REXGAL3.DLL', b'libwinpthread-1.dll': b'REXPTHR.DLL', b'libsystre-0.dll': b'REXGH.DLL', b'zlib1.dll': b'REXGH.DLL'}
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
names(a + '/opengl32.dll', b + '/rexgl3.dll'); names(a + '/libgallium_wgl.dll', b + '/rexgal3.dll'); names(a + '/libwinpthread-1.dll', b + '/rexpthr.dll')
PY
# softpipe makes 128 texture caches of 256 KB for each of 6 kinds of shaders: 200 MB for every context, of which a
# program with one texture touches one.  NT 3.1 counts them against its paging file ("Out of Virtual Memory" with the
# second context).  OpenGL offers 32 textures a shader here, so the first 32 are enough: 50 MB.
python3 -I - "$G/rexgal3.dll" <<'PY' || exit 1
import sys
f = sys.argv[1]; d = bytearray(open(f, 'rb').read())
for old, new in ((b'\x8D\xAE\x00\xFE\xFF\xFF\xEB\x0F', b'\x8D\xAE\x80\xFF\xFF\xFF\xEB\x0F'),        # lea ebp, [esi - 200h]: 128 pointers -> 32
                 (b'\x89\x85\x80\x55\x00\x00\x85\xC0\x75\xE7', b'\x89\x85\x00\x54\x00\x00\x85\xC0\x75\xE7'),   # mov [ebp + 5580h], eax: the first ones all the same
                 (b'\x66\x90' * 8 + b'\x8B\x4C\x24\x04\x8B\x41\x0C\x85\xC0\x74\x32\x31\xC0',                         # sp_flush_tex_tile_cache: a cache that is not there is empty
                  b'\x8B\x4C\x24\x04\x85\xC9\x75\x01\xC3\xEB\x09\x90\x90\x90\x90\x90' + b'\xEB\xEE\x90\x90\x8B\x41\x0C\x85\xC0\x74\x32\x31\xC0'),
                 (b'\x8B\x43\x0C\x31\xED\x85\xC0\x0F\x85\x43\xFE\xFF\xFF\x8B\x83\x9C\x00\x04\x00\x85\xC0\x0F\x85\xE5\xFE\xFF\xFF\xE9\x58\xFF\xFF\xFF' + b'\x90' * 16,                                                      # sp_tex_tile_cache_set_sampler_view: nothing to take away from it either
                  b'\xE9\x1B\x00\x00\x00\x85\xC0\x0F\x85\x43\xFE\xFF\xFF\x8B\x83\x9C\x00\x04\x00\x85\xC0\x0F\x85\xE5\xFE\xFF\xFF\xE9\x58\xFF\xFF\xFF' + b'\x31\xED\x85\xDB\x74\x05\x8B\x43\x0C\xEB\xDA\xE9\x7D\xFF\xFF\xFF')):
    if d.count(new) == 1 and d.count(old) == 0: continue
    if d.count(old) != 1: sys.exit('rexgal3.dll: the place where the texture caches are made was not found (another version of Mesa?)')
    i = d.index(old); d[i:i + len(new)] = new
open(f, 'wb').write(d); print('texture caches: 32 for each kind of shader')
PY
i686-w64-mingw32-gcc -shared -O2 -march=i586 -Wall -static-libgcc -s -Wl,--subsystem,windows:3.10 -o "$G/rexgh.dll" "$HERE/src/opengl/rexgh.c"
{ printf 'REXGL3.DLL, REXGAL3.DLL: Mesa 24.3.3, https://www.mesa3d.org (MIT licence)\r\nREXPTHR.DLL: winpthreads of the mingw-w64 project, https://www.mingw-w64.org (MIT and Zope licences)\r\nin the 32-bit builds of MSYS2, %s:\r\n' "$U"; echo "$P" | sed 's/$/\r/'
  printf 'The names of the DLLs in their import tables were changed by tools/mkgl3.sh, and the number of softpipe's texture caches (32 instead of 128 a shader).\r\nREXGH.DLL: src/opengl/rexgh.c of RetroExtender (GPL 2.0).\r\n'; } > "$G/SOURCES.TXT"
for f in $(find "$SRC/x/mingw32/share/licenses" -type f | sort); do printf '\r\n==== %s\r\n\r\n' "${f#$SRC/x/mingw32/share/licenses/}"; tr -d '\r' < "$f" | sed 's/$/\r/'; done > "$G/LICENCES.TXT"
ls -la "$G"
