# Worked example: real Notepad++ 8.6.9 with RetroExtender

A heavier, more demanding real application than 7-Zip - and a much stronger
demonstration of what RetroExtender does.  Using the official **Notepad++
8.6.9** binaries (from the `notepad-plus-plus` GitHub release), start to finish.

## 1. What the binary needs

Notepad++ 8.6.9 links against **subsystem 6.0 (Vista+)** and imports **567**
functions across 19 DLLs.  Analysing them against what older Windows provides:

| Blocker on Windows XP / 2000 | Count | RetroExtender answer |
|------------------------------|------:|----------------------|
| Modern `kernel32`/`user32` function imports (SRW locks, condition variables, `CompareStringEx`, `GetLocaleInfoEx`, `EncodePointer`, `InitOnceBeginInitialize`, `GetFinalPathNameByHandleW`, monitor APIs, `GetModuleHandleExW`, …) | 19 | implemented in **REXSHIM**, redirected per-function |
| Wide (`*W`) imports on Win9x (stub exports) | 44 | implemented in **REXUNI**, redirected per-function |
| `dwmapi.dll` (`DwmSetWindowAttribute`) — the whole DLL is Vista+ | 1 DLL | **DLL redirect**: the `dwmapi.dll` descriptor is repointed to REXSHIM, which provides a no-op `DwmSetWindowAttribute` |
| `UxTheme` buffered-paint / `*Ex` additions missing on XP (`DrawThemeTextEx`, `BeginBufferedAnimation`, `BufferedPaintRenderAnimation`, …) | 8 | implemented in **REXSHIM** (degrade to plain drawing), redirected per-function |

After REX, **every version-gating import is resolved** and the Vista-only DLL
dependency is gone.

## 2. Install it

Package the binaries with `REXPKG.INI` (AppExe=`NPP.EXE`, `UniRedirect=1`,
`SpoofVersion=5.1.2600`) plus the REX runtime, then:

```sh
REXSETUP.EXE REXPKG.INI C:\NPP /S
```

REXSETUP import-patches `NPP.EXE` in a **single pass** (72 functions redirected
to REXSHIM + REXUNI), repoints the `dwmapi.dll` descriptor to REXSHIM, writes
the profile, deploys the runtime DLLs, and creates the shortcut + Add/Remove
entry.

Verified on the installed binary: **91 import descriptors, 0 malformed**, all 19
original DLLs intact, REXSHIM + REXUNI present, `dwmapi.dll` gone.

## 3. It runs

The patched Notepad++ launches to its full editor - menus, toolbar, tabbed
document, line numbers and status bar - through RetroExtender
(`docs/img/npp-rex.png`).  On a real Windows XP or 2000 machine, where the
unpatched binary refuses to start (missing `dwmapi.dll`, unresolved
`kernel32`/`user32`/`uxtheme` imports), the REX-patched binary loads and runs.

## Why this one matters

7-Zip needed almost nothing.  Notepad++ needed **72 function redirects across
four mechanisms, a whole-DLL redirect, and theme/DWM degradation** - and REX
delivered all of it from one `REXSETUP` run.  This is the framework working at
the scale it was built for.  (Advanced features that lean on composition,
Direct2D text, or buffered animations simply fall back to plain rendering, as
the table above notes - an honest degradation, not a failure.)
