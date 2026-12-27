# RetroExtender tools

**by the Retro Driver Consortium (initial development: ages2001)** — everything under `tools/` and `src/test/`, all host-side
Python 3 (pefile, Pillow) except the in-guest driver.

## tiercheck.py — will it load there?

```sh
python3 tools/tiercheck.py [--local DIR ...] FILE.EXE FILE.DLL ...
```

Checks every import of a PE file against the **real export tables** of the
system DLLs of NT 3.1, Windows 95 RTM, Windows 98 FE and Windows 2000
(`tools/osexp/<os>.gz`: every PE32 `.DLL`/`.DRV` in the system folder of the
test disk images, names and ordinals). Reports per OS: missing DLLs, missing
functions, missing ordinals, unresolved **forwarders** of shipped DLLs
(`api-ms-win-*.dll` -> kernel32), and an EXE subsystem version the loader
would refuse. Names are read from the import name table, as the loader reads
them. DLLs next to the file (or in `--local` dirs) count as present.

This is what found that the "NT 3.1" builds of an earlier REX did not load on
NT 3.1 at all, and that a REX patch left a fully-stolen `api-ms-win-*`
descriptor asking for a placeholder that DLL does not export.

`tools/verify_build.py` runs it over every shipped binary: all of `bin/x86`
must load on all four systems (REXPROP is Explorer-only, REXUNI 9x-only).

## checkconv.py — calling conventions

```sh
python3 tools/checkconv.py        # after build/build.sh
```

Compares every REXSHIM export with the system's function of the same name:
stdcall with the same argument bytes (`__imp__Name@N` in the MinGW-w64 import
libraries) or cdecl.  Both the MinGW x86 objects and the Open Watcom ones are
read.  An export that pops more or fewer bytes than its callers pushed moves
their stack pointer, and the damage shows up much later as impossible data.
Exit status 1 on a mismatch.

## mkpkg.py / mkflash.py / mkappico.py — packages

```sh
python3 tools/mkpkg.py packages/FF52 <firefox core dir> out/FF52 firefox.exe FF52
python3 tools/mkflash.py <FLASHWIN> <WINSIMD> out/
python3 tools/mkappico.py APP.EXE OUTDIR BASE
```

`mkpkg.py` copies an application payload unchanged, adds the recipe
(`packages/<id>/REXPKG.INI`, `PACKS.INI`, extra files) and the universal REX
runtime, and derives the icons. `mkappico.py` extracts the application's own
icon and writes `BASE.ICO`, the red-X uninstall icon `BASEU.ICO`, and the
16-colour `BASE16.ICO` / `BASEU16.ICO` that Program Manager needs.
Patching never happens here: REXSETUP patches on the target, against what
that machine really has.

`tools/pcapsum.py CAPTURE.pcap` summarises a capture of a guest's network
card (QEMU `filter-dump`) per TCP connection - repeated SYNs, missing
SYN-ACKs, connections the guest never sent data on, retransmissions - for
network problems that show up in a program only as time-outs.

`tools/mkdwrite.sh` builds `runtime/dwrite/{x86,x64}/REXDW.DLL` (DirectWrite:
Wine's dwrite + FreeType) from source and `mkpkg.py --dwrite runtime/dwrite`
puts it into a package - see `docs/DIRECTWRITE.md`.

`tools/mknet.sh` builds `runtime/net/x86/REXNET.DLL` (WinINet, WinHTTP,
URLMON, SChannel, CRYPT32, WINTRUST, BCRYPT and the CryptoAPI: Wine's modules
on mbed TLS, with Mozilla's root certificates) from source and
`mkpkg.py --net runtime/net` puts it into a package - see `docs/NETWORK.md`.
`tools/mknetshim.py` writes REXSHIM's doors to it (`src/shim/shimapi180.c`).
`tools/netsrc.py` fetches mbed TLS, `tools/mkroots.py` packs the certificates.

`mkpkg.py --fonts runtime/fonts` adds the font pack as `REXFONTS/` (see
`docs/RUNTIME-PACKS.md`); `tools/ttcsplit.py COLLECTION.ttc INDEX OUT.ttf`
writes one font of a TrueType collection as a plain `.ttf` (NT 3.1 and
Windows 95 load no collections) - `fetchpacks.sh` uses it for WenQuanYi
Zen Hei.

## vmtest.py + REXTDRV.EXE — real-OS validation

```sh
./build/build.sh test                         # builds build/obj/test/REXTDRV.exe
python3 tools/vmtest.py --image DISK.vhd --pkg out/FLASH32 --work /tmp/run \
    --os w9x --swf REXTEST.SWF --set InstDir=C:\FLASH32 --set AppId=FLASH32 \
    --set Run=FP32.EXE --set Args=C:\REXT\REXTEST.SWF
```

The image is converted to a raw **copy**; the original is never touched.
`C:\REXT\` receives the package, `REXTDRV.EXE` and its `REXTEST.INI`. The
driver starts from `WIN.INI run=` (9x), the All Users Startup folder
(2000/XP/NT 4) or QMP keystrokes (`--keys`, NT 3.x). Boot 1: silent
`REXSETUP`, then checks (files, `UNINST.LOG`, shortcut, Add/Remove, file
association, WINSIMD registration) and an optional restart; boot 2: WINSIMD
live status, then the application is started (`Env=`, `Wait=` supported, or
run it under a debugger such as FLASHWIN's `DBGRUN.EXE`). Results land in
`C:\REXT\RESULT.TXT`, printed by `vmtest.py`, with screenshots every 15 s.

## simrex.py — what remains missing after REX

```sh
python3 tools/simrex.py <payload dir> nt31|nt35|nt351|w95|w98|w2k [local dirs]
```

Like `tiercheck`, but it models REX's whole patch: it treats the REXUNI *W
names, the REXSHIM APIs, the whole-DLL redirects (uxtheme/dwmapi/bcrypt/…,
`ws2_32`→`WSOCK32`) and the `api-ms-win-core-*`→KERNEL32 rename as satisfied,
then reports only what is still unresolved. This is how "import-complete" in
the matrix and `EXAMPLE-FF115.md` is measured against the real export tables
(now including NT 3.5 and NT 3.51, `tools/osexp/nt35.gz` / `nt351.gz`).

## mkstubs.py — generated "not available" exports

```sh
python3 tools/mkstubs.py --scan <payload dir>   # add its absent-DLL imports to stubs.json
python3 tools/mkstubs.py                         # regenerate src/shim/shimgen.c + exports
```

When a whole DLL is absent on a target (shlwapi, crypt32, wininet, usp10,
ole32, … on NT 3.x / 95), REX repoints its importers at REXSHIM, so REXSHIM
must export every name imported from it. The functions with real work are
written by hand (shimapi9–11); `mkstubs.py` emits the rest as stubs that pop
exactly the caller's arguments (`__stdcall` sizes from the mingw-w64 import
libraries) and return the documented "not available" result of their family,
so callers take the fallback path they already have.

## mkswf.py — Flash validation movie

Builds `REXTEST.SWF`: a shape, a device-font text field and ActionScript that
prints the player's `$version` and `6 x 7`. Seeing the text proves loading,
rendering and bytecode execution.

## mkords.py — ordinals of DLLs the host lacks

```sh
python3 tools/mkords.py          # -> include/rexords.h, tools/ords.json
```

Reads the real export tables (`oleaut32`, `oledlg`, `shlwapi`, `olepro32` of
Windows 2000 / 98 / 95 / NT 3.51 / NT 3.5) and writes the ordinal -> name
table `rexpe` uses when it repoints such a DLL at REXSHIM: an import by
ordinal becomes an import by name. Delphi and C++Builder programs import
OLEAUT32 this way.

## mkuitab.py — glyph metrics of the frame controls

```sh
python3 tools/mkuitab.py UIREAL.BMP > src/shim/shimui20.h
```

`UIREAL.BMP` is what `UITEST.EXE` saves on a host that has
`DrawFrameControl` (NT 4.0). The script describes each glyph as a simple
figure and prints its numbers per control size.

## vmctl.py, stdrelay.py — a running guest

```sh
python3 tools/vmctl.py QMP.SOCK keys "<alt-f>r" [SECONDS OUT.png]
python3 tools/vmctl.py QMP.SOCK click X Y W H [double|right] [SECONDS OUT.png]
python3 tools/vmctl.py QMP.SOCK media floppy0 DISK.IMG
```

Keys, pointer clicks (the guest needs `-device usb-tablet`) and screen dumps
over QMP. `stdrelay.py HOST PORT` copies stdin / stdout to a TCP connection;
`vmtest.py --net-proxy` uses it as QEMU's `guestfwd=...-cmd:` so every guest
connection to the build machine's proxy gets a stream of its own (the guest
network stays `restrict=on`). `vmtest.py --gdb PORT` opens QEMU's gdb stub.
`media` puts another raw image into a removable drive of the running guest -
the way to hand NT 3.1 Setup a "disk from the manufacturer" or a probe
without touching a mounted hard disk image.

## ntdetisa.py — the ISA bus first, for NT 3.1 Setup

```sh
python3 tools/ntdetisa.py NTDETECT.COM OUT.COM
```

For the loader pair that boots NT 3.1 with more than 64 MB (the USB-patched
Windows Server 2003 SP2 `NTLDR` + `NTDETECT.COM` of ages2001's NTCPU / NTPAE
patcher). That detector lists the buses as "PCI BIOS", "PCI", "APM", "ISA",
"ACPI BIOS"; NT 3.1 Setup reads only entry 0 (`SETUPDLL!GetMyBusType`,
decompiled with REA / Ghidra) and then accepts no network INF at all. The
tool relinks two code sequences in place so the ISA adapter comes first; no
entry is lost. It accepts exactly one input (SHA-256 check) and never writes
over it. Details and test results: `docs/NT31-NOTES.md`.

## stub9x.py — imports that still reach a Windows 9x stub

```sh
python3 tools/stub9x.py SYSTEM_DIR PAYLOAD...
```

Lists the imports of the payload's images that land on one of the
"not implemented" stubs KERNEL32, USER32, GDI32 and ADVAPI32 of Windows 95 /
98 / ME export (`33 C0 B1 nn E9`), i.e. what is still to be written for a
program on the DOS-based systems.

## Guest probes (build/build.sh test)

| Program | What it writes | Use |
|---|---|---|
| `UITEST.EXE` | `UITEST.TXT`, `UIREAL.BMP`, `UIEMUL.BMP` | `DrawEdge` / `DrawFrameControl`: host vs. REXSHIM, pixel by pixel |
| `TXTEST.EXE` | `TXTEST.TXT`, `TXDIFF.BMP` | `DrawText` formats: host vs. REXSHIM (pixels, return value, rectangle, string) |
| `LVTEST.EXE` | `LVTEST.TXT` | list view labels through `LVN_GETDISPINFO`, `WM_NOTIFYFORMAT`, a `DrawText` flag probe |
| `SPITEST.EXE [s]` | `SPITEST.TXT` / `SPISHIM.TXT` | which `SystemParametersInfo` queries answer, from the host or (`s`) through REXSHIM |
| `DIBBENCH.EXE`, `VISTEST.EXE` | text files | GDI blit timing and rows, visible region of a hidden window |
| `DLGTEST.EXE [s] [show] [p]` | `DLGTEST.TXT` / `DLGSHIM.TXT` | classic and extended dialog / menu templates, property sheets, resource lookup |
| `NETTEST.EXE HOST PORT [URL]` | `NETTEST.TXT` | Winsock 1.1: own address, one HTTP request (through a proxy) |
| `VERTEST.EXE` | `VERTEST.TXT` | every version query a program can make - checks a compatibility mode |
| `WINLIST.EXE [CLASS]` | `WINLIST.TXT` | every top-level window: owner, visible / enabled / minimised, styles, rectangle, class, title (and children of matching classes) |
| `FONTTEST.EXE [FACE] [FILE.TTF [FACE-IN-FILE]]` | `FONTTEST.TXT` | `GetFontData` for the whole file, `ttcf`, `head` and a missing table; one font added from two files; whether `MultiByteToWideChar` knows UTF-8 |
| `FSTEST.EXE [DIR]` | `FSTEST.TXT` | the file calls a database library makes (size queries of `GetFullPathName`, `CreateFile` share bits, byte-range locks at 0x40000000, truncation, mappings), ANSI and Unicode, each with result and error |
| `SELTEST.EXE` | `SELTEST.TXT` | `select` with 1 ... 512 sockets in a set, and a readable socket at growing positions of the set |
| `HITEST.EXE OUT [REXSHIM.DLL]` | the file named | handle inheritance the way Chromium's launcher uses it: `SetHandleInformation` on one of two sections, a child process with both handle values, what the child could map |
| `TLTEST.EXE OUT [REXSHIM.DLL]` | the file named | process / thread / module lists: the raw `NtQuerySystemInformation` class 5 records of this process and a child (Windows NT), then Toolhelp and PSAPI from the system or from the REXSHIM.DLL given |
| `CPTEST.EXE OUT` | the file named | what the system's `CreateProcessW` accepts: quoted / plain / explicit program name, every newer creation flag and STARTUPINFO flag, each with the child's exit code or the error |
| `CRTEST.EXE OUT` | the file named | CryptoAPI hashes: MD5, SHA-1 and SHA-256 of "abc" against the known values, CryptDuplicateHash, an unknown algorithm, CryptGenRandom |
| `PITEST.EXE OUT [DLL]` | the file named | local named pipes the way multi-process programs use them: overlapped byte pipe on a completion port, a write larger than the buffer, CancelIo, closed and disconnected clients, message pipe with Transact / CallNamedPipe, a child that inherits one end and gets another by DuplicateHandle, the child's death; no times or handle values, so files from two systems compare line by line |
| `CLTEST.EXE OUT [DLL ...]` | the file named | CommandLineToArgvW from SHELL32 and each DLL named (every argument's address checked against the returned block), GetCommandLineW |
| `RUNWAIT.EXE OUT PROGRAM [ARGS ...]` | the file named | starts the program, waits for it and writes its exit code and run time (in milliseconds) |
| `LCTEST.EXE OUT [DLL ...]` | the file named | GetLocaleInfoW for a set of LCTYPEs (ISO names, LOCALE_SNAME, LOCALE_RETURN_NUMBER ...) on several LCIDs, and the UI language functions, from KERNEL32 and each DLL named |
| `TDTEST.EXE OUT DLL [SECONDS]` | the file named | a task dialog from the DLL named (COMCTL32 or REXSHIM) with every element; its callback timer clicks the first button after the seconds given (default 15); notifications, results and the HRESULT |
| `FPTEST.EXE OUT [DLL ...]` | the file named | GetFullPathNameW, GetLongPathNameW, GetShortPathNameW, GetTempPathW, GetCurrentDirectoryW, GetModuleFileNameW, GetSystemDirectoryW, GetWindowsDirectoryW, SearchPathW from KERNEL32 and each DLL named, with buffers of several sizes followed by guard characters ("OVERRUN" when a function writes past its size) |
| `SDTEST.EXE OUT DLL` | the file named | SID strings and SDDL security descriptor strings converted with the DLL named (ADVAPI32 or REXSHIM) and back; each result also as bytes |
| `RDTEST.EXE OUT DIR [DLL]` | the file named | ReadDirectoryChangesW (KERNEL32 or the DLL named) on an empty directory, overlapped with an event, while the probe creates, writes, renames and deletes a file and makes and removes a subdirectory; every record and byte count, then CancelIo |
| `IPTEST.EXE OUT [DLL]` | the file named | the IP Helper answers (GetAdaptersAddresses with prefixes and gateways, GetAdaptersInfo, GetNetworkParams, GetIpAddrTable, GetBestInterface, GetBestRoute2, LUID names), GetComputerNameExW for every type, an NS_NLA lookup (WSAEFAULT sizing, records), NotifyAddrChange and CancelIPChangeNotify, from the DLL named or the system, and the registry values REXSHIM reads them from |
| `AUTEST.EXE OUT [DLL] [SECONDS]` | the file named | Core Audio through CoCreateInstance of the DLL named (REXSHIM) or OLE32: the render and capture endpoints with ids and names; on the default ones the mix format, the device period, an event-driven shared stream (a 440 Hz tone for the seconds given, default 2; then capture) with the events, padding and clock position every half second |
| `DWTEST.EXE [OUT [TEXT [FAMILY [DLL]]]]` | the file named | DirectWrite: load, factory, system font families, glyph indices and metrics of TEXT, the rasterised coverage as character art (see `docs/DIRECTWRITE.md`) |
| `BFTEST.EXE [OUT]` | the file named | pictures with colour masks (`BI_BITFIELDS`): `SetDIBits`, `SetDIBitsToDevice`, `StretchDIBits`, `CreateDIBitmap`, `GetDIBits` and DIB sections of nine formats, each pixel compared; alone: what the system does (NT 3.1: 10 of 49), through REXLDR: with REXSHIM (157 of 157) |
| `NSPTEST.EXE [OUT]` | the file named | the shell's namespace through `IShellFolder`: the desktop, My Computer, drives and a folder - enumeration, names, attributes, icons, details, streams, comparison |
| `V6TEST.EXE OUT` | the file named | IPv6 sockets on one computer: dual-stack and IPv6-only listeners, datagrams, `AcceptEx` / `ConnectEx`, addresses as text, the errors without a network |

## Java tests (src/test/java)

Compiled for the oldest Java that knows what they use; every one is also run
under Wine for comparison (`docs/EXAMPLE-JAVA.md` has the results).

| Class | Level | What it does |
|---|---|---|
| `JCON1 [OUT [PART]]` | 1.1 | 38 checks of a console program: files with long names, times, text and character sets, threads, processes, sockets, datagrams, reflection, garbage collection |
| `JCON2 [OUT]` | 1.4 | 20 checks: channels and mapped files, regular expressions, preferences, sound, images, XML, cryptography |
| `JCON3 [OUT [PART]]` | 7 | 17 checks: concurrency, `java.nio.file` with attributes, watched folders, asynchronous channels, processes with redirected files |
| `JWIN1` | 1.1 | AWT: menus, every control, a canvas, file dialogs, clipboard, printing, a modal dialog, the list of fonts |
| `JWIN2 [LOOK [TAB]]` | 1.2 | Swing in the look named (`metal`, `windows`, `motif`, `nimbus`): controls, table and tree, text, Java 2D picture, file and colour chooser, message boxes |

Run them on NT 4.0 or Windows 95 to check REXSHIM against the real thing, on
NT 3.x to see what the system does with calls it does not know.

`REX_TRACE=<file>` in a program's environment makes REXCORE and REXSHIM
append a line for events worth knowing on a guest: libraries that failed to
load, dialogs, memory fonts added or refused (with the reason).
