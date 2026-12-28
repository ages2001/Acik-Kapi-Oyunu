# RetroExtender runtime packs

Some applications need more than missing-API shims — they need whole runtimes
(.NET, Visual C++ redistributables, DirectX).
RetroExtender treats these as **runtime packs**: deployable bundles that REXSETUP
can apply for a target tier. REX does **not** redistribute third-party binaries;
it integrates them from their own sources under their own licenses.

## What is never used

RetroExtender contains its own code, code of free projects under their
licences (Wine, ReactOS, Mesa, FreeType, mbed TLS, ...; see the `SOURCES.TXT`
files) and Microsoft's redistributable runtime files unchanged. Modified
system files of other projects, "extended kernels" and anything that comes from
source code its owner did not publish are not used, not bundled, not fetched
and not supported as packs.

## Referenced projects

| Pack | Source project | Tier | Role |
|------|----------------|------|------|
| `dotnet9x` | itsmattkc/dotnet9x | Win9x | Runs .NET Framework on 95/98/ME. |
| `dx9` / `dxjun2010` | Microsoft DirectX redist | 9x/2000/XP | DirectX 9.0c and the June 2010 end-user runtime. |
| `vcredist` | abbodi1406/vcredist (GitHub) | NT4–XP x64 | **VisualCppRedist AIO**: every VC++ 2005–2026 runtime the host supports, in one `.exe`. On Windows XP it installs the VC++ 2019 redist and the Universal CRT (KB3118401); silent switch `/aiT`. The AIO is a GitHub *release* asset (not in the git tree); the packager drops it into `runtime/vcredist/`. For programs that carry their own UCRT/`msvcp140`, REX serves that API surface app-locally instead (validated: Firefox 115 on Windows 2000). |

> **DirectX 11+** is intentionally absent: it requires the WDDM driver model
> (Vista+) and cannot be forced onto XP or earlier. D3D11 titles must use a D3D9
> fallback. See the compatibility matrix.

## OPENGL32: two Mesas

Every system before Windows Vista whose display driver brings no OpenGL of its
own (an ICD, or an MCD) gets RetroExtender's. Nothing is replaced: where the
system has an OPENGL32.DLL, ours stands beside the program as RXOPENGL.DLL.

`runtime/rosrt/opengl32.dll` (`tools/mkgl.sh`, 3 MB) is Mesa 8.0.5's software
OpenGL 2.1 with RetroExtender's own triangle rasteriser (`src/opengl`).
`REXGL3.DLL`, `REXGAL3.DLL` and `REXGLA.DLL` (`tools/mkgl3.sh`, 45 MB) are Mesa
24.3.3 with the driver llvmpipe: OpenGL 4.5, core and compatibility profile,
shaders made into machine code. They are fetched at package time from the
mesa-dist-win project and are not part of this repository.

- A processor with SSE2, a system that keeps its registers (WINSIMD does that
  for old Windows) and 120 MB of memory: every context comes from the second
  set, as a display driver gives its highest version to a plain
  `wglCreateContext`.
- Otherwise the second set is loaded only when a program asks
  `wglCreateContextAttribsARB` for version 3 or later; without SSE2 it
  interprets shaders (OpenGL 3.3) and is slow.
- `REX_OPENGL=2` or `4` in a description's `Env=` line decides for one program.
- Programs made before 2008 are told only the extensions of their time; some
  copy the list into a small buffer.

All of it is drawn by the processor. Programs that need a 3-D card start and
draw correctly, they do not become fast. Seen: FurMark 1.39.4 on NT 3.51.
x64 programs have a 64-bit build of the same (`tools/mkgl64.sh`).

## REXDW: DirectWrite

`tools/mkpkg.py --dwrite runtime/dwrite` adds `REXDW.DLL`, a DirectWrite
implementation (Wine's dwrite + FreeType, LGPL) for hosts without
`dwrite.dll`. It is built from source by `tools/mkdwrite.sh`; see
[DIRECTWRITE.md](DIRECTWRITE.md).

## REXFONTS: fonts for the scripts old systems have none for

Not a pack that installs anything: `tools/mkpkg.py --fonts runtime/fonts`
puts TrueType files into the package folder `REXFONTS`, and on hosts older
than Windows 2000 REXSHIM adds them to the session's font table while a
program of the package runs (`AddFontResource` at start, `RemoveFontResource`
at exit). Nothing is copied into the system. `tools/fetchpacks.sh` builds
`runtime/fonts/` from the upstream releases, with the licence texts beside
the fonts:

| File | Font | Covers | Licence |
|------|------|--------|---------|
| `DEJAVU.TTF`, `DEJAVUB.TTF`, `DEJAVUM.TTF` | DejaVu Sans, Bold, Sans Mono 2.37 | Latin Extended, Greek, Cyrillic, Arabic, Hebrew, Armenian, Georgian, Lao, symbols | DejaVu / Bitstream Vera licence |
| `FREESER.TTF` | GNU FreeSerif 2012-05-03 | Devanagari, Bengali, Gurmukhi, Gujarati, Tamil, Kannada, Malayalam, Sinhala, Thai, Ethiopic, ... | GPLv3 with font exception |
| `WQYZEN.TTF` | WenQuanYi Zen Hei 0.9.45 (font 0 of its collection) | Chinese, Japanese kana, Korean Hangul | GPLv2 with font embedding exception |

Not covered: Telugu, Khmer, Tibetan, Myanmar and the supplementary planes
(emoji come with Firefox's own `fonts/TwemojiMozilla.ttf`).

## Fetching the pack payloads

`tools/fetchpacks.sh` downloads the GitHub-released pack binaries into
`runtime/<id>/` (the VC++ AIO and the dotnet9x installer are GitHub *release*
assets, fetched directly). DirectX's June 2010 runtime is supplied by the
packager (`DXJUN2010_URL`, or dropped in). RetroExtender ships none of these third-party binaries in the
source tree; they are fetched at package time.

## Pack descriptor (implemented)

A package can ship a `PACKS.INI` next to `REXPKG.INI`. REXSETUP's `apply_packs()`
reads it after patching the app and writing the profile, and runs every pack
whose tier range covers the detected host. The format:

```ini
[packs]
Ids=vcredist dx9 dotnet9x            ; space/comma separated; the apply order

[pack:dotnet9x]
Name=.NET Framework for Windows 9x
MinTier=WIN9X                        ; lowest host tier that gets this pack
MaxTier=WIN9X                        ; highest; omit for "up to XP x64"
Apply=INSTALL.BAT                    ; command run from  <instdir>\dotnet9x\
```

Mechanism (see `src/setup/rexsetup.c`):

1. REXSETUP tokenises `[packs] Ids`.
2. For each id it reads `[pack:<id>]` and resolves `MinTier`/`MaxTier` through the
   ordered tier table (`WIN32S < NT31 < NT35 < WIN9X < NT4 < NT5 < NT51 < NT52X64`).
3. If `MinTier <= host <= MaxTier`, it runs `Apply` from `<instdir>\<id>\`
   (`cmd /c cd /d <dir> & <Apply>`), where `copy_tree` has already placed the
   pack payload.

Because licensing varies, RetroExtender does **not** redistribute the pack
binaries: the packager drops each pack's own payload into `runtime/<id>/` (from
the pack's source) and lists its id in `Ids`. Packs are expected to install
silently/self-completing, since REXSETUP launches them with `WinExec` and
continues. `runtime/PACKS.INI` in this repo is the reference registry of the
known packs and their tier ranges.

## Closed-source analysis

For applications or components without source, RetroExtender's development uses
**morluto/REA** and **Ghidra** to identify the exact imports and version gates
that need shimming or spoofing, which then feed `src/shim/exports.txt` and the
catalog profiles.

## Not applying a pack twice

A pack section may carry `Version=` and `Present=`:

    [pack:winsimd]
    Apply=WINSIMD.EXE /silent
    Version=1.3
    Present=SYSTEM\CurrentControlSet\Services\winsimd
    Reboot=1

After a pack has been applied REXSETUP records its version under
`HKLM\Software\RetroExtender\Packs`. A later Setup - of another package, or
of RetroExtender itself - skips the pack when the recorded version is the
same and the key named by `Present=` (under HKEY_LOCAL_MACHINE) still exists,
so a driver that is already running does not ask for another restart.
