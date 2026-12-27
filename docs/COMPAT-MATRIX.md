# RetroExtender Compatibility Matrix

**by the Retro Driver Consortium (initial development: ages2001)**

This document is deliberately honest. RetroExtender raises the ceiling of what
runs on legacy Windows as far as the hardware and the operating system will
physically allow, and it marks clearly where that ceiling is. A compatibility
shim can supply a missing API; it cannot supply a newer kernel, a newer driver
model, a GPU capability, a CPU instruction set, or RAM the machine does not
have. It also cannot make a server accept a client it has retired.

## How the marks were obtained

| Mark | Meaning |
|------|---------|
| **V** | **Validated**: installed with REXSETUP and run on that real OS in QEMU (`tools/vmtest.py`), screenshot/log in `docs/img/`. |
| **S** | **Import-complete**: `tools/simrex.py` against the real export tables of that OS (NT 3.1, 3.5, 3.51, 95 RTM, 98 FE, 2000 images), after REX's patch, finds nothing missing. Expected to load; not yet run there. |
| **N** | Runs **natively** (the vendor supported this OS for this version); REX adds packaging/install only. |
| **o** | Only an **older** version reaches this OS (named in the notes). |
| **–** | No path: a hard wall (reason in the notes). |
| **·** | Not evaluated on this OS (no test image / export database for it). Inferred notes given where safe. |

Columns: NT 3.1 · NT 3.5x · NT 4.0 · Windows 95 · 98 · ME · 2000 · XP · XP x64.
The REX runtime itself (all of `bin/x86`) is checked to load on NT 3.1, 3.5, 3.51, 95 RTM,
98 FE and 2000 by every build (`tools/verify_build.py`); `bin/x64` is for XP x64.

## Applications — the requested list

| Application (version) | NT3.1 | NT3.5x | NT4 | 95 | 98 | ME | 2000 | XP | XP x64 | Notes |
|---|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|---|
| **Adobe Flash Player 32** (32.0.0.465) | N | N | N | **V** | N | N | N | N | N | Via ages2001's **FLASHWIN** port, packaged by REX (`FLASH32`) with the **WINSIMD 1.4** runtime pack on NT 3.x/4.0/95/98 FE (SSE2 state). Validated on 95 RTM: install, VxD live after restart, SWF plays. |
| **Adobe Flash Player 10** (10.3.183.90) | N | N | N | N | N | N | N | N | N | FLASHWIN `FLASH10`; runs without SSE2, WINSIMD optional (fast path). |
| **7-Zip** (**26.06**, latest) | S | S | · | S (**V¹** 24.09) | S | · | S | N | N | Unicode-only program. All six export tables check clean after REX (`7ZIP` package): REXUNI *W layer and REXCORE "XP" on 9x; on NT 3.x / 95 RTM the **ReactOS runtime** (comctl32 6 list view / image lists / property sheets, msvcrt, shlwapi) is placed next to it; NT 3.1 gets IAT relocation. ¹ 24.09 validated on real 95 RTM (`docs/img/7zip-win95.png`). |
| **CPU-Z** (3.02, latest) | S | S | · | S | S | · | S | N | N | `CPUZ` package: GDI+ from the ReactOS runtime where `gdiplus.dll` is missing (all below XP). Its hardware-access kernel driver is an XP-era NT driver: on 9x and NT 3.x/4.0 CPU-Z shows what CPUID and the user-mode queries report. |
| **GPU-Z** | – | – | – | – | – | – | o | o | o | Current GPU-Z needs Windows 7+ and a WDDM display driver to query (WDDM wall); older GPU-Z 0.x releases run on XP. |
| **AIDA64** (8.40, latest) | – | – | – | – | – | – | – | – | o | AIDA64 8.x is a **64-bit only** program (x64, UPX); of the target systems only XP x64 can host it, and its `kerneld` driver needs Windows 7+ x64 kernel APIs. Older AIDA64 (6.x x86) for 2000/XP. |
| **Python** (**3.15.2**, latest) | S | S | · | S | S | · | S | S | N | python.org's x86 embeddable build checks clean on all six export tables with an app-local UCRT (`ucrtbase.dll` + api-ms-win-crt, Microsoft's app-local redistributable) and the ReactOS runtime; REXSHIM batch 13 (DLL directories, CopyFile2, stack limits, PathCch, Winsock 2 over 1.1, ...); REXCORE maps `LOAD_LIBRARY_SEARCH_*`. OpenSSL's async fibers use the host's fibers (NT 3.51+/98+). |
| **Notepad++** (**8.9.9.1**, latest) | S | S | · | S | S | · | S | N | N | `NPP` package (portable zip). The import checks find nothing missing on NT 3.1, 3.5, 95, 98 and 2000 after REX (ReactOS runtime on NT 3.x / 95; CertNameToStr from batch 49; its updater GUP.EXE gets WLDAP32 from batch 55). Not yet run on a VM. |
| **WinRAR** (7.01 x86 = last 32-bit; 7.23 x64) | S | S | · | S | S | · | S | N | N (7.23) | WinRAR 7.10+ is 64-bit only, so x86 systems get 7.01 (`WINRAR` package, `LongNames=1`, `PAYLOAD.RXA`, ReactOS runtime on NT 3.x / 95). Ordinal imports (comctl32 #381, shell32 #100) are redirected by name. Shareware (40-day trial). |
| **HxD** (2.5) | · | · | · | · | · | · | · | N | N | Older HxD 1.7 for 9x/NT4 (o). |
| **UltraISO** (9.7, trial) | **V** | · | · | · | · | · | N | N | N | `ULTRAISO` package (ReactOS runtime, `PAYLOAD.RXA`). On NT 3.1: both file lists, menus, the system's file dialogs; a file added to a new image and saved, the ISO read back with identical content (`docs/img/ultraiso-nt31.png`). OLE Automation types and the shell's file operations come from REXSHIM. Its virtual drive (`drivers\ISODrive`) and disc burning are kernel drivers / ASPI of Windows 2000 and later and are not available below. |
| **IrfanView** (4.76) | **V** | · | · | · | · | · | N | N | N | `IRFANV` package (ReactOS runtime). On NT 3.1: JPEG shown at 100 %, toolbar, status bar (`docs/img/irfanview-nt31.png`). Plug-ins not yet checked. |
| **Daemon Tools** | – | – | – | – | – | – | o | o | o | Needs its kernel-mode virtual SCSI driver; only DT Lite 4.x-era loads (2000/XP). Driver model wall below. |
| **Internet Download Manager** | · | · | · | · | · | · | · | N | N | Older IDM 6.x builds for 2000; browser integration depends on the browser. |
| **Java** (Azul Zulu **8u512**, current Java 8) | – | – | · | – | – | – | **S** | S | S | Current Java 8 builds target Windows 7 (Vista thread pool via msvcp140, `K32*` psapi aliases, CNG). REX batch 6 supplies all of it: **0 missing on 2000** and therefore on XP. Package `JAVA8` + Java 8 Info app. 9x/NT 3.x: no Java 8 (o: JRE 1.3-1.5). |
| **Minecraft** (Java Edition) | – | – | – | – | – | – | o | o | o | Needs Java (above) **and** OpenGL 2+ drivers; old MC releases on Java 8 run where a GL driver exists. Modern launcher is Win10-class; Bedrock is UWP. |
| **Rust** toolchain | – | – | – | – | – | – | – | o | o | rustc ≥1.7x is Windows 7+ only. Programs *built* by Rust can target older Windows. |
| **Steam** | – | – | – | – | – | – | – | – | – | Not Electron, but Valve ended XP/Vista clients on 1 Jan 2019 and Windows 7/8 in 2024; servers refuse old clients. **Server-side wall.** Store/community web pages via Supermium on XP. |
| **WhatsApp** | – | – | – | – | – | – | – | o | o | The current desktop app is UWP (out of scope); **WhatsApp Web** in Firefox 115 / Supermium is the path. |
| **Chromium / Supermium** (latest) | – | – | – | – | – | – | – | N | N | Supermium is self-contained for XP (its own `pwrp_k32` layer). Below XP: no modern browser engine. |
| **MyPal** | – | – | – | – | – | – | – | N | N | XP-class Gecko fork, self-contained. |
| **Firefox** (**115.45.0 ESR**, the last Firefox line for Windows 7; later ones are Windows 10 only) | **V** | S | · | **V** | S | · | **V** (115.44, 52.9 ESR) | N (52.9) · S (115) | N (52.9) · S (115) | `FF115` package with **REXDW.DLL** (DirectWrite, `docs/DIRECTWRITE.md`), REXFONTS and WINSIMD 1.4. **Windows NT 3.1 - validated on the real internet** (QEMU, through the test host's HTTPS proxy): example.org in Latin / Arabic / Chinese / Cyrillic, MDN (SVG text), Stack Overflow, html5test.co **541 / 588**, css3test.com 54 %, badssl.com and its expired-certificate warning, a public Google Docs document, Wikimedia Commons, OpenStreetMap, Wikipedia, YouTube home page, WhatsApp Web's log-in page; WebM video plays (`docs/img/ff115-nt31-mdn.png`, `-html5test.png`, `-video.png`, `-scripts.png`); IndexedDB, localStorage. **Windows 95 RTM - validated** with local pages (no network card in that test image yet): UI, text in many scripts, colour emoji, SVG text, 19+ minutes without a fault (`docs/img/ff115-win95-emoji.png`). **Windows 2000 - validated** with 115.44 (`docs/img/ff115-win2000.png`) and Firefox 52.9 ESR (`ff52-win2000.png`). **Not available / open**: H.264 and AAC (Firefox decodes them through Media Foundation, which these systems lack; VP8/VP9/AV1/Opus/Vorbis are built in); WebGL (needs Direct3D 9Ex/11); one process only, so no service workers; colour emoji missing on NT 3.1; details and the list of what could not be measured in the test environment in EXAMPLE-FF115.md. NT 3.5x, 98: import-complete, not run yet. NT 4.0, ME: no test image here. |
| **Electron** (electron-legacy **44.10.2**: Chromium 152, Node 24; any Electron application packaged the same way) | **V** | · | · | · | · | · | · | · | · | `ELECTRON` package (EXAMPLE-ELECTRON.md). **Windows NT 3.1 - validated** in QEMU: the self-test application, its menus and pages, tray icon with context menu and balloon (REX notification area), Core Audio endpoints over AUDIONT, the GPU / renderer / network-service processes each started once (`docs/img/electron44-nt31-selftest.png`, `-traymenu.png`, `-balloon.png`). GPU off (no Direct3D 11 / OpenGL), Skia in software. Other systems: in progress. |
| **VirtualBox** | – | – | – | – | – | – | – | o (4.3.40) | o (4.3.40) | Ring-0 hypervisor driver: no shim path. 4.3.40 is the last officially XP-hosted release (5.1.x reportedly works unofficially). |
| **VLC media player** | o (0.8) | o (0.8) | o (1.1) | o (1.1) | o (1.1) | o (1.1) | o (2.2.8) | **N/S** (3.0.21) | N/S (3.0.21) | VideoLAN restored Windows XP support in 3.0.x, so **3.0.21** (the current release) runs on XP SP3; REX covers its few Vista/7 imports where present. Below XP the newest that reaches each tier: VLC 2.2.8 (2000), 1.1.11 (NT4/9x/2000), 0.8.6i (NT 3.x/9x). Not a wall — only the version moves with the tier. |
| **OBS Studio** | – | – | – | – | – | – | – | – | – | Needs D3D11/OpenGL 3.3 and Windows 10; OBS Classic needs D3D10 (Vista WDDM). GPU driver-model wall. |
| **Visual Studio** | – | – | o (6.0) | o (6.0) | o (6.0) | o (6.0) | o (2005) | o (2010) | o (2010) | VS 2022 is Win10-only. Last per OS: VS 6.0 (95/98/NT4), VS 2005 (2000), VS 2010 (XP). Modern build tools can *target* old Windows from a modern host. |
| **VS Code** (**1.83.1**, the last 32-bit release; 1.84+ are x64 only) | · | · | · | · | · | · | · | · | o (x64 builds) | `VSCODE` recipe: Electron 25 packaged as `ELECTRON` is, portable mode, updater and telemetry off; REXDW for its static DirectWrite import, batch 56 for the Windows 8 package / app-container queries. Not yet built or run. |
| **Winamp** (**5.9.2**, latest) | · | · | · | · | · | · | · | · | · | `WINAMP` package with the app-local UCRT; on NT 3.1 the ACM and PCM converter of batch 54. What the import checks still list are plug-ins needing the Windows Media Format runtime (they load, WMA does not play) and the UAC proxy DLL (not used before Vista). Not yet run. |
| **StarWind V2V Image Converter** | S | S | · | S | S | · | S | N | N | `STARV2V` package; import checks clean after batch 49 and REXUNI EnumResourceTypesW / DefDlgProcW. Not yet run. |
| **BOOTICE** (1.3.4.0) | · | · | · | · | · | · | · | N | N (x64 build) | `BOOTICE` package (UPX-packed, so only runs tell). On 95: the token functions (batch 60) got it past "OpenProcessToken failed"; it then stops at its own "key not supported by BIOS Int 16h" check (open). Its disk functions need raw sector access, which Windows 9x gives only to a VxD (measured with DKTEST): not there yet. |
| **Rufus** (4.16) | · | · | · | · | · | · | · | · | · | UPX-packed; underneath ~35 ntdll calls, Windows 7 kernel32 calls, delay-loaded VirtDisk / setupapi / wininet. Not yet run. On 9x its disk functions meet the same raw-disk limit as BOOTICE. |

## Runtimes

| Runtime | NT3.1 | NT3.5x | NT4 | 95 | 98 | ME | 2000 | XP | XP x64 | Notes |
|---|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|---|
| SIMD (SSE..AVX) state | V⁴ | ·⁴ | V⁴ | **V** | ·⁴ | N | N | N | N | **WINSIMD 1.4** pack (`MinTier=NT31 MaxTier=NT4`). ⁴ validated by the WINSIMD project itself on NT 3.1/NT 4.0. |
| .NET 1.0/1.1 | – | – | N | N | N | N | N | N | N | |
| .NET 2.0–3.5 | – | – | – | P | P | P | N | N | N | 9x via the `dotnet9x` pack. |
| .NET 4.0 / 4.8 | – | – | – | – | P (4.8) | – | P | N | N | Through RetroExtender's own .NET support (CLR host, MSCOREE); see STATUS.TXT for what was seen where. |
| VC++ 2005–2015 | – | – | P | P | P | P | N | N | N | |
| VC++ 2015–2022 (UCRT, msvcp140 14.3x) | S | S | S | S | S | S | **V** | **S** | N | App-local runtime (`ucrtbase`, `msvcp140`, `vcruntime140` + REX). **Validated on Windows 2000** by Firefox 115 ESR, which is built with exactly this runtime. Older systems: import-complete through REXSHIM (API sets → KERNEL32, Vista thread pool, batch 9–11). |
| DirectX 9.0c / June 2010 | – | – | – | N | N | N | N | N | N | `dx9` / `dxjun2010` packs. |
| DirectX 10 / 11+ | – | – | – | – | – | – | – | – | – | WDDM driver model (Vista+). A driver-model wall, not an API gap. |

## Where REX's value lies, per OS

- **NT 3.1 / 3.5x** — one universal REX binary set that loads there (Watcom,
  subsystem 3.10, nothing imported the OS lacks), Program Manager install UX
  (group with app + Uninstall item, 16-colour icons, File Manager associations),
  WINSIMD pack, FLASHWIN players. **Validated on a real NT 3.1 image**
  (`docs/img/nt31-rex.png`): REXSETUP installs and creates the Program Manager
  group via DDE to PROGMAN, and the REX GUI runs. (NT 3.1 has no Add/Remove
  Programs — the uninstall is the group's Uninstall item, as designed.)
- **Windows 95 / 98 / ME** — REXUNI (the *W layer), REXSHIM for the NT-only
  kernel/advapi calls, REXCORE version reporting for programs that refuse 9x,
  runtime packs; validated with Flash 32 (install + WINSIMD 1.4 VxD live + SWF
  playback) and 7-Zip 24.09 on real 95 RTM.
- **NT 4.0** — the NT side of the same layers (no test image here; NT 4.0 sits
  between NT 3.51 and 2000 in every export table REX relies on).
- **Windows 2000** — the whole XP-era API surface (REXSHIM batches 4–6, classic
  UxTheme): Firefox 52 ESR, current Java 8, Python 3.4, VC++ 2019+ programs.
- **XP / XP x64** — Vista/7 calls of current runtimes (thread pool, `K32*`,
  CNG): current Java 8 and programs built with the latest VC++ toolsets.
