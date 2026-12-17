# Worked example: Adobe Flash Player 32 and 10 through RetroExtender

**Validated on a real Windows 95 RTM installation (QEMU).** See
`docs/img/flash32-win95.png` and the raw test log `docs/img/flash32-win95.txt`.

## Where the player comes from

The genuine Adobe Flash Player projectors are ported to legacy Windows by the
author's **[FLASHWIN](https://github.com/ages2001/FLASHWIN)** project: the
player's code is untouched and 8.3-named compatibility proxies (`F32K`, `FPU`,
`FPCPU`, `FP9X`, ...) close every import gap, down to NT 3.1 and Windows 95.
FP32 requires SSE2; on NT 3.1/3.5x/4.0 and Windows 95/98 first edition the OS
does not preserve the XMM registers across threads, so FP32 needs the author's
**[WINSIMD](https://github.com/ages2001/WINSIMD)** 1.3 driver there.

RetroExtender's job for Flash is therefore not import patching (FLASHWIN has
done it) but everything around it:

| What | How |
|------|-----|
| Payload | `tools/mkflash.py` unpacks FLASHWIN's installer payload table (FKP1 trailer, CRC-32 verified per file) into a package folder. Nothing in it is modified. |
| No patching | `Patch=0` in `REXPKG.INI`: REX installs the files untouched. (FLASHWIN's single-file portables find their payload through a trailer at the end of the file - an appended section would break them; the installed tree has no such trailer, but nothing needs patching either.) |
| WINSIMD | a runtime pack (`PACKS.INI`): `MinTier=NT31`, `MaxTier=NT4`, i.e. NT 3.1, 3.5x, 4.0 and 9x. REXSETUP runs `WINSIMD.EXE /silent` from the pack folder and waits; `Reboot=1` tells the user to restart. FP10 marks the pack `Optional=1` (FP10 runs without SSE2 and only uses it as a fast path). |
| Shortcuts | Desktop shortcut + Add/Remove entry on Explorer hosts, a program group with the app and Uninstall items on Program Manager hosts. |
| Icons | `tools/mkappico.py` takes the player's own red Flash icon from `FP32.EXE` and derives the red-X uninstall icon plus 16-colour variants for Program Manager. |
| `.swf` | `Associate=.swf`: HKCR `.swf` -> `RetroExtender.FLASH32` with an open command and icon; on Program Manager hosts also `WIN.INI [Extensions]` for File Manager. The previous owner is logged and restored by REXUNINS. |

## Build the packages

```sh
git clone https://github.com/ages2001/FLASHWIN
git clone https://github.com/ages2001/WINSIMD
python3 tools/mkflash.py FLASHWIN WINSIMD out/
# -> out/FLASH32/ and out/FLASH10/: REXSETUP.EXE + REXPKG.INI + player + WINSIMD\
```

## Install

```bat
REXSETUP.EXE REXPKG.INI C:\FLASH32        (or /S for silent)
```

## What the Windows 95 RTM run showed

The test driver (`src/test/rextdrv.c`) installed the package silently on boot
1, checked the result, restarted, and on boot 2 started the player with the
validation movie `REXTEST.SWF` (built by `tools/mkswf.py`):

```
HOST       boot 1  GetVersion=0xc0000004  tier=Windows 95/98/ME  shell=Explorer
REXSETUP   exit code 0
  log      PACK winsimd
  log      LNK C:\WINDOWS\Desktop\Flash Player 32.lnk
  log      REGKEY Software\Microsoft\Windows\CurrentVersion\Uninstall\FLASH32
  log      ASSOC .swf|RetroExtender.FLASH32|
ARPENTRY   yes
WSVXDREG   yes          (WINSIMD registered as a static VxD)
WSVXD      not loaded   (expected before the restart)
HOST       boot 2
WSVXD      live, 60 status bytes
```

and the player window showed **"RetroExtender Flash test OK - Player: WIN
32,0,0,465 - 6 x 7 = 42"**: the real Flash Player 32 loaded, rendered vector
shapes and device text, and ran ActionScript on Windows 95 RTM, with its SSE2
code protected by WINSIMD.

Windows 95 RTM has no `SHGetSpecialFolderPathA` (that arrived with IE 4); the
Desktop folder was found through REX's `SHGetSpecialFolderLocation` fallback,
and the shortcut was written through a run-time-loaded `IShellLink`, so the
same `REXSETUP.EXE` also runs on NT 3.1, where neither OLE32 nor the shell
exist.
