# RetroExtender profile format (`.RXP`)

A profile is a small INI file placed next to the target executable and named
`<exe-basename>.RXP` (e.g. `7ZFM.EXE` → `7ZFM.RXP`). REXLDR, REXCORE and REXCFG
all read it; REXSETUP and REXCFG write it. REXCORE can also be pointed at an
explicit profile via the `REX_PROFILE` environment variable.

All keys live in the `[RetroExtender]` section.

| Key | Type | Default | Meaning |
|-----|------|---------|---------|
| `AutoRedirect` | bool | `1` | Redirect every missing modern API the target imports to REXSHIM.DLL. |
| `ExportTables` | bool | `0` | Windows NT 3.x: add REXSHIM's functions to the export tables of USER32, GDI32, SHELL32 and COMDLG32 in the program's process, for programs that read export tables themselves (the MSLU loader). Experimental. |
| `InPlace` | bool | `1` | Prepare the program in its own folder (original kept in `_REX\`) so it finds the DLLs and data files beside it. `0` runs a patched copy from `_REX\` instead. A folder that cannot be written always uses the copy. |
| `Redirect` | list | — | Explicit space/comma-separated import names to redirect (used when `AutoRedirect=0`). |
| `ForceCore` | bool | `1` | Bind the program to REXCORE.DLL (compatibility mode, dynamic `GetProcAddress` redirection). Applied at install time. |
| `UniRedirect` | `0`/`1`/auto | auto | Redirect the app's `*W` (wide) imports to REXUNI.DLL. Unset = automatic: on only when the host is Win9x (where the `*W` exports are non-functional stubs); force with `1`, disable with `0`. |
| `CompatMode` | key | `default` | The Windows version reported to the program: a key of the table below, `default` (the system-wide mode) or `none` (the real version). Needs `ForceCore=1`. |
| `Format` | number | — | Written by REXLDR into the profiles it makes (2). `CompatMode=none` in a profile without `Format` and without `Flags` was a fault of older builds; REXLDR sets the right mode once. |
| `SpoofVersion` | `maj.min[.build]` | — | Older form of the same, read when `CompatMode` is absent (e.g. `5.1.2600` = XP). |
| `SpoofPlatform` | int | `2` | With `SpoofVersion`: `VER_PLATFORM_*` id, `2`=NT (default), `1`=Win9x. |
| `Flags` | hex | `0x0` | Bitmask below. |
| `Env` | list | — | `NAME=value;NAME=value...` set in the program's environment before it starts (REXCORE). Besides the program's own variables, REXSHIM reads the ones below. |
| `Env.<tier>` | list | — | Package descriptor only (`REXPKG.INI`): more variables for one kind of Windows - `Env.NT31`, `Env.NT35`, `Env.WIN9X`, `Env.NT4`, `Env.NT5`, `Env.NT51`, `Env.NT52X64`. REXSETUP appends the one that matches the system to `Env` when it writes the profile. |
| `ChildArgs` | string | — | Command-line switches REXCORE inserts after the program name of every child process that runs the same executable (Chromium/Electron helper processes read some switches, such as `--ipc-connection-timeout`, only from their own command line). |
| `Network` | `rex` / `system` | by the program's age | Whose WININET, WINHTTP, CRYPT32 and SChannel the program gets: REXNET.DLL's or the system's (docs/NETWORK.md) |
| `X64` | `yes` / `no` / `ask` | `ask` | What a 32-bit set-up is told that asks whether this is a 64-bit Windows (`IsWow64Process`, `IsWow64Process2`, `GetNativeSystemInfo`). `ask`: a box, once, and only for a set-up that brings an x64 program; the answer is written here. Programs the set-up starts, and the uninstaller, get the same answer (docs/REX64.md) |
| `Args` | string | — | Command-line switches REXCORE adds to the program's own command line, after its name, when they are not there. REXLDR writes the key from a description's `AppArgs` for a program that is started by the shortcut its own installer made. Not used for helper processes (`--type=`) and not where Electron runs as plain Node.js. |
| `Rebase` | bool | `1` | Package descriptor only (programs from their own installer: REXLDR does it always, `_REX\REXBASE.INI`): REXSETUP gives every 32-bit DLL of the program its own load address at installation (from 3C000000h down, largest first; `REXBASE.INI` in the install folder records them). Before Vista a DLL that cannot load at its preferred address is relocated in every process and the changed pages become private memory; `0` leaves the files' addresses as they are. |
| `OnlyOn.<tier>` | list | — | Package descriptor only: payload files (relative paths, separated by spaces) that belong to one kind of Windows; REXSETUP removes them again on every other system. |

### Environment variables REXSHIM reads

| Variable | Effect |
|----------|--------|
| `REX_DATADIR` | Root for the special folders (AppData, Local AppData, ...) on systems that have none; see `docs/NT31-NOTES.md`. |
| `REX_FONTSMOOTH` | `1`: the program is told that font smoothing is on (`SPI_GETFONTSMOOTHING`, type "standard"). Programs that rasterise their own text - browsers through DirectWrite (REXDW.DLL) - draw aliased text when the system setting is off, and NT 3.x / Windows 95 have no such setting to turn on. GDI's own text is not changed. |
| `REX_DEEPCOLOR` | `1`: on a display with fewer than 256 colours the program is told that it has 32 bits per pixel in one plane (`GetDeviceCaps`, compatible bitmaps, `EnumDisplaySettings`). For programs that ask for `BITSPIXEL` alone and take the 1 of a 16-colour display (1 bit, 4 planes) for the depth of the screen. On without being asked for as soon as a program has loaded `AWT.DLL` (Java); `0` switches it off. |
| `REX_REALPIDS` | `1`: on Windows 9x the program gets the system's own process ids (0xFFFxxxxx). Without it RetroExtender shows ids of the Windows NT kind - small positive numbers - because programs for NT keep them in signed variables (`src/common/rexpid.h`). No effect on Windows NT. |
| `REX_UIFONT` | A scalable face (e.g. `Arial`) reported instead of the system's *raster* user-interface fonts ("System", "MS Sans Serif") in `SPI_GETNONCLIENTMETRICS`, `SPI_GETICONMETRICS` and `SPI_GETICONTITLELOGFONT`. For programs whose text engine knows outline fonts only (Firefox draws its menus in a serif fallback otherwise). Size and weight stay the system's; systems whose UI fonts are scalable already are not touched. |
| `REX_TRACE` | A file to which REXCORE, REXSHIM and REXUNI append one line for each call they had to refuse or saw fail, and - from REXCORE - a crash report when the program dies in an unhandled exception (exception, module+offset, registers, every stack value that points into a module). A diagnostic aid. |
| `REX_TRACE_FILES` | With `REX_TRACE`: `1` adds every failing file call of REXUNI (path and error) on Windows 9x. |
| `REX_HANGDUMP` | With `REX_TRACE`: a number of seconds.  REXCORE writes the registers and EBP frame chain of every thread of the process to the trace file after that time, three times at that interval (Windows NT, x86). |
| `REX_TEST_NODIBSEC` | `1`: behave like a host without `CreateDIBSection` (testing the NT 3.1 emulation elsewhere). |

### `Flags` bitmask

| Bit | Name | Effect |
|-----|------|--------|
| `0x0001` | SPOOFVER | (reserved — spoofing is driven by `SpoofVersion`) |
| `0x0002` | FORWARD | API forwarding enabled (set implicitly by `AutoRedirect`) |
| `0x0004` | SINGLECPU | Report a single processor to the app |
| `0x0008` | NOSEH | Disable SEH-hardening shims |
| `0x0010` | HEAPTUNE | Apply a low-fragmentation heap shim |
| `0x0020` | DISABLEDEP | Request DEP/NX opt-out at launch |
| `0x0040` | WINSXS | Synthesize a side-by-side (WinSxS) manifest |
| `0x0080` | HIDPI | Mark the app DPI-unaware |

### Compatibility mode

The reported Windows version can be set **per program**
(`CompatMode=` in its profile) and **system-wide** (the default every program
with `CompatMode=default` gets; value `CompatMode` under
`HKEY_LOCAL_MACHINE\SOFTWARE\RetroExtender`). The program's own setting
wins. `GetVersion`, `GetVersionEx`, `RtlGetVersion`, `VerifyVersionInfo` and
`GetProductInfo` answer from the chosen entry (`src/common/rexosver.h`):

| Key | Windows | Version | Key | Windows | Version |
|-----|---------|---------|-----|---------|---------|
| `WIN95` | Windows 95 | 4.0.950 | `WIN2K8` | Server 2008 | 6.0.6002 SP2 |
| `WIN95B` | Windows 95 OSR2 | 4.0.1111 | `WIN7` | Windows 7 | 6.1.7601 SP1 |
| `WIN98` | Windows 98 | 4.10.1998 | `WIN2K8R2` | Server 2008 R2 | 6.1.7601 SP1 |
| `WIN98SE` | Windows 98 SE | 4.10.2222 | `WIN8` | Windows 8 | 6.2.9200 |
| `WINME` | Windows ME | 4.90.3000 | `WIN2K12` | Server 2012 | 6.2.9200 |
| `NT31` | Windows NT 3.1 | 3.10.511 SP3 | `WIN81` | Windows 8.1 | 6.3.9600 |
| `NT35` | Windows NT 3.5 | 3.50.807 SP3 | `WIN2K12R2` | Server 2012 R2 | 6.3.9600 |
| `NT351` | Windows NT 3.51 | 3.51.1057 SP5 | `WIN10` | Windows 10 | 10.0.19045 |
| `NT40` | Windows NT 4.0 | 4.0.1381 SP6 | `WIN2K16` | Server 2016 | 10.0.14393 |
| `WIN2K` | Windows 2000 | 5.0.2195 SP4 | `WIN2K19` | Server 2019 | 10.0.17763 |
| `WINXP` | Windows XP | 5.1.2600 SP3 | `WIN2K22` | Server 2022 | 10.0.20348 |
| `WINXP64` | XP Professional x64 | 5.2.3790 SP2 | `WIN11` | Windows 11 | 10.0.26100 |
| `WIN2K3` | Server 2003 | 5.2.3790 SP2 | `WIN2K25` | Server 2025 | 10.0.26100 |
| `VISTA` | Windows Vista | 6.0.6002 SP2 | | | |

### Example

```ini
[RetroExtender]
AutoRedirect=1
ForceCore=1
CompatMode=WINXP
Flags=0x84          ; SINGLECPU | HIDPI
```

Edit a profile with `REXCFG.EXE <profile>.RXP` (or `REXCFG.EXE program.exe`);
`REXCFG.EXE /G` sets the system-wide mode. REXSETUP puts a
"<name> Compatibility" item into the Program Manager group on NT 3.x and
makes REXCFG the *Change* button of Add/Remove Programs elsewhere.

Without a dialog, for scripts and unattended installs:

```
REXCFG.EXE program.exe /MODE=WIN7      one program (a key of the table, "default" or "none")
REXCFG.EXE setup.exe /X64=yes          a set-up for x64 programs is told that Windows is a 64-bit one (yes, no or ask)
REXCFG.EXE /G /MODE=WINXP              the system-wide mode (a key of the table or "none")
```

Exit code 0 = stored, 1 = no such mode, 2 = could not be written (the
system-wide mode needs an administrator account on Windows NT).

## Profiles that REXLDR writes itself

A program started through REXLDR that has no `.RXP` gets one:

* `CompatMode=WIN7` (or `default` when the machine has a system-wide mode);
* on a machine whose Windows drive keeps only 8.3 names (Windows NT 3.1 on
  FAT): `Env=REX_DATADIR=<d>:\REXDATA;TEMP=...;TMP=...` on a drive that
  keeps long names - the program's own, else the first fixed one;
* **known programs**: when a description in `APPS\<id>\` of RetroExtender's
  folder names an `AppExe` that lies in the program's folder, its
  `CompatMode`, `ChildArgs`, `Env` / `Env.<tier>` go into the profile, its
  `Neuter=` list and `PebFix=` are applied when the program's files are
  prepared, and its settings files (`FILES.INI`, `F<n>.DAT`) are copied into
  the program's folder where it has none of that name.  The descriptions
  are the REXSETUP package descriptions of `packages/`
  (`tools/mkapps.py` makes the `APPS` folder from them).

A program's own `.RXP` comes before the profile of the program that started
it; a program without one runs with that profile (`REX_PROFILE`).
