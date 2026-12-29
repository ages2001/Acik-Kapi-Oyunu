# RetroExtender (REX)

**Runs today's Windows programs on old Windows: NT 3.1 to XP x64, and 95 / 98 / ME.**

*A project of the [Retro Driver Consortium](https://github.com/Retro-Driver-Consortium).
Initial development by ages2001. GNU GPL version 2.*

![Notepad++ 8 on Windows NT 3.1](docs/img/manual/NPP.png)

Start a program or its original installer with RetroExtender. It supplies the
Windows functions, runtime DLLs and formats the old system does not have, and
the program runs. **Files of Windows itself are not changed.**

- **[User Manual](MANUAL.md)** - install, run a program, remove
- **[STATUS.TXT](STATUS.TXT)** - what was seen working, known faults, what is missing
- **[CHANGELOG.md](CHANGELOG.md)** - what changed

> **This is 1.0-prerelease2, a prerelease of 1.0.** Much works, much does not yet. Programs are
> listed as working only when they were seen working on that system.

## Quick start

1. Unpack the whole package.
2. Run `SETUP\REXSETUP.EXE` (not a copy of it alone: it needs the files beside it).
3. Use the **RetroExtender** icon - in Program Manager on NT 3.x, on the
   Desktop elsewhere - and choose the program or installer. Or type
   `REXLDR program.exe`.

Do not start a modern program directly on the old system: without
RetroExtender it ends with an error.

## What it does

| | |
|---|---|
| **Missing functions** | thousands of functions of later KERNEL32, USER32, GDI32, ADVAPI32, WINSOCK ... |
| **Runtimes** | Visual C++ 2005 - 2026, .NET (original set-ups), OLE, common controls, GDI+, Windows Installer |
| **Graphics and sound** | Direct3D 7 - 11 drawn in software, OpenGL up to 4.5, DirectWrite, DirectSound, XAudio, WASAPI |
| **Network** | TLS 1.3, certificates, WinINet and WinHTTP on systems that never had them |
| **Files** | long names on FAT disks of NT 3.1, unpacked Store packages (.appx, .msix, x86) |
| **Version** | the Windows version a program sees, for each program or all of them |

A function that cannot be supplied reports an error; it never pretends to have worked.

## Systems

| System | State |
|---|---|
| Windows NT 3.1 | the main target, tested most |
| NT 3.5, 3.51, 4.0 | many programs; tested less |
| 95, 98, ME | many programs; tested less |
| 2000, XP, XP x64 | newer programs than the system allows; tested least |

Processor: Pentium class; most programs of today need SSE2 (Pentium 4 or
later). On NT 3.1 - 4.0 and 95 / 98 Setup adds **WINSIMD**, the driver that
switches the SSE and AVX instructions on.

## How it works

1. **REXLDR** reads the program's import tables and prepares a copy: each
   function the system lacks is bound to RetroExtender instead.
2. **REXSHIM** (**REXUNI** on 95 / 98 / ME) holds these functions.
3. **REXCORE** is loaded into the program. It answers version questions and
   prepares what the program loads or starts later.
4. **ROSRT**, **VCRT** and the other folders hold the runtime DLLs, used only
   where the system has none.
5. **REXK.SYS** gives drivers of later systems the kernel functions they need.

More: [docs/ARCH.md](docs/ARCH.md).

## Where the code comes from

RetroExtender consists of its own code and of free software under its
licences:

- **Own code:** GPL-2.0.
- **Wine** and **ReactOS:** LGPL-2.1 or later, GPL-2.0 or later.
- **Mesa, FreeType, mbed TLS, zlib, FFmpeg** and fonts: see the `SOURCES.TXT`
  and licence files beside them in `runtime/`.
- **Microsoft's redistributable runtimes** (Visual C++, Universal CRT):
  unchanged files, taken from Microsoft's own or Mozilla's official packages.

**No leaked or otherwise unlawful source code is used**, and no project that
is built on such code is used, bundled or supported.

Programs are only analysed, never changed in what they do. Copy protection,
licence checks and anti-cheat software are left alone.

## Building

On Linux with Open Watcom and mingw-w64 ([docs/BUILDING.md](docs/BUILDING.md)):

```sh
bash build/build.sh all                 # bin/nt31, bin/x86, bin/x64
python3 -I tools/verify_build.py        # checks the result
bash tools/fetchpacks.sh                # the runtime files
bash tools/mkrelease.sh OUT.zip         # the package
```

## Folders

| Folder | Contents |
|---|---|
| `SETUP` | what users install (in the package only) |
| `src`, `include`, `res` | sources and resources |
| `bin` | built files: `nt31`, `x86`, `x64` |
| `runtime` | runtime DLLs, fonts, drivers |
| `packages`, `profiles`, `catalog` | recipes and settings of known programs |
| `docs` | [architecture](docs/ARCH.md), [compatibility](docs/COMPAT-MATRIX.md), [notes on NT 3.1](docs/NT31-NOTES.md), examples |
| `tools`, `build` | build and test scripts |

## Licence

GNU General Public License, version 2: [LICENSE](LICENSE).
Copyright (C) 2026 Retro Driver Consortium; initial development by ages2001.
