# RetroExtender (REX)

**Run modern Windows applications on legacy Windows — honestly.**
*by the Retro Driver Consortium (initial development: ages2001)*

RetroExtender is a compatibility-extension framework for Windows **NT 3.1
through XP x64** and the **Windows 9x** family. It makes applications that
expect a newer Windows load and run on an older one by supplying the Win32
APIs they import but the host lacks, spoofing the OS version when needed,
deploying the right runtime packs, and installing everything with an OS-aware
setup — **without modifying a single operating-system file.**

> **A note on honesty.** RetroExtender pushes each OS tier to its real limit
> and says plainly where that limit is. It will not pretend that the latest
> Steam, VirtualBox, or Visual Studio can run on Windows 95 — those need a
> newer kernel, GPU driver model, CPU features, and RAM that the hardware does
> not have. REX's sweet spot is **Windows 2000 → XP x64**, with a strong assist
> on **NT 4.0 / 9x**, and a native-tooling + packaging role on **NT 3.x**. See
> [docs/COMPAT-MATRIX.md](docs/COMPAT-MATRIX.md) for the full, honest table.

**Just want to use it?** Read the [User Manual](MANUAL.md): install, run a
program, remove - in a few steps.

---

## How it works

The core problem: a modern binary imports, say, `GetTickCount64` or
`InitOnceExecuteOnce` from `kernel32.dll`. On Windows XP or 2000 that export
does not exist, so the loader aborts the process **before any code runs** —
there is nothing to "hook" yet.

RetroExtender solves this with **static import-table rewriting** plus a small
runtime, and never by patching system DLLs:

1. **REXSHIM.DLL** — a clean implementation of the missing modern APIs
   (slim R/W locks, `InitOnce*`, `Fls*`, `GetTickCount64`, `EncodePointer`,
   `GetModuleHandleExA`, large-file `*Ex`, monitor APIs, `RegGetValueA`, …),
   each degrading faithfully to what the host can do.

2. **REXPATCH** (engine: `rexpe`) — rewrites a *copy* of the target so the
   missing imports resolve from REXSHIM instead of the host. For each stolen
   function it points the original name-table slot at a placeholder export the
   host *does* have (so the loader binds cleanly), then appends a fresh import
   descriptor for REXSHIM whose thunk reuses the same IAT slot — so REXSHIM's
   implementation lands exactly where the application calls it. All new data
   goes in an appended `.rex` section; the OS files are untouched.

3. **REXCORE.DLL** — force-loaded into the patched app as an import dependency.
   On load it reads the app's profile and, via IAT patching, spoofs
   `GetVersion`/`GetVersionEx` and wraps `GetProcAddress` so *dynamically*
   resolved modern APIs are also served from REXSHIM. No cross-process
   injection — it works identically from NT 3.1 to XP x64.

4. **REXLDR.EXE** — a launcher that applies a profile, patches the app on first
   run into a `_REX\` twin, deploys the runtime DLLs, and starts it.

5. **REXSETUP.EXE / REXUNINS.EXE** — OS-aware install and uninstall (below).

6. **REXCFG.EXE** / **REXPROP.DLL** — the KernelEx-style compatibility
   editor: the Windows version a program is told it runs on, **per program**
   and as a **system-wide default** (`REXCFG /G`). The list holds every
   DOS-based Windows from 95 on and every NT-based Windows from NT 3.1 to
   Windows 11 (see `docs/PROFILE-FORMAT.md`).

This mechanism is validated end-to-end: a binary importing `GetTickCount64` /
`SetFilePointerEx` (absent on XP) is patched, loads against REXSHIM, and runs.

## Install experience (per the host shell)

| Host | Shortcuts | Uninstall |
|------|-----------|-----------|
| **NT 3.1 / 3.5x** (Program Manager) | Program group with an **application** item, a **Compatibility** item (REXCFG) *and* an **Uninstall** item (via DDE to PROGMAN) | Uninstall item in the group |
| **NT 4.0 / 9x / 2000 / XP** (Explorer) | **Desktop** shortcut for the application only | **Add/Remove Programs** entry (runs REXUNINS; its *Change* button opens REXCFG) |

Icons are first-class: a crisp application icon (`REXAPP.ICO`) and an
**uninstall icon that is the app icon overlaid with a red X** (`REXUNIN.ICO`),
both with a 16-colour variant for the NT 3.x tier.

## Components & tiers

| Binary | Role | NT3.x | NT4/9x · 2000 · XP (x86) | XP x64 |
|--------|------|:-----:|:------------------------:|:------:|
| `REXSHIM.DLL` | missing-API implementations | ✅ | ✅ | ✅ |
| `REXCORE.DLL` | runtime spoof + GPA redirect | ✅ | ✅ | ✅ |
| `REXPATCH.EXE` | import-table patcher | ✅ | ✅ | ✅ |
| `REXLDR.EXE` | launcher | ✅ | ✅ | ✅ |
| `REXSETUP.EXE` | installer | ✅ | ✅ | ✅ |
| `REXUNINS.EXE` | uninstaller | ✅ | ✅ | ✅ |
| `REXCFG.EXE` | compatibility editor | ⏳ | ✅ | ✅ |
| `REXPROP.DLL` | Properties → compatibility tab | — | ✅ | ✅ |
| `REXUNI.DLL` | Win9x Unicode (*W) layer | ✅ | ✅ (9x) | — |

✅ shipped · ⏳ planned for this tier (see the matrix and roadmap). NT 3.x builds
use **Open Watcom** (subsystem 3.10); all other tiers use **mingw-w64**.

## Quick start

**Build** (Linux host with Open Watcom + mingw-w64 — see
[docs/BUILDING.md](docs/BUILDING.md)):

```sh
./build/build.sh all        # -> bin/nt31, bin/x86, bin/x64
python3 tools/mkicons.py     # -> res/REXAPP.ICO, res/REXUNIN.ICO
```

**Patch and run one app by hand:**

```sh
REXPATCH APP.EXE APP_REX.EXE REXSHIM.DLL GetTickCount64 SetFilePointerEx
copy bin\x86\REXSHIM.DLL .
APP_REX.EXE
```

**Or install a package** (see `profiles/REXPKG.SAMPLE.INI`):

```sh
REXSETUP.EXE REXPKG.INI            # interactive
REXSETUP.EXE REXPKG.INI C:\MYAPP /S  # silent, explicit dir
REXSETUP.EXE REXPKG.INI C:\MYAPP /S /PATCH=SOME.DLL   # re-bind one replaced file of an installed package
```

`/PATCH=<file>` is for developers: after one EXE or DLL inside an installed
package was replaced by a fresh, unpatched build, it binds just that file to
the host the way Setup did for the others (nothing is copied or registered).
It also works for a replaced `REXSHIM.DLL` or `REXDW.DLL`.

## Worked examples: real applications

Two official apps, downloaded from their GitHub releases, packaged end-to-end
and launched through REX:

- **7-Zip 24.09** — [docs/EXAMPLE-7ZIP.md](docs/EXAMPLE-7ZIP.md). A conservative
  build: its GUI only needs `GetMonitorInfoA`/`MonitorFromWindow` (absent on
  NT4/95), redirected to REXSHIM. The patched File Manager runs.
- **Notepad++ 8.6.9** — [docs/EXAMPLE-NPP.md](docs/EXAMPLE-NPP.md). A Vista-era
  build with **567 imports**: REX redirects **72 functions** to REXSHIM+REXUNI,
  removes the Vista-only `dwmapi.dll` dependency via whole-DLL redirect, and
  fills the XP `UxTheme` gaps — all from one `REXSETUP` run. The full editor
  launches (`docs/img/npp-rex.png`).

## Repository layout

```
include/    public headers (rex.h, rexapis.h)
src/common/ OS/tier detection, INI parser, path & log helpers
src/shim/   REXSHIM.DLL (missing APIs) + generated export map
src/core/   rexpe import patcher, REXPATCH.EXE, REXCORE.DLL
src/loader/ REXLDR.EXE
src/setup/  REXSETUP.EXE, REXUNINS.EXE, shortcut layer (lnk + PROGMAN DDE)
src/shell/  REXCFG.EXE compatibility editor
res/        icons + resource scripts
catalog/    machine-readable app catalog (COMPAT.INI)
runtime/    runtime-pack registry (PACKS.INI: .NET / DX / VC++ / kernel back-ports)
profiles/   sample .RXP profiles + package template
build/      cross-build orchestrator (Watcom + mingw)
docs/       architecture, build, profile format, compatibility matrix
bin/        prebuilt binaries: nt31/ x86/ x64/
```

## Status

**v0.3.0 — Windows NT 3.1 as a real target.** The patch engine, shim (REXSHIM
batches 1–14 + generated stubs, ~950 exports), core, launcher,
installer/uninstaller, compatibility editor, Win9x Unicode layer (REXUNI, 7
batches) and icons are built and load-checked on **NT 3.1, 3.5, 3.51, 95 RTM,
98 FE and 2000** every build.

**Validated on real systems (QEMU):** Firefox 52.9 ESR and Firefox 115 ESR on
Windows 2000 (earlier build, local test page), 7-Zip 24.09 and Flash Player 32
on Windows 95 RTM.

**Firefox 115 ESR on Windows NT 3.1 — in progress, not yet rendering a page.**
On a real NT 3.1 installation (QEMU, UNINTLDR for 1 GB, WINSIMD 1.4 for SSE2)
REXSETUP installs it to NTFS with a Program Manager group, every DLL loads,
XPCOM, the JS engine, the widget layer and nsAppShell start. Each blocker found
on the way is fixed and written up in [docs/NT31-NOTES.md](docs/NT31-NOTES.md)
(loader binding rules, UTF-8, COM apartments, delay loads, Winsock ordinals,
JIT page protection, message-only windows, a random generator without
CryptoAPI). The browser window does not appear yet; that is the current work.

**Internet:** guests can reach the network only through the host's HTTPS proxy
(`vmtest.py --net-proxy`: QEMU user networking with `restrict=on`, one
forwarded port). On Windows 2000 the network comes up (DHCP, 10.0.2.15);
Firefox 115 started there with the proxy policy but did not paint page
content in this build's runs — under investigation, so browsing is **not**
claimed as validated. NT 3.1 networking needs TCP/IP files the test image
lacks (ages2001's RLTKLANT NDIS 3.0 driver is ready for it).

**Import-complete** (simrex, real export tables of NT 3.1 → 2000, now including
delay-load imports): 7-Zip 26.06, WinRAR 7.01, CPU-Z 3.02, CPython 3.15.2,
Firefox 115 ESR (only ANGLE's `d3d9` and the COM proxy DLL's `rpcrt4` NDR
calls remain, both optional paths). See
[docs/COMPAT-MATRIX.md](docs/COMPAT-MATRIX.md) and [CHANGELOG.md](CHANGELOG.md).

## Credits & references

By **ages2001**. RetroExtender interoperates with (but does not bundle) these
excellent projects — see [docs/RUNTIME-PACKS.md](docs/RUNTIME-PACKS.md):
one-core-api (shorthorn-project), dotnet9x, dotnet48-win98, cncnet-win98,
KernelEx, and the BlackWingCat Windows 2000 Extended Kernel. Closed-source
analysis uses morluto/REA and Ghidra.

Licensed under the GNU General Public License, version 2 — see [LICENSE](LICENSE).
