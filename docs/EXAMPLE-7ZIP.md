# Worked example: packaging real 7-Zip 24.09 with RetroExtender

This is a complete, real run-through using the official **7-Zip 24.09** binaries
(from the `ip7z/7zip` GitHub release), start to finish. It shows exactly what
RetroExtender does for a real modern application and, honestly, where its value
actually lies for this one.

## 1. What the binary actually needs

7-Zip 24.09 is engineered conservatively: its executables link against
**subsystem 4.0** and import almost nothing modern. Analysing the imports:

| Binary | Imports absent on older Windows |
|--------|---------------------------------|
| `7zFM.exe` (GUI file manager) | `GetMonitorInfoA`, `MonitorFromWindow` (user32) |
| `7zG.exe` (GUI extractor) | `GetMonitorInfoA`, `MonitorFromWindow` |
| `7z.exe`, `7z.dll` | none |

Those two multi-monitor APIs exist on Windows 98/2000/XP but **not on Windows 95
or NT 4.0**. So the honest picture: 7-Zip 24.09 already runs on 2000/XP as-is;
**RetroExtender's concrete value here is making the GUI load on NT 4.0 and
Windows 95**, by supplying those two APIs from REXSHIM. (`7z.exe` needs nothing.)

## 2. Redirect the blocking imports

```sh
REXPATCH 7zFM.exe 7ZFM.EXE REXSHIM.DLL GetMonitorInfoA MonitorFromWindow
REXPATCH 7zG.exe  7ZG.EXE  REXSHIM.DLL GetMonitorInfoA MonitorFromWindow
```

After patching, `7ZFM.EXE` imports `GetMonitorInfoA` / `MonitorFromWindow` from
`REXSHIM.DLL` instead of `USER32.DLL`, so the NT 4.0 / 95 loader no longer
aborts. REXSHIM's implementations return the primary-monitor geometry, which is
exactly what a single-display retro machine has.

Verified: the patched `7ZFM.EXE` launches and renders its File Manager window
with REXSHIM present (see `docs/img/7zip-rex.png`).

## 3. Package it

`REXPKG.INI`:

```ini
[Package]
Name=7-Zip 24.09 (RetroExtender)
AppId=7ZIP
AppExe=7ZFM.EXE
Icon=REXAPP.ICO
ShortcutName=7-Zip File Manager
Group=7-Zip

[RetroExtender]
AutoRedirect=1
ForceCore=1
SpoofVersion=5.1.2600
```

Package folder = the patched `7ZFM.EXE`/`7ZG.EXE`, the rest of 7-Zip
(`7z.exe`, `7z.dll`, `7-zip.dll`, `Lang\`, `License.txt`), the REX runtime
(`REXSHIM.DLL`, `REXCORE.DLL`, `REXLDR.EXE`, `REXUNINS.EXE`, `REXCFG.EXE`), the
icons, and `REXSETUP.EXE`.

## 4. Install

```sh
REXSETUP.EXE REXPKG.INI C:\7ZIP        # or /S for silent
```

Result (validated): 7-Zip installed to `C:\7ZIP`, `7ZFM.RXP` profile written,
`7ZFM.EXE` importing from REXSHIM, a Desktop shortcut (Explorer hosts) or a
program-group item (Program Manager hosts), and an Add/Remove Programs entry.
`REXUNINS.EXE` reverses it all.

## Real-hardware note: the C runtime

Running the patched `7ZFM.EXE` on a **bare Windows 95 RTM** install surfaced a
second, non-REX dependency: 7-Zip is dynamically linked against **MSVCRT.DLL**,
which Windows 95 RTM does not ship (it arrived with later systems / IE). This is
not an API gap REXSHIM fills — it is a *runtime* the application needs, exactly
what RetroExtender's **runtime packs** (`runtime/PACKS.INI`, the `vcredist` pack)
are for. The fix is to deploy a period-appropriate `MSVCRT.DLL` beside the app
(the package folder, copied by REXSETUP). With `MSVCRT.DLL` present, the
REX-patched 7-Zip loads and runs on real Windows 95.

The lesson is the honest one the matrix already states: REX resolves missing
*APIs* and missing *system DLLs*; an app's own redistributable runtimes still
have to be deployed with it.

## Takeaway

RetroExtender did the real, useful thing here — made a current application's GUI
load on an OS it would otherwise refuse to start on — and the honest scope note
is equally real: 7-Zip needed *very little*, because it was already built
carefully. Heavier applications need far more of REXSHIM (condition variables,
locale-name APIs, …) and, past a point, hit the physical walls documented in
`COMPAT-MATRIX.md`.
