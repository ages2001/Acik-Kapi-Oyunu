# RetroExtender - work status (2026-11-16)

**by ages2001**

## Done and verified (QEMU)

* **Electron 44.10.2 on Windows NT 3.1**: self test, menus, pages, GPU /
  renderer / network-service processes each start once. Tray icon with
  context menu and balloon. Audio through Core Audio (AUDIONT, AC'97).
  Screenshots are in `docs/img/electron44-nt31-*.png`; details are in
  `docs/EXAMPLE-ELECTRON.md`.
* **New REXSHIM batches**:
  * 41: LoadImage.
  * 42: ReadDirectoryChangesW (RDTEST).
  * 43: IP Helper / NLA / change notification (IPTEST). Layouts were checked
    against the SDK for x86 and x64.
  * 44: Core Audio over waveOut / waveIn (AUTEST). A 440 Hz tone played
    without gaps on NT 3.1 with AUDIONT and on Windows 95 with WINAUDIO;
    recording ran at 48 kHz.
  * 45: Media Foundation platform objects, checked under Wine.
  * 46: notification area for Program Manager.
  * MMCSS thread priorities.
* **`ChildArgs`** profile key: switches added to the program's own child
  processes. Electron uses it for `--ipc-connection-timeout`.
* **Stack probing for the Open Watcom builds** (`src/common/rexgro.c`,
  `-sg`). A large frame on a new thread used to end the process with exit
  code 80h.
* **Windows 9x fixes**:
  * Device-path prefix (`\\?\`) in REXSHIM's W->A path conversions. This was
    the cause of Firefox's IndexedDB "UnknownErr ActorsParent.cpp:557"; it no
    longer appears.
  * UnlockFileEx now answers ERROR_NOT_LOCKED for a range that is not locked.
* GetComputerNameEx DNS names come from the TCP/IP settings.
* Firefox prefs: `network.notify.changed` is on again.

## Remaining log lines on NT 3.1 Electron (environment, not REX)

* `Failed to read DnsConfig`: the test VM has no DNS server configured.
* GL / shared-context messages: the GPU is switched off on purpose (no D3D11 /
  OpenGL).

## In progress / open

* Electron on Windows 95. The package is being installed onto a FAT16 test
  disk; it has not been run there yet.
* One NS_ERROR_FILE_NOT_FOUND message in Firefox on 95 (no source location
  given).
* Still to do:
  * NT 3.5x / NT 4.0 / 2000 runs of Electron.
  * The remaining applications and games of the list.
  * MyPal and Supermium.
  * DX11 / dxdiag.
  * Office 2007 and the newest official Office.
  * XP / XP x64 (last).
  * The final v1.0 release (`tools/mkrelease.sh`).

## Test helpers added

* `tools`-side harness changes:
  * sound card option `AUDIO=ac97|ac97none|hda` for the NT 3.1 VM;
  * `POSTCMD` and `relclick.py` (PS/2 mouse clicks);
  * the Win95 runner `run95.sh` with `KEYS95` / `EXTRA95` / `AUDOPT95`.
  These live in the scratch test folders, not in this tree.
* Probes `IPTEST`, `AUTEST` and `RDTEST` (`src/test`, `docs/TOOLS.md`).
