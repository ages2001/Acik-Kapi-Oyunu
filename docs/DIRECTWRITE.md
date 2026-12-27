# DirectWrite on Windows versions that have none (REXDW.DLL)

by the Retro Driver Consortium (initial development: ages2001)

DirectWrite (`dwrite.dll`) arrived with Windows 7. Every target of
RetroExtender is older, and programs written for Windows 7 or later use it
more and more as their only way to draw text:

* Firefox 115 lists and draws fonts through GDI when DirectWrite is missing,
  but its "blob image" content - SVG text among others - is written for
  DirectWrite only and ends the program without it;
* newer Chromium, Office and many graphics programs need it for all text.

RetroExtender's answer is **REXDW.DLL**: a real DirectWrite implementation,
not a set of stubs.

## What it is

| Part | Origin | Licence |
|------|--------|---------|
| The DirectWrite API (factories, font collections and sets, font faces, text analysis, shaping, layout, glyph run analysis, GDI interop) | Wine's `dlls/dwrite`, release 11.0, with one patch (`src/dwrite/wine-dwrite.patch`) | LGPL 2.1 or later |
| Font parsing, hinting and rasterising | FreeType 2.14.3, default modules, linked in | FreeType License (FTL) |
| The system font list of old Windows versions, the font file behind a device context, a small C library, the DLL entry point | `src/dwrite/*.c` | as RetroExtender |

The file as a whole is distributed under the LGPL; `tools/mkdwrite.sh`
rebuilds it from the named sources, so it can be replaced by your own build.
The licence texts travel with it (`REXDW\LGPL.TXT`, `FTL.TXT`, `AUTHORS.TXT`,
`SOURCES.TXT` in an installed package).

## How it differs from Wine's build

* **One file, no Unix side.** Wine compiles `freetype.c` into a separate
  Unix library and reaches FreeType with `dlopen()`. Here the same source
  file is part of the DLL and FreeType is linked statically
  (`src/dwrite/compat/`, `rexdw.c`).
* **No C runtime DLL.** NT 3.1 has only CRTDLL, `msvcrt.dll` came later and
  lacks newer names, the Universal CRT needs XP SP2. REXDW.DLL brings the
  ~45 C functions it uses (`rexdwcrt.c`) and imports only KERNEL32, GDI32,
  USER32 and ADVAPI32. The Windows 7 names among those imports
  (`GetLocaleInfoEx`, `InitOnceExecuteOnce`, ...) are served by REXSHIM, and
  on Windows 9x the `*W` names by REXUNI - REXSETUP patches REXDW.DLL like
  any other DLL of the package.
* **The system font collection of old systems** (`rexdwsys.c`). Wine reads
  `HKLM\Software\Microsoft\Windows NT\CurrentVersion\Fonts` and expects file
  names relative to `<windows>\Fonts`. REXDW also reads the Windows 9x key
  (`...\Windows\CurrentVersion\Fonts`), follows NT 3.x `.FOT` stubs to their
  TrueType file (NE resource type 0xCC), looks in `<windows>\Fonts`, the
  system directory and `<windows>\SYSTEM`, and on hosts older than Windows
  2000 adds the package's `REXFONTS` folder (see RUNTIME-PACKS.md).
* **`IDWriteGdiInterop::CreateFontFaceFromHdc`** needs three undocumented
  gdi32 functions of Windows Vista and later (`GetFontRealizationInfo`,
  `GetFontFileInfo`, `GetFontFileData`). They are implemented in
  `rexdwsys.c` with `GetFontData`.
* 32-bit code is plain Pentium code (no CMOV, no SSE).

## How a program gets it

`tools/mkpkg.py --dwrite runtime/dwrite` puts `REXDW.DLL` (32- or 64-bit, by
the program's machine type) next to the program. Then, on a host without
`dwrite.dll`:

* a static import of `dwrite.dll` is renamed to `REXDW.DLL` at install time
  (`REX_ALT_DLLS` in `include/rexdlls.h`);
* `LoadLibrary("dwrite.dll")` - by bare name or from the system directory -
  is answered with `REXDW.DLL` by REXCORE at run time.

A program that ships its own `dwrite.dll` (Supermium's DWriteCore) keeps it.
A package built without `--dwrite` behaves as before.

## Building

    tools/mkdwrite.sh            # -> runtime/dwrite/{x86,x64}/REXDW.DLL + licence texts

Needs mingw-w64 (gcc for i686 and x86_64, `widl`), `curl`, `tar`, `patch`.
The script downloads Wine and FreeType from their projects' servers
(`WINE_VERSION`, `FREETYPE_VERSION`, or `WINE_SRC` / `FREETYPE_SRC` for
unpacked trees), generates the DirectWrite headers from Wine's IDL files,
applies the patch and links with `-nostdlib`.

## Checking it

`DWTEST.EXE` (`src/test/dwtest.c`, built by `build/build.sh test`):

    DWTEST out.txt "Rex 3.1" Arial [dll]

loads DirectWrite, lists the font families, maps the text to glyphs and
prints the rasterised coverage as character art. With `dll` = the path of an
installed package's `REXDW.DLL` it checks RetroExtender's DirectWrite
without a program around it.

## Tracing

Programs often wrap their DirectWrite calls in exception handlers and react
to a failure by silently dropping a font, so REXDW can write down what
happens inside it. Environment variables (e.g. in the profile's `Env=`):

| Variable | Effect |
|----------|--------|
| `REXDW_TRACE=<file>` | Level 1: every FreeType call that fails (font, glyph, size), every exception inside the font back-end (code and `REXDW+offset`, to be looked up in `REXDW.MAP`), and Wine's own `WARN`/`FIXME`/`ERR` lines. |
| `REXDW_TRACE_API=1` | Level 2, with the above: also every DirectWrite call with its arguments (Wine's `TRACE` lines) and every glyph FreeType loads (`FT_Load_Glyph ppem .. adv26.6 .. <family> <style> a=<glyph> b=<flags>`). |
| `REXDW_TRACE_MAX=<kB>` | Size limit of the file (default 16384). |

Lines start with the thread id; several processes append to the same file.
Without `REXDW_TRACE` nothing is formatted or written.

A trace only shows calls that reach REXDW. Whether a program *uses*
DirectWrite for its text at all is the program's decision - Firefox, for
example, loads DirectWrite on any Windows but builds its font list from it
only when the reported Windows version is 6.1.7600 or later (see
EXAMPLE-FF115.md).

## Status

See CHANGELOG.md and COMPAT-MATRIX.md for what has been verified on which
system; nothing is claimed here beyond that.
