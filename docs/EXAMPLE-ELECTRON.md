# Example: Electron applications

**by the Retro Driver Consortium (initial development: ages2001)**

Electron bundles Chromium and Node.js; an application is `electron.exe`
(often renamed) with its `resources` folder (`app.asar` or `app\`). The
`ELECTRON` package carries **electron-legacy 44.10.2** (Chromium 152,
Node 24, win32-ia32; github.com/Alex313031/electron-legacy) with its sample
application, the self test. Any other Electron application is packaged the
same way: its executable and its `resources`, `AppExe` set to its name.

## The package

`packages/ELECTRON/REXPKG.INI`:

| Key | Value | Why |
|---|---|---|
| `CompatMode` | `WIN7` | Electron 44 asks the version at start-up and refuses older ones |
| `AppArgs` | `--no-sandbox --disable-gpu --disable-gpu-sandbox --disable-gpu-compositing --disable-software-rasterizer` | the sandbox needs restricted tokens, integrity levels and job objects of later Windows; there is no Direct3D 11, so Skia draws in software |
| `ChildArgs` | `--ipc-connection-timeout=600` | helper processes end themselves when the browser's first IPC reply takes longer than 15 s (it did on the emulated NT 3.1 machine while the application loaded) |
| `LongNames` | `1` | the application needs long file names (NT 3.1 on FAT: data goes to `REXDATA` on the install drive) |

## What Electron asks of the system (and what REX answers)

Measured on Windows NT 3.1 in QEMU, step by step from the first crash to a
clean log (`--enable-logging=file --v=1`, `REX_TRACE`, gdb on
`KiUserExceptionDispatcher` and `NtTerminateProcess`):

| What stopped it, or what it logged | REX answer |
|---|---|
| main function on a fiber, `IsThreadAFiber` CHECK | user-mode fibers (shimapi13.c) |
| UI language CHECK (`GetLocaleInfoW(LOCALE_SISO639LANGNAME)`) | later LCTYPEs, UI language lists (shimapi33.c) |
| `RtlCaptureStackBackTrace` access violation in NT 3.1's ntdll | REX's own frame walk (shimapi4.c) |
| delay-load helper: COMCTL32 #345 missing | task dialog (shimapi34.c), GetProcAddress by ordinal |
| `uv_os_homedir returned UNKNOWN` | USERENV profile folders (shimapi10.c) |
| POWRPROF, SHLWAPI path functions, UIAutomationCore, PDH, MF, MMDevAPI missing | shimapi35 - 37 |
| `optional.value()` after the SDDL string "WD" | SDDL conversions (shimapi38.c) |
| network service restarted 17 000 times | job objects (shimapi40.c) |
| PartitionAlloc discard CHECK | DiscardVirtualMemory, MEM_RESET |
| "Failed to load image ... icon.ico" | LoadImage (shimapi41.c) |
| "DNS hosts watch failed to start" | ReadDirectoryChangesW (shimapi42.c) |
| "WSALookupServiceBegin failed with: 120" | NLA, IP Helper (shimapi43.c) |
| exit code 80h without an exception, 2 s after start | stack probing for large frames (`src/common/rexgro.c`) |
| "CoCreateInstance(MMDeviceEnumerator) failed: 80040154" | Core Audio over waveOut (shimapi44.c) |
| "Failed to start Media Foundation" | Media Foundation platform (shimapi45.c) |
| "Unable to create status tray icon" | notification area (shimapi46.c) |
| "Network service crashed or was terminated" (no IPC reply in 15 s) | `ChildArgs` |

## Result on Windows NT 3.1 (QEMU, AC'97 with AUDIONT)

The self test window with its menu, rendered pages, the tray icon with its
context menu and a balloon (`docs/img/electron44-nt31-*.png`); the GPU
process, renderers and the network service each started once; audio
devices listed through Core Audio. What the log still says, and why:

* `Failed to read DnsConfig` - the test machine has no DNS server
  configured (its only way out is the host's HTTPS proxy); a machine with
  one configured has a DNS configuration to read.
* `Passthrough is not supported, GL is disabled` and `Failed to create
  shared context for virtualization` - the GPU is switched off on purpose
  (`--disable-gpu`): no Direct3D 11 / OpenGL driver on these systems.

## Other systems

See COMPAT-MATRIX.md for the marks per system.
