# Example: Firefox 115 ESR on Windows 2000 / XP

**by the Retro Driver Consortium (initial development: ages2001)**

Firefox 115 ESR is the newest Firefox that can still draw text without
DirectWrite: its GDI font back-end (`gfxGDIFontList`) was removed in the
releases after it. DirectWrite does not exist before Windows Vista SP2, so
115 ESR is the newest non-Electron Firefox that can run on Windows XP and
2000 at all. Mozilla built it for Windows 7; this page records what REX does
to run it on the older systems and what was measured.

## What Firefox 115 asks of the system

Measured with `tools/tiercheck.py` against the real Windows 2000 export
tables (every EXE/DLL of the `core` folder):

| Gap | Size | REX answer |
|---|---|---|
| `api-ms-win-core-*` API sets (UCRT, VC++ 14.3x) | 19 contracts, 112 imports | renamed to `KERNEL32.DLL` (wildcard rename), the 6 names 2000's kernel32 lacks to REXSHIM |
| Vista/7 functions in kernel32, advapi32, ntdll, shell32, crypt32, ws2_32 | ≈ 95 | REXSHIM batches 6, 9, 9b |
| DLLs that do not exist: bcrypt, ktmw32, propsys, avrt, d3d11, dxgi, WinRT API sets (+ uxtheme on 2000, dwmapi on XP) | 9–11 | whole-DLL rename to REXSHIM, for **static and delay-load** imports |
| Functions resolved at run time (`GetProcAddress`) | open-ended | REXCORE answers what the host lacks from REXSHIM (keyed events for Rust's `std`, `GetSystemTimePreciseAsFileTime`, ...) |
| Implicit TLS in `xul.dll`, `nssckbi.dll`, `osclientcerts.dll`, `ipcclientcerts.dll` | 4 DLLs | **TLS preload**: REX adds a static import of each to `firefox.exe` / `plugin-container.exe` |
| Integrity labels (`LABEL_SECURITY_INFORMATION`) | 1 call site at start-up | REXCORE fails a label-only request as an unsupported class instead of returning a SACL-less descriptor |
| `STARTUPINFOEX` / process attribute lists | launcher, child processes | REXSHIM keeps the list, REXCORE's `CreateProcessW` reduces it to `STARTUPINFO` |

After REX's patch the same check reports **nothing missing on Windows 2000**
except `d3d9.dll` for ANGLE/WebGL (the DirectX 9 runtime pack provides it;
WebGL is off by default in the package).

### The TLS problem

`xul.dll` uses compiler-generated thread-local storage (`thread_local`,
Rust `#[thread_local]`). Windows before Vista allocates implicit TLS only
for the modules present when a process starts; a DLL that arrives later
through `LoadLibrary` gets no TLS slot, and its first TLS access faults.
Firefox loads `xul.dll` with `LoadLibrary` (`firefox.exe`) or as a delay
import (`plugin-container.exe`). REXSETUP's `TlsPreload` / `TlsHosts` keys
make those DLLs static imports of the host EXEs (`rexpe_patch_ex2`), so the
loader sets their TLS up with the process and the later `LoadLibrary` just
finds the module loaded.

### The package

`packages/FF115/`: `REXPKG.INI` (PatchAll, ForceCore, TlsPreload, `Env=`
for the sandbox and e10s switches), `defaults/pref/REXPREFS.JS` (single
process, software WebRender, no GPU/RDD/socket processes, no D3D),
`distribution/policies.json` (no updater, no telemetry, no default-browser
agent), `PACKS.INI` (WINSIMD 1.4 for the systems that do not save XMM
state). Build it with

```sh
python3 tools/mkpkg.py packages/FF115 <firefox-115esr core dir> out/FF115 \
    firefox.exe FF115 --winsimd <WINSIMD 1.4 release>
```

## Validation log

See the compatibility matrix for the current mark.

- **Windows 2000 (real, QEMU) — PASS.** Installed with REXSETUP, started,
  and rendered the test page: user agent `Mozilla/5.0 (Windows NT 5.0;
  rv:109.0) Gecko/20100101 Firefox/115.0`, ES2020 (`?.`, `??`), BigInt
  (2⁶⁴ = 18446744073709551616), `Array.prototype.at`, `structuredClone`,
  **WebAssembly**, CSS grid and canvas 2D (`docs/img/ff115-win2000.png`).
  Single process (`MOZ_FORCE_DISABLE_E10S=115.45.0`), software WebRender with
  `gfx.webrender.blob-images=false`. This run also exercises the full VC++
  2015–2022 runtime (UCRT + `msvcp140` 14.3x) on Windows 2000.
  - Fixes this required in REX: the integrity-label security call
    (`GetKernelObjectSecurity` with `LABEL_SECURITY_INFORMATION`) now fails as
    an unsupported class instead of returning a SACL-less descriptor;
    `GetProcessId` returned the parent PID (broke Firefox's own IPC assertion);
    WebRender blob replay was disabled.

- **Windows NT 3.1 (real, QEMU, 1 GB RAM, WINVBE display driver, NTFS
  volume for the long file names) - PASS, Firefox 115.45.0 ESR on the real
  internet.** The guest's only way out is the test host's HTTPS proxy (QEMU
  user network, `restrict=on`), whose root certificate is installed through
  `policies.json` for the test. Pages are loaded one after the other by a
  small AutoConfig probe (no keyboard input), each screenshot taken after
  the page had 110-170 s:
  - example.org (Latin, Arabic with shaping, Chinese, French, Russian),
    developer.mozilla.org (web fonts, SVG text and animation - the page that
    ended Firefox before REXDW.DLL), stackoverflow.com/questions (complete:
    sign-in card, cookie banner, no "external JavaScript" notice),
    html5test.co (**541 of 588**, "Firefox 115.0 on Windows NT 3.1"),
    css3test.com (54 %: 2985 of 6419 tests), badssl.com and
    expired.badssl.com (the certificate warning page), a public Google Docs
    document (shown, with Google's own "browser version is no longer
    supported" bar for Firefox 115), commons.wikimedia.org (video page),
    openstreetmap.org (map tiles, icon fonts), wikipedia.org, youtube.com
    (home page), web.whatsapp.com (log-in page and the storage permission
    panel).
  - A local page with `<video autoplay muted>` plays a 960x540 WebM from
    MDN's example server (`readyState=4`, time advancing);
    `canPlayType`: VP8, VP9, AV1, Ogg "probably", H.264 "" (see below).
  - A local page creates three IndexedDB databases (200 records each,
    read back, a second transaction after 4 s) and uses localStorage:
    all steps succeed; `navigator.storage.estimate()` answers.
  - `DWTEST.EXE` against the installed `REXDW.DLL`: 9 system font families
    from the `.FOT` registrations and REXFONTS, a custom collection with
    Firefox's `fonts\TwemojiMozilla.ttf`, rasterised text. `HITEST.EXE`:
    `SetHandleInformation` changes the inherit flag (read back through
    `NtQueryObject`) under the same handle value.
  - What REX had to provide for this, beyond the Windows 2000 work: see
    CHANGELOG (world transforms, layered windows, `FillRect` with system
    colours, I/O completion ports on files, memory fonts, the locale table,
    `SetHandleInformation`, `NtQuerySection`, REXDW.DLL, ...).

- **Windows 95 RTM (4.00.950, real, QEMU, 384 MB, WINVBE) - PASS with
  local pages.** Installed with REXSETUP, started from the Desktop
  shortcut's command; the font test page shows Latin, bold / italic faces,
  Thai, Devanagari, Hebrew, Georgian, Turkish, colour emoji (Twemoji, by
  name and by fallback) and SVG text; the storage probe (SQLite in WAL
  mode, Places database) passes; no fault in 19+ minutes. `DWTEST.EXE` and
  `HITEST.EXE` pass (a child process maps the section whose handle was
  flagged inheritable and cannot use the one that was not). The test image
  has no network card set up yet, so no internet pages on Windows 95 so far.

- **Windows 7 mode and the font list (NT 3.1 and Windows 95, measured).**
  Firefox loads DirectWrite wherever it finds it, but builds its font list
  from it only when the reported Windows version is 6.1.7600 or later
  (`gfxWindowsPlatform::CreatePlatformFontList`: `IsNotWin7PreRTM() &&
  DWriteEnabled()`); otherwise it uses its GDI font list. With the real
  version (3.10, 4.0) that is what it did: `about:support` data said
  "DWriteEnabled=true" while the font list held GDI's raster fonts (System,
  Terminal, MS Sans Serif), and a REXDW call trace showed Firefox asking for
  glyphs only for SVG text. The GDI of those systems cannot serve today's
  fonts: on NT 3.1 every character beyond U+FFFF came out as the emoji
  font's `.notdef` box (no character map from GDI, so Gecko's GDI-only
  look-up was used), on Windows 95 the character map of DejaVu Sans read as
  empty and CJK glyphs had no width. The package therefore sets
  `CompatMode=WIN7`: Firefox 115 is a Windows 7 program. In that mode, on
  both systems, the font test page shows colour emoji (by name and by
  fallback, the flag ligature, U+2764 with its variation selector), CJK at
  three sizes, Japanese, Korean, Thai, Devanagari, Hebrew, Georgian,
  Turkish, bold / italic faces, SVG text - anti-aliased
  (`docs/img/ff115-nt31-fonts.png`, `docs/img/ff115-win95-fonts.png`); the
  font list is Arial, Courier New, DejaVu Sans, DejaVu Sans Mono, FreeSerif,
  Symbol, Times New Roman, Twemoji Mozilla, WenQuanYi Zen Hei, Wingdings.
  REXDW itself asks REXCORE for the real Windows version (`RexHostVersion`),
  since which fonts exist depends on the host, not on the mode.

- **Known gaps on these systems** (none hidden behind a success):
  - **H.264 / AAC**: Firefox for Windows decodes them with Media
    Foundation, which no target has. `canPlayType("video/mp4; codecs=avc1")`
    is "", sites that offer only MP4 show Firefox's "install the Media
    Feature Pack" bar. Open: a Media Foundation subset with a software
    decoder.
  - **WebGL**: off (`webgl.disabled`); ANGLE needs Direct3D 9Ex or 11.
  - **One process**: no content processes, hence no service workers and no
    cross-origin isolation (`SharedArrayBuffer`).
  - **Variable fonts** are shown in their default instance (Wine's dwrite
    has no font variations; Firefox on a real Windows 7 has none either).
  - Emulation speed: under QEMU's software CPU, heavy pages (css3test,
    Google Docs) bring up Firefox's "Unresponsive script" box.
- **Could not be measured in the test environment** (a property of the
  proxy the test host must use, not of REX):
  - TLS client tests (howsmyssl.com, SSL Labs): the proxy terminates TLS,
    so they describe the proxy. SSL Labs' client test also needs port 8443.
  - WhatsApp Web's QR code: its chat socket is `wss://web.whatsapp.com:5222`
    first; the proxy refuses ports other than 443 (the same from the test
    host itself). The page stays at the spinner.
  - Plain `http://` pages (the proxy answers 405): Acid3 from its home
    address; the web-platform-tests mirror over HTTPS is used instead.
  - YouTube watch pages: Google answered this test address with a CAPTCHA,
    which is not solved here.

- **NT 3.5 / 3.51, Windows 98 FE - import-complete**, not run yet.
