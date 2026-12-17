# Building RetroExtender

RetroExtender cross-compiles on a Linux host to PE binaries for every tier.

## Toolchain

| Target | Toolchain | Produces |
|--------|-----------|----------|
| `bin/nt31/` | **Open Watcom v2** (`wcc386`/`wlink`, subsystem 3.10) | NT 3.1 / 3.5 / 3.51 (also runs on NT4/9x) |
| `bin/x86/`  | **mingw-w64 i686** (subsystem 4.0) | NT4 / 2000 / XP / Win9x |
| `bin/x64/`  | **mingw-w64 x86_64** | XP x64 / Server 2003 x64 |

Install on Debian/Ubuntu:

```sh
sudo apt-get install -y gcc-mingw-w64-i686 gcc-mingw-w64-x86-64 \
                        binutils-mingw-w64 mingw-w64-tools \
                        p7zip-full imagemagick icoutils
# Open Watcom v2 snapshot:
curl -L -o ow.tar.xz \
  https://github.com/open-watcom/open-watcom-v2/releases/download/Current-build/ow-snapshot.tar.xz
sudo mkdir -p /opt/watcom && sudo tar -xJf ow.tar.xz -C /opt/watcom
```

`build/rexenv.sh` auto-detects `/opt/watcom` and the mingw prefixes; override
`WATCOM`, `REX_MINGW32`, `REX_MINGW64` to point elsewhere. Any toolchain that
is missing is simply skipped (the build reports which tiers it produced).

## Commands

```sh
./build/build.sh all          # everything, all available tiers
./build/build.sh clean        # wipe build/obj and bin/*
./build/build.sh shim         # one component (common | shim | core | loader | setup | shell)
python3 tools/mkicons.py      # (re)generate res/*.ICO   (needs Pillow + icoutils)
```

Outputs land in `bin/nt31`, `bin/x86`, `bin/x64`.

## Notes

- The REXSHIM export table is generated at build time by `build/mkdef.sh`,
  which resolves each implementation's real symbol decoration from the compiled
  object and emits a `.def` exporting the exact Win32 names applications import.
- `src/core/rexpe.c` is freestanding and also builds with the host `gcc` for
  fast testing (`gcc -Iinclude -Isrc/core src/core/rexpe.c src/core/rexpatch.c
  -o rexpatch_host`).
- NT 3.x builds of REXSHIM/REXCORE/REXCFG are currently deferred (Open Watcom
  export-naming + resource handling); REXPATCH/REXLDR/REXSETUP/REXUNINS build
  for NT 3.x today.
