# Windows NT 3.1: what REX does differently there

**by the Retro Driver Consortium (initial development: ages2001)**

Windows NT 3.1 (build 511, 1993) is the oldest system RetroExtender targets.
It runs current programs only after REX has dealt with a handful of loader
and file-system properties that no later Windows shares. Each of them was
found on a real NT 3.1 installation (QEMU), with the tools in `tools/`.

## Hardware: memory and SSE2

| Need | How |
|------|-----|
| **512 MB and more RAM** | The UNINTLDR boot loader (ages2001's patched Windows Server 2003 SP2 `NTLDR` 5.2.3790.3959 + its `NTDETECT.COM`) boots NT 3.1 with 1 GB in the test VM. NT 3.1's own `NTLDR` stays on the original disk. |
| **SSE / SSE2 state** | NT 3.1 does not set CR4.OSFXSR, so SSE code faults. The **WINSIMD 1.4** runtime pack (`PACKS.INI`, `MinTier=NT31`) installs the WINSIMD driver. Validated in the Firefox run: after the restart REXTDRV reports `WSSVC yes` and `GuardFlags=0x3 (XMM guard ACTIVE)`. |
| **Kernel memory for programs of many processes** | All processes of a user share one quota: with 512 MB of RAM 16 MB of paged and 7 MB of nonpaged pool. Chrome 159 with ten processes and 180 threads needs 4.6 and 6.3 MB beside the 1.6 and 2.7 MB of the system; past the limit calls fail with `STATUS_QUOTA_EXCEEDED` (*"The application failed to initialize properly (0xc0000044)"*). The values `PagedPoolQuota` and `NonPagedPoolQuota` (MB, 0: the system's choice) under `HKLM\SYSTEM\CurrentControlSet\Control\Session Manager\Memory Management` raise it from the next start on; 64 and 32 were taken over as they are |
| **More than 2 GB on one FAT volume** | FAT16 with clusters of 64 KB, at most 4095 MB. NT 3.1 starts from such a volume, CHKDSK finds nothing to complain about and copies compare equal (measured, build 528, 4090 MB). The setup of Office 2007 wants 1573 MB free on it; service packs and current programs unpack as much again. Each small file takes 64 KB. |

## Networking

NT 3.1 Setup decides which network INF files apply from one string, the
"bus type": `SETUPDLL!GetMyBusType` returns the `Identifier` of
`HARDWARE\DESCRIPTION\System\MultifunctionAdapter\0` and every INF's
`[PlatformsSupported]` must list it (`ISA`, `EISA`, `MCA`, ...). The
hardware tree is built at boot by `NTDETECT.COM`:

| Detector | Entry 0 | Network Setup |
|----------|---------|---------------|
| NT 3.1's own | `ISA` | works (64 MB limit of its `NTLDR`) |
| Server 2003 SP2 (big-RAM loader pair) | `PCI BIOS` | in-box adapter list empty; a vendor disk ends in *"Setup cannot find OEMSETUP.INF or OEMSETNT.INF"* - the message of the second, missing file name, shown although the first file was found and rejected |
| the same after `tools/ntdetisa.py` | `ISA` | works, with 1 GB |

`ntdetisa.py` relinks the ISA adapter to the head of the list inside the
detector (two in-place code changes at file offsets 0x16CE and 0x1EAA); the
result is `ISA, ACPI BIOS, PCI BIOS, PCI, APM`. NT 3.51 and later read the
whole list (`STF_BUSTYPELIST`). Booted with the patched file in QEMU:
NT 3.1, NT 4.0, XP SP3.

The test guest uses the RLTKLANT driver (github.com/ages2001/RLTKLANT,
`bin/NT31`; its `OEMSETUP.INF` must have CR LF line ends) and the TCP/IP of
the NT 3.1 distribution: *Control Panel - Network - Add Adapter - <Other>*,
then *Add Software - TCP/IP Protocol*, static address. `NETTEST.EXE` checks
the path to a proxy; Firefox gets the proxy and its CA through
`user.js` and `distribution\policies.json`.

## Long file names: FATWIN, NTFS, and `PAYLOAD.RXA`

NT 3.1's FAT keeps only 8.3 names. VFAT long names arrived with NT 3.5 and
Windows 95. Its **NTFS** (version 1.1) and HPFS keep long names. Programs
such as Firefox open files by their long names (`mozavcodec.dll`,
`dependentlibs.list`, `application.ini`, ...). REX handles this in four parts:

* **`LongNames=1`** in `REXPKG.INI`. REXSETUP installs to a drive that
  keeps long names. When the Windows drive is FAT it picks the first such
  fixed drive; when there is none it stops with a plain message ("install to
  an NTFS or HPFS drive, e.g. one formatted with `FORMAT d: /FS:NTFS`").
* **`PAYLOAD.RXA`** (`tools/mkrxa.py`, `mkpkg.py --rxa`). The payload
  travels as a single 8.3-named archive, so the package itself can sit on
  FAT or ISO 9660 media. REXSETUP unpacks it with the real names. The
  format is simple: stored entries, each with a kind, a name and a size.
* **Per-user data**. NT 3.1 has no `SHGetFolderPath`. REXSHIM answers the
  special-folder calls from `%REX_DATADIR%` (8.3 sub-folders `APPDATA`,
  `LOCALAPP`, `MYDOCS`, ...). For long-name programs REXSETUP points that
  variable, and `TEMP`/`TMP`, at `<install drive>\REXDATA`, so profiles and
  caches land on the NTFS drive too.
* **FATWIN** (`runtime/fatwin`, Retro Driver Consortium, GPL-2.0; formerly
  FATNT) is a FAT12/16/32 driver with long names. On NT 3.1, and on no other
  system, REXSETUP asks whether to install it when neither it nor FATNT is
  there. NT 3.1's loader takes the boot volume's driver by the file name
  `Fastfat.sys`, so FATINST puts FATWIN in its place (the original becomes
  `Fastfat.sav`) and Setup looks *inside* the file for the names of the two
  drivers. It works after a restart. An installed FATNT is left alone.
  `REXSETUP /S` does not install it; `REXSETUP /S /FATWIN` does.
* **Without either**, REXCORE keeps the long names of programs it runs in a
  list per folder (`_REXLFN.TXT`); the files themselves have 8.3 names. Such a
  folder still works after FATWIN was installed.
* In the test, NT 3.1 formatted the target itself: `format e: /fs:ntfs`.

## The image loader

| NT 3.1 behaviour | What REX does (automatically when the host is NT 3.1) |
|---|---|
| **Binds imports by `FirstThunk`**, the IAT itself. `OriginalFirstThunk` is ignored, so REX's usual slot sharing (one IAT slot listed by two descriptors) would resolve a stolen name against the original DLL. That showed up as *"CertCloseStore could not be located in KERNEL32.DLL"*. | **IAT relocation** (`rexpe_set_iatrel`, profile key `IatRelocate=auto/1/0`). The original descriptors stay; a stolen entry's name is replaced by its descriptor's keeper in both the name table and the on-disk IAT. The stolen functions get one null-terminated descriptor per shim DLL in `.rex`. A small position-independent stub, run as the image's entry point and before its first TLS callback, copies the bound addresses into the original IAT slots. |
| **Binds only the first descriptor of a DLL name.** Seen with `REXPROBE`: `vcruntime140.dll` called through an IAT slot still holding a hint/name RVA (`free`, from the second of five API-set descriptors all renamed to `ucrtbase.dll`). | Descriptors that end up with the same name are merged into one new descriptor (slots copied by the stub). A descriptor whose every import went to a shim is dropped. A descriptor renamed to a shim DLL joins that shim's descriptor. |
| **Refuses a DLL without a relocation table whose preferred address is taken** (`STATUS_INVALID_IMAGE_FORMAT`, 0xC000007B, error 193): the loader's relocation routine reports "no table" with the same status as a damaged image. Linkers from Visual C++ 2002 on leave the table out of a DLL of resources only, and its usual address, 0x400000, is the program's own. Later loaders let such a DLL through. | REXLDR gives the DLL an empty relocation table in a `.rex` section (`rexpe_mark`; Windows before 2000), what the linkers of the nineties wrote themselves. Test: `src/test/resdll.c`. |
| The subsystem version is looked at in programs only. A DLL marked 6.1 loads (measured with `MSVCIRT.DLL`; an earlier version of this table said otherwise - the DLL it was seen with had no relocation table). | REXSETUP and REXLDR lower it in both, which does no harm. |
| **A DLL whose load fails stays in the process** with a reference count of 0, and so do the DLLs loaded for it. `GetModuleHandle` finds it, a later load under the same name gets it, and every thread that starts or ends calls its `DllMain` - code that may never have been bound. | REXCORE marks the list of modules before a load and takes out what a failed load left (`ldr_mark` / `ldr_sweep`, `src/core/rexdata.h`). |
| **An exception in a DLL's start code** is caught by the loader: `LoadLibrary` says `ERROR_NOACCESS` (998), and the DLL is unmapped without another call to it. What it had registered stays, the callback for its thread data (`FlsAlloc`, every C run time since Visual C++ 2005) for one. | `rex_FlsAlloc` remembers the module a callback is in and calls it only while that very module is there. With `REX_TRACE` the trace names the exception behind a failed load (REXCORE takes a note at NTDLL's `KiUserExceptionDispatcher`). |
| `LoadLibraryEx` knows only the flag `DONT_RESOLVE_DLL_REFERENCES`. `LOAD_LIBRARY_AS_DATAFILE` is an ordinary load: imports are bound, `DllMain` runs. | REXCORE maps the file itself for such a load and hands out a module the resource functions take (`data_load_w`). |
| An exception nobody handles ends the program with **exit code 128 and no message** when it happens on a thread before the program's own code, or in a program without a debugger entry: it goes to the subsystem process, which just ends it. | Nothing to repair; worth knowing when a program "vanishes": `ExitStatus` 0x80 in the dead process. |
| **`CreateProcess` does not unquote** the first token of `lpCommandLine`. | REXSETUP, REXLDR and REXTDRV pass `lpApplicationName`. Program Manager items quote a path only when it contains a space. |
| **TLS callbacks of a DLL loaded at run time run or do not run by chance.** `LdrpAllocateDataTableEntry` takes the entry from the heap without clearing it and never writes `TlsIndex` for such a DLL; when the block held something else than 0 there, the callbacks are called at the begin and end of every thread. | A prepared DLL shows the loader an empty list, REXCORE calls the real one, once (`rexpe_set_tlscb`). Test: `src/test/tlstest.c`, `tlsdll.c`. |
| **The loader's lock is a kernel object** (`NtWaitForProcessMutant`), and `GetModuleHandle` and `GetProcAddress` wait for it. A program that holds a lock of its own and calls a REXSHIM function that looks something up, while another thread starts or ends and wants that lock, stands still for ever (Chrome's allocator, `DiscardVirtualMemory`). | REXSHIM looks each function up once (`src/shim/shimlook.c`). `src/test/stacks.c` shows what every thread of a running process waits for. |
| **No image over 256 MB** (`SizeOfImage` above 10000000h: `STATUS_INVALID_IMAGE_FORMAT`, `MiVerifyImageHeader`). | A DLL with an address of its own loses its relocation table, when that is what is too much (`pe_slim`; Chrome 159: 259 MB). |
| Export forwarding of the Universal CRT's API-set DLLs | Imports from `api-ms-win-crt-*` are bound directly to an app-local `ucrtbase.dll` (no forwarders involved). |

## Windows, dialogs and menus of later programs

Measured with small probes and in the programs named, all on build 511.

| Windows NT 3.1 | Since Windows 95 / NT 4.0 | What REX does |
|---|---|---|
| The font of a dialog template is made bold, and the dialog units come from it: 7 for "MS Sans Serif" 8 | regular font, 6 | places every control again before `WM_INITDIALOG`, `MapDialogRect` to match (shimapi158.c; Winamp's setup was wider than 640 pixels) |
| A classic template with an extended style above 0x3F is refused (error 87) | unknown bits are ignored | they are left out (shimapi25.c; ImDisk, `WS_EX_APPWINDOW`) |
| A dialog whose menu is a `MENUEX` is not made | made | made without it, the menu set before `WM_INITDIALOG` (shimapi25.c) |
| Check boxes, radio buttons and group boxes ask their parent with `WM_CTLCOLORBTN`, read-only and disabled edit fields with `WM_CTLCOLOREDIT` | `WM_CTLCOLORSTATIC` | the message is changed on its way (shimapi25.c, the thunk of shimapi80.c) |
| An owner-drawn button clears its background with the brush the last button painted on the whole desktop got (one variable in WINSRV.DLL) | asks its parent (`WM_CTLCOLORBTN`) | asks (shimapi85.c; links in NSIS's wizards) |
| `SetWindowLong(GWL_STYLE)` sends nothing | `WM_STYLECHANGING`, `WM_STYLECHANGED` | sends them (shimapi80.c) |
| `CallWindowProc` through an A/W translation handle: the DC in `WM_PAINT`'s wParam arrives as another number | arrives | carried beside the call (shimapi80.c) |
| A drop-down list is as high as the template says; Esc and Enter go to the dialog while it is open | as high as its items; the keys belong to the list | shimapi152.c |
| `InsertMenuItemA/W` do not exist; `ModifyMenu` destroys the submenu of an item even when it is given again; a submenu's handle is the item's ID in `WM_MEASUREITEM` / `WM_DRAWITEM`; the high byte of `GetMenuState` is the number of items for a submenu | | shimapi88.c, 150.c, 154.c |
| Menus higher than the screen run off it | scroll | broken into columns |
| `GetOpenFileName` refuses the 88-byte structure and does not make the folder of a typed path the current one | | Explorer dialogs of REXSHIM's own (shimapi155.c, 156.c) |
| SHELL32 has no icon resources | the pictures of folders and drives by number | REXSHIM's (shimapi142.c) |
| Every icon is 32 x 32 | any size | the image beside the icon (shimapi146.c) |
| `DeleteObject` on a bitmap that is selected answers 1 and deletes it later | answers 0 | shimapi17.c |
| `CreateProcess` with no application name takes no quoted program name from the command line | takes it | REX's own programs always give the name |
| `DeleteCriticalSection` reads through the NULL of a section that was never initialised | lets it pass (Windows 2000) | shimapi240.c; Winamp ended there |
| CONTROL.EXE loads every `*.CPL` of the system folder; it asks with `CPL_NEWINQUIRE` first and takes the ANSI form (244 bytes) only | | applets of later systems get a stand-in (src/cpl/rexcpl.c) |
| `SetWindowPos` and `DeferWindowPos` refuse every flag above `0x3FF`: `SWP_NOSENDCHANGING` (400h) and `SWP_DEFERERASE` (2000h) with error 87, `SWP_ASYNCWINDOWPOS` (4000h) with 1004 - and then do nothing, the window keeps its place and size (`POSTEST`; WINSRV: `test eax, 0FFFFFC00h`). Winamp's skinned main window kept the 275 x 116 pixels it was made with. `SetWindowPlacement` takes its later flag. | `shimapi158.c`: the system is asked once which it refuses; those are left out, `WM_WINDOWPOSCHANGING` is held back at the window procedure, and the window of another thread is moved by a thread of REXSHIM's, in order. |
| An item that becomes owner-drawn loses its text; the item's data takes its place. Since Windows 98 / 2000 it keeps it, and programs that give their menus a skin read it back while they draw. | `shimapi88.c` notes the text before, `GetMenuItemInfo` and `GetMenuString` give it back. |

The display of a plain VM is the VGA's: 640 x 480, 16 colours.  GDI makes
other solid colours from dots, but `SetBkColor` takes the nearest single one;
light greys of today's dialogs are therefore made plain (shimapi158.c).

## The Win32 API of 1993

NT 3.1's kernel32 / user32 differ from later ones in ways a current program
notices at start-up. REXCORE overrides these calls even though the host has
them (they are in REXCORE's always-redirected set):

| NT 3.1 behaviour | What REX does |
|---|---|
| **`QueryPerformanceCounter` goes back** now and then, by up to 15 ms: the timer chip has begun its next period before the tick is counted (453 of 1.25 million calls). Chrome ends a process for it. | `shimapi197.c`: nothing smaller is given out than before (NT 3.x, 4.0). Test: `src/test/qpctest.c`. |
| **`DuplicateHandle` with rights the system does not know** (`PROCESS_QUERY_LIMITED_INFORMATION`, 1000h) succeeds and gives a handle without any rights; `OpenProcess` refuses the same, and today's `PROCESS_ALL_ACCESS`. | The older right that contains the new one is asked for (`shimapi222.c`). Test: `src/test/acctest.c`. |
| **A section without a name does not keep to its access list**: a handle for reading can be made one for writing (all Windows before 8). Chromium's processes try it and end. | Such a section gets a name nobody knows (`shimapi96.c`). Test: `src/test/w8test.c`. |
| `GetProcAddress` does not follow export forwarders. | REXCORE resolves the forwarder itself (up to four hops); a target the host lacks comes from REXSHIM. |
| No `CP_UTF8` in `MultiByteToWideChar` / `WideCharToMultiByte`. Firefox showed an empty "Firefox" message box: XPCOM could not convert its own path. | REXCORE converts UTF-8 itself when the host refuses the code page. |
| `CreateThread(..., lpThreadId = NULL)` writes through the NULL pointer (an access violation inside kernel32). | REXCORE passes a local variable. `STACK_SIZE_PARAM_IS_A_RESERVATION` is dropped before NT 5. |
| `LoadLibraryEx` knows only flags 1, 2 and 8. | `LOAD_LIBRARY_SEARCH_*` are translated (see CHANGELOG 0.3.0). |
| Firefox's DLL blocklist hooks `ntdll!LdrLoadDll`. On NT 3.1 every `LoadLibrary` then failed, first seen as a delay-load failure of `USER32.dll` (exception `c06d007e`). | `Neuter=mozglue.dll:?DllBlocklist_Initialize@@YAXI@Z` with `NeuterMaxTier=NT35` in the FF115 package. |
| No OLE32 at all. Firefox's MTA thread asserts `IsCurrentThreadExplicitMTA()` (`MOZ_RELEASE_ASSERT`, an `int 3` that Dr. Watson reports as "hardcoded breakpoint"). | `ole32.dll` imports go to REXSHIM, which records each thread's `CoInitializeEx` apartment, so `CoGetApartmentType` answers as Windows does. |
| `VirtualAlloc(MEM_COMMIT)` over pages already committed keeps their old protection (and reports success). Firefox's JIT commits code pages `PAGE_EXECUTE_READ`, re-commits them `PAGE_READWRITE` and writes: an access violation. | REXCORE's `VirtualAlloc` sets the requested protection with `VirtualProtect` afterwards (NT 3.x only). |
| No message-only windows (`HWND_MESSAGE` parent, Windows 2000+; also missing on NT 4.0 and 9x). Firefox's `nsAppShell::Init` failed, `MOZ_RELEASE_ASSERT(NS_SUCCEEDED(rv))`. | REXCORE's `CreateWindowExA/W` create a hidden, unowned tool window instead. |
| `EnumDisplayDevicesW` exists, with an older callback-based signature: Firefox's call made user32 call a NULL function pointer. | Treated as absent on NT 3.x: REXSHIM's version (one primary display) is used. |
| `ws2_32.dll` does not exist; `WSOCK32.DLL` numbers `ioctlsocket` / `inet_addr` / `inet_ntoa` differently (10-12). xul.dll imports Winsock by ordinal, and a descriptor left with only ordinal imports was treated as "all stolen" and never bound (the socket thread jumped to `0x80000039`, an unbound ordinal entry). | ws2_32 ordinal imports are rewritten as imports by name before WSOCK32 binds them; ordinal imports count as keepers. Affects NT 3.5x and Windows 95 as well. |
| No CryptoAPI, so `RtlGenRandom` (`SystemFunction036`) cannot succeed; mozglue asserts `maybeRandomId.isSome()`. | REXSHIM's software generator (see CHANGELOG): SHA-256 over a key seeded from the kernel's performance / process tables, clocks, memory status and timer jitter, re-keyed after every request. Not a hardware or OS entropy source. |
| Delay-loaded functions that NT 3.1's shell32 (80 exports), user32 and gdi32 lack, e.g. `CommandLineToArgvW` (exception `c06d007f`). | REXCORE's `GetProcAddress` falls back to REXSHIM (batch 14). Delay imports by ordinal are rewritten as imports by name at install time. |
| `MultiByteToWideChar` accepts flags 0-7 only: `MB_ERR_INVALID_CHARS` (8) is `ERROR_INVALID_PARAMETER`. The UCRT's `setlocale` converts with that flag, ends in `_invalid_parameter` and the process dies with `STATUS_INVALID_CRUNTIME_PARAMETER` (no dialog). | REXCORE retries without the flag; `WideCharToMultiByte` likewise without `WC_NO_BEST_FIT_CHARS` / `WC_ERR_INVALID_CHARS`. |
| `GetEnvironmentVariable` returns 0 for a missing variable **without** setting `ERROR_ENVVAR_NOT_FOUND`. Rust's `std::env::var` clears the last error first and then takes the variable for an existing, empty one: Stylo panics parsing `""` as a number. | REXCORE sets the error when the system left it alone. |
| The registry API dereferences every optional pointer: `RegQueryInfoKeyW(key, NULL, NULL, ...)` is an access violation inside ADVAPI32. | REXCORE gives the NULL outputs of `RegQueryInfoKey`, `RegQueryValueEx`, `RegEnumKeyEx`, `RegEnumValue`, `RegCreateKeyEx` somewhere to go. (Before Windows XP it also drops `KEY_WOW64_32KEY/64KEY`.) |
| No `GetVersionEx` at all (NT 3.5 added it; the `OSVERSIONINFOEX` size is accepted only from NT 4.0 SP6). | REXCORE builds the answer from `GetVersion()`, or from the plain call plus the service pack parsed from `szCSDVersion`. |
| No OLE32, so `SHGetKnownFolderPath` had no allocator: every known folder failed and Firefox showed "Profile Missing". | The string comes from REXSHIM's own `CoTaskMemAlloc`, the one the caller's `CoTaskMemFree` belongs to. |
| No I/O completion ports (NT 3.5). | REXSHIM's user-mode ports; `GetQueuedCompletionStatusEx` falls back to them too. A file handle cannot be associated with such a port. |
| **No `CreateDIBSection`** (NT 3.5 / Windows 95). GDI lives in CSRSS and cannot share a bitmap's memory with the program. Symptom in Firefox: a CSRSS thread faulted while serving a drawing call and the client died with `STATUS_PORT_DISCONNECTED`. | **DIB section synchronisation** (`src/shim/shimapi17.c`): pixel buffer + real bitmap + shadow copy, merged three ways at every drawing call. The drawing functions themselves (57 of GDI32 / USER32) are bound to REXSHIM on such a host. See the file's header for the limits. |
| No text by glyph index: `ETO_GLYPH_INDEX`, `GGO_GLYPH_INDEX`, `GetGlyphIndices`, `GetCharWidthI` do not exist (NT 3.x). Firefox drew its whole window without a single letter. | `src/shim/shimapi18.c` reads each TrueType font's `cmap` once and translates both ways; a glyph no character maps to (ligatures) is drawn as the default character. |
| A window moved far off-screen has no visible region, so a DC for it has an empty clip box. Firefox's start-up graphics self-test paints such a window, gets no drawing surface and never finishes (the main thread waits for it). The same holds for every Windows without a desktop compositor. | The package's default prefs switch the self-test off (`media.sanity-test.disabled`). |
| COM classes of Windows Vista are not registered anywhere before it: `IApplicationAssociationRegistration` (Firefox's URI fix-up service needs it for the address bar and command-line URLs), `IFileOpenDialog` / `IFileSaveDialog`. This is true of 2000 and XP as well. | REXCORE's `CoCreateInstance` creates REXSHIM's implementations (`src/shim/shimapi16.c`) when the system has no such class. |
| `GetSystemMetrics` knows the Windows 3.1 metrics only (up to `SM_CMOUSEBUTTONS`, 43); there is no bounds check - a later index reads whatever follows the table (index 78, `SM_CXVIRTUALSCREEN`, reads 6160396; NT 3.5 has 71 slots and no check either; NT 4.0 and Windows 95 answer 0 for it). Firefox's window-occlusion tracker starts from the virtual screen's rectangle; with an empty one every window counts as covered, the refresh driver is throttled and nothing is painted after the first frames (`requestAnimationFrame` ran 16 times in 256 s, the page loaded but never appeared). | REXSHIM's `GetSystemMetrics` (bound on NT 3.1 / 3.5 and where the host answers 0 for `SM_CXVIRTUALSCREEN`) passes every metric the host knows through (44 on NT 3.1, 71 on NT 3.5) and supplies the rest: the virtual screen = the screen, one monitor, small icons 16x16, 3-D edges 2, drag thresholds 4, menu sizes, maximised-window size. |
| Every DIB transfer is converted pixel by pixel inside CSRSS. Measured at 640x400 on a 16-bit (5-6-5) screen: `SetDIBits` 42 ms, `GetDIBits` 38 ms, `StretchDIBits` 42 - 47 ms, `SetDIBitsToDevice` 39 ms from 32- or 24-bit pixels and 53 - 56 ms from a 16-bit `BI_BITFIELDS` DIB in the screen's own layout (which also needs `biSizeImage` set, or the call fails). `SetBitmapBits` / `GetBitmapBits` take 1 ms, a `BitBlt` between device bitmaps less. A 32-bit bitmap cannot be selected into a memory DC of a 16-bit screen. Firefox's every frame is a full-window `StretchDIBits`: CSRSS (priority 13) ran 97 % of the time and starved the program's own threads. | REXSHIM converts an unscaled 32-bit `StretchDIBits` / `SetDIBitsToDevice` to the screen's format itself, writes the rows raw into a device bitmap and BitBlts it: 3 ms per 640x400 frame. The screen's layout is asked of a device bitmap and checked with a known colour first; anything else goes to the system unchanged. |
| `StretchDIBits` of a part of a top-down DIB with destination and source heights both negative (cairo's `upload_box`, i.e. every Firefox frame) lands two rows off: source row 2 where row 4 belongs. | The same REXSHIM path: the rows the idiom means, at the rows it means (checked row by row with `DIBBENCH.EXE`). |
| A brush in a colour that is not pure, used on a **monochrome** bitmap, can kill the caller. The GDI server realises the brush as a dither pattern (`DrvDitherColor`, monochrome mode); when the driver answers neither "here is the pattern" nor a halftone the engine can build, the realisation routine (WINSRV 0x767410A6) goes on with a colour translation object it never initialised and `XLATEOBJ_iXlate` (0x76735076) follows its NULL palette pointer. CSRSS takes the fault and ends the client with exit status 0x80. Whether it happens depends on what the stack held, so it comes and goes between runs. Found in a RAM dump taken at the fault: the batched `PatBlt` in the client's GDI message buffer, `EngBitBlt` <- brush realisation on the server stack. | Programs do this rarely on purpose; REXSHIM did it by accident (DIB sections made compatible with a fresh memory DC are monochrome) and no longer does. |
| `GetSysColor` knows the 21 colours of Windows 3.1; `COLOR_3DDKSHADOW` (21) and later read past the table. No `GetSysColorBrush`. | REXSHIM's `GetSysColor` / `GetSysColorBrush`: the host's colours, then black, the button face, the tooltip colours and the gradient-caption colours from the ones the host has. |
| No `DrawEdge`, `DrawFrameControl`, no Marlett font (NT 3.5 SP3 and NT 3.51 have the two functions). | REXSHIM draws both with GDI (`shimapi20.c`), checked pixel by pixel against NT 4.0 (`UITEST.EXE`). |
| `DrawText` knows the Windows 3.1 format bits only. A bit above 0xFFFF (`DT_MODIFYSTRING`, `DT_WORD_ELLIPSIS`, `DT_RTLREADING`, `DT_HIDEPREFIX`, ...) fails the call with `ERROR_INVALID_FLAGS` and draws nothing; `DT_EDITCONTROL`, `DT_PATH_ELLIPSIS`, `DT_END_ELLIPSIS` are accepted and ignored. The list view of ReactOS's comctl32 draws every label with `DT_WORD_ELLIPSIS`: lists of icons without names (UltraISO). | REXSHIM's text layout (`shimapi22.c`), compared against NT 4.0 with `TXTEST.EXE`: 7698 of 7711 cases identical. |
| `DefWindowProc` does not answer `WM_NOTIFYFORMAT` (0). | REXSHIM's `SendMessageA/W` answer `NFR_ANSI` / `NFR_UNICODE` from `IsWindowUnicode` for a window that returns 0. |
| `SystemParametersInfo` ends at `SPI_SETFASTTASKSWITCH` (0x24); every later query is `ERROR_INVALID_SPI_VALUE`. `SPI_GETICONTITLELOGFONT` copies only as many bytes as `uiParam` says and still returns TRUE (with 0: four bytes; the caller's `LOGFONT` keeps its stack garbage - list views with glyphs eight times too wide). | `shimapi23.c`: the size is corrected, failed queries are answered from the system font, the icon title font, `GetSystemMetrics` and the registry. |
| No `DrawIconEx`, `CopyImage` (NT 3.5 / Windows 95). | Scaling, mask / image drawing and resized copies from `GetIconInfo`'s bitmaps (`shimapi12.c`). |
| No OLE 2 at all: no OLEAUT32. Delphi / C++Builder programs import it **by ordinal** (`SysReAllocStringLen` is #5), and a repointed descriptor bound those numbers to REXSHIM's own ordinals - a call into data. | Ordinals become names (`include/rexords.h`); `BSTR`, `SAFEARRAY` and `VARIANT` basics in `shimapi21.c`. |
| The C start-up code of an NT 3.1-era runtime zeroes the tail of every section; newer linkers put read-only data there. | Such section tails are made writable at install time (`rexpe.c`). |
| No code page 20127 (US-ASCII). The C runtime of Visual C++ 6 and later sets up the "C" locale with it. | The Wine-built `MSVCRT.DLL` does those conversions itself (`src/wine/msvcrt.patch`). |
| `RtlUnwind` returns with EBX, ESI and EDI set to zero. Compilers from Visual C++ 7 on keep values in them across the call. | The same patch: the runtime saves and restores them around it. |
| No `EnumSystemLocales` (NT 3.5); `GetTimeFormatW` and `GetDateFormatW` stop at the first quoted text of a picture (`HH'h'mm` gives `12`). | `shimapi2`, `9`, `11`, `19` list every locale the system has data for; `shimapi166.c` handles quoted text. |
| `GetFileType` on a pipe waits while another thread reads from it. | Not repaired; one of Wine's own `msvcrt` tests waits for itself there. |
| No `CP_THREAD_ACP` (3, Windows 2000): ATL 7 converts every string with it, so every conversion is empty. | REXCORE uses the ANSI code page for it. |
| `VERSION.DLL` loads a file as a program image to read its version, and the loader refuses 64-bit ones and every program (no relocation table, and its address is taken: error 193). "The version of most of today's files does not exist." | `GetFileVersionInfo(Size)` read the resource from the file itself (`shimapi160.c`). |
| A window class given by its atom works in `CreateWindowEx` only: `GetClassInfo` answers 1411 and `UnregisterClass` ends the program (its USER server thread dies, c0000037). `GetClipboardFormatName` tells the class's name - class atoms are in the same table. | REXSHIM passes the name (`shimapi80.c`, probe `CLSTEST`). |
| `ETO_PDY` (Windows 2000: pairs of horizontal and vertical distances) is unknown and the pairs are read as plain distances: every second letter jumps. | REXSHIM takes the pairs apart (`shimapi18.c`). |
| `WaitNamedPipe` for a pipe whose server has gone while a client still holds its end waits its full time - for ever with `NMPWAIT_WAIT_FOREVER` - although `CreateFile` says "file not found". Later systems say so at once. | Short waits with a look in between (`shimapi161.c`). |
| No environment variables for the known folders (`ProgramFiles`, `APPDATA`, `ALLUSERSPROFILE`, ...). An installer's `%PROGRAMFILES%\...` stays as it is. | REXCORE sets the missing ones when a program starts. |
| `CreateProcessAsUser` does not exist; before Windows XP it needs a token. | Without a token it is `CreateProcess`. |
| Of the national language functions only `GetLocaleInfoW`, `GetDateFormatW`, `GetTimeFormatW`, `CompareStringW`, `LCMapStringW`, `FoldStringW` and `GetStringTypeW`. | The rest from these (`shimapi12.c`, `15`, `33`, `162`, `166`). A REXSHIM function that asked the system for an A form took every locale except US English for missing (`IsValidLocale`: Office 2007's Spanish proofing package was refused, 1623). |
| `GetClipBox` answers `COMPLEXREGION` for every region that is not empty, a plain rectangle included. | Who wants to know asks the region itself: `GetClipRgn`, `GetRegionData` (`clip17` in `shimapi17.c`). |
| `GetDIBits` of more than 64 KB with a negative height returns the bands of 64 KB in the wrong order (400 x 300 pixels of 32 bits begin with row 260). The writing functions are right. | Read bottom up and turned over (`shimapi17.c`). |
| `GetDIBits` for 1, 4 or 8 bits a pixel writes the whole colour table (2, 16, 256 entries) after the header, whatever `biClrUsed` says, and the table is one of its own: the numbers it gives are not those of the program's table. A header with room for the 24 colours it names is written over at its end (measured: Winamp's visualisation, the next `HeapAlloc` faulted for ever). | The stand-in for DIB sections (`shimapi17.c`) reads the bitmap behind a section of up to 8 bits in 32 bits and looks the colours up in the program's own table; `PALTEST` compares with other systems. |
| No `QueueUserAPC` and no `NtQueueApcThread`; the waits that let such calls through are there (`SleepEx`, `WaitFor...Ex`), and `NtAlertThread` ends one - but KERNEL32's functions then wait on, only the native ones return (`STATUS_ALERTED`). | `shimapi153.c` keeps a queue for each thread and waits with the native functions; `APCTEST`. |
| `GetModuleHandle`, `GetProcAddress`, `GetModuleFileName` and `InitializeCriticalSection` wait for the process-wide lock of the loader (`NtWaitForProcessMutant`), and a thread that begins or ends holds it while every DLL hears of it. A DLL whose entry point waits for a lock of its own (UCRTBASE), and a thread that has that lock and asks for a module, wait for each other for ever: Winamp stood still at its start. | REXSHIM asks for the system's modules without that lock: `rexsh_module` keeps their handles, `rexsh_export` reads their export tables itself (`shimmain.c`). |
| Administrators do not have `SeLoadDriverPrivilege` (from NT 3.5 on they do), although they load drivers through the service controller. `AdjustTokenPrivileges` leaves error 1300, and a program that checks it never opens its own driver (HWiNFO32); a driver that asks `SeSinglePrivilegeCheck` refuses its program. | REXSHIM asks the user once per program (`shimapi490.c`, answers in `HKLM\Software\RetroExtender\DriverRight`), REXK follows the answer (`rexkx.c`). The token itself stays as it is. |
| A multi-line edit field needs the height of a line and four pixels on every side; a lower one has no line and shows nothing (NT 4.0 shows it). | The field gets a rectangle that is high enough (`shimapi404.c`). |
| An object is not made with a security descriptor that has a SACL unless the caller has the security privilege (error 1314). The mandatory labels of Windows Vista (`S:(ML;;NW;;;LW)`) are one. | `ConvertStringSecurityDescriptorToSecurityDescriptor` leaves labels out (`shimapi38.c`). |
| A search with `FindFirstFile` / `FindNextFile` on FAT meets a file again that was replaced while the search went on (its new directory entry lies further back). REXLDR replaces a plug-in when it is loaded - inside the very loop that lists the plug-ins (measured: Winamp loaded every one of its parts twice and ended). | `shimapi26.c` gives each name once a search. |
| On a display of 16 or 256 colours each DIB transfer looks for the nearest colour of every pixel in CSRSS: 88 ms for `SetDIBits` of 400 x 300 pixels, and Office 2007's Setup spent half of its time with one moving highlight. | The stored form is asked of the display once, the colours are found in REXSHIM and the bytes travel raw: 9 ms. Drawing on 16, 24 and 32-bit sections does not pass through the display's colours any more (`DIBTEST`: the same pixels as a true-colour GDI). |
| `IntersectClipRect`, `ExcludeClipRect`, `OffsetClipRgn` and `GetClipBox` answer `COMPLEXREGION` whatever the region is, an empty one included; an empty box is `0,0-0,0` in any coordinates. Office 2007 does not draw what `NULLREGION` calls empty, and its elements were drawn one over the other. | `rexsh_region_kind` in `shimapi17.c` asks the clip region itself; `shimapi189.c` for the box. Test: `src/test/clptest.c`. |
| The caret's timer message `WM_SYSTIMER` (118h) has `wParam` FFFFFFFFh; it is FFFFh on Windows 95 and since NT 4.0. Word 2007 takes only the later number for "nothing happened": its idle time began anew with every blink. | `shimapi361.c` |
| `RedrawWindow` with a region: USER32 forgets to turn the program's region number into the GDI server's (`GdiConvertRegion`), as `InvalidateRgn` and the others do. Some other region is taken, and moved. Word 2007 marks the changed line that way: what was typed did not appear. | `shimapi362.c` gives a converted copy. Test: `src/test/rdwtest.c`. |
| `WM_NCACTIVATE` with `lParam` -1 ("do not paint", for windows that draw their own title bar) paints the title bar. | `shimapi80.c` |
| No service `RpcSs`, so no running object table: OLE programs cannot register their documents. Word: *"This document could not be registered. It will not be possible to create links from other documents to this document."* | RetroExtender's own server, a process of the user that starts when it is asked for and ends when it is not needed (`shimapi360.c`, `src/wine/rxrpcss.c`: RXRPCSS.DLL, Wine 11's). |
| `MsgWaitForMultipleObjects` waits for an event and does not empty GDI's batch first (only `DrawFrame` calls `GdiFlush` in USER32); where USER is in the kernel every call does. | `rexsh_drawn` in `shimapi202.c` |
| On a display of 16 colours a program of today makes its back buffer with the first 16 colours of a palette of 256 (Office 2007): `WHITENESS` is then 1C1C1Ch. | Programs linked with Visual C++ 2005 or later are shown a display of 32 bits (`shimapi261.c`). |
| A symbol TrueType font whose `name` table has no platform 3 / encoding 0 entries is refused by `AddFontResource` (error 31). | `tools/mkmarlett.py` writes them; without a Marlett font arrows and check marks appear as "6", "a", "r". |

How these were found: Dr. Watson's `DRWTSN32.LOG` (module list with load
addresses), `MOZ_CRASH` reason strings read from `xul.dll` at the
`mov [gMozCrashReason], ...` just before the `int 3`, and the gdb exception
log described under *Tools used*.

### File names with the `\\?\` prefix

Measured with a probe on NT 3.1: `GetFileAttributesW("\\?\C:\REXT\GO.BAT")`
fails with error 53 (`ERROR_BAD_NETPATH`) after 3.5 seconds - the name is
taken for a share on a server called "?" - while `\\.\C:\...` and the plain
path work. Firefox's storage layer (IndexedDB, Cache API, localStorage)
opens everything that way, so its initialisation failed with "access denied"
after more than a minute. On NT 3.x REXSHIM takes over 27 path-taking file
functions and removes the prefix (`shimapi26.c`).

### The screen is "DISPLAY"

`CreateDC(NULL, "\\\\.\\DISPLAY1", NULL, NULL)` - how a program opens the
monitor `GetMonitorInfo` told it about - fails on NT 3.1 (and on NT 4.0 and
Windows 95): the only name for the screen is the driver "DISPLAY". Firefox
then has no screen at all (`screen.width` is 0) and clamps every new window
to it: `WINLIST.EXE` showed the Library window "visible" at (-102,-26),
102 x 26. REXSHIM opens the screen for these names (`shimapi12.c`).

`GetDiskFreeSpace` wants the root of the volume (`E:\`); anything else is
`ERROR_INVALID_NAME`. `GetDiskFreeSpaceEx`, which REXSHIM builds on it,
cuts the path down first.

### Windows Installer, COM and setup programs

Found with Office 2007's own Setup, which runs its packages through
ReactOS's `msi.dll`:

* Custom actions run in a process of their own, `msiexec -Embedding`, and
  msi duplicates handles from the process it started: that must be the
  server itself, not a loader in front of it.
* Records with streams travel through COM.  A system without OLE32 has no
  registered proxies for `IStream`, `IRemUnknown`, `IDispatch`; REXLDR
  registers ReactOS's by the bare names of the DLLs, so that a program gets
  the one it has loaded.
* An action may load a DLL from a file it still has open.  Such a file
  cannot be replaced; its prepared copy is `<folder>\_REX\INUSE\<name>`.
* A function that is there but only fails is worse than none where a program
  looks it up at run time (`SetSecurityDescriptorControl`: HxDs.dll makes its
  data folder without it, but not when it fails).
* A setup checks the files of its source by their contents.  REXLDR prepares
  a program where it lies, so one started from the source (Office 2007's error
  reporter) made Setup ask for its own `msvcr80.dll`.  A prepared file is the
  original for whoever opens it for reading, copies or moves it
  (`shimapi167.c`, probe `ORIGTEST`).
* ReactOS's msi writes every property with its value into the setup
  program's log, those the package hides included - a product key too.
  REXLDR's copy of the DLL names the properties only.

* The service controller knows neither the long name of a file (FAT has none
  on NT 3.1) nor quotes round the path in a service's command line: a service
  registered as every setup does it starts with error 2.  `CreateService`,
  `ChangeServiceConfig`, `OpenService` and `StartService` give it the 8.3 path
  and prepare the program (`shimapi95.c`, probe `SVCTEST`).
* `ChangeServiceConfig` with a changed command line ends the service
  controller itself; the values are written into the service's key instead.
* A service pack asks Windows Installer 3.0's `MsiExtractPatchXMLData` what
  each patch is for and gives up without it.  It is answered from the patch's
  and its transforms' summary information (`shimapi172.c`, probe `MSPXML`).

* All custom actions of a package run in one `msiexec -Embedding`, each on a
  thread of its own.  One that crashed took the process with it, and the next
  one, which must not fail, had nobody to talk to: the whole installation was
  taken back for an action the package allows to fail.  REXCORE ends the
  action's thread alone, with the error of an action that failed
  (`action_server` in `rexcore.c`, probe: a package whose actions throw and
  abort).
* The server for custom actions is started as "msiexec" from the system
  folder.  A package started with RetroExtender's own MSIEXEC found that very
  program by the search path and waited for ever for a server that was none.
* The print spooler's `Enum...` and `Get...` functions leave in "bytes needed"
  whatever lay in memory when they fail for another reason than the size of
  the buffer, and "all" is no environment for it: the custom action for
  OneNote's printer allocated 2 GB and ended there.  WINSPOOL's numbers are 0
  after such a failure (`shimapi174.c`).
* A service pack asks the Restart Manager who uses the files it replaces and
  gives up without it: `RSTRTMGR.DLL` is answered from the loaded modules of
  every process (`shimapi173.c`, probe `RMTEST`), the list of files comes from
  `MsiGetPatchFileList` (`shimapi172.c`).

* `<Windows>\winsxs`, the store of side-by-side assemblies, with its folders
  `manifests` and `policies` does not exist.  SXS.DLL copies into it without
  making it, and Windows Installer gives the package up (Office 2007 after its
  last file).  `CopyFile` makes the folders when something is to be stored
  there (`winsxs26` in `shimapi26.c`, probe `SXSTEST`).

### Every GDI call goes to another process

GDI32 sends each call to CSRSS and waits (an LPC message, two changes of the
address space).  What costs nothing on later systems can take the machine:

* Uniscribe asks a font for its OpenType tables at every piece of text it
  shapes.  Fonts of 1993 have none, but each question went to CSRSS; the
  answer "no such table" is kept for the font now (`rex_GetFontData`).
* A window that draws itself again thirty times a second (the progress page
  of Office 2007's Setup) takes two thirds of the processor from the
  installation behind it.  Measured in one run: three packages in 35 minutes
  with the window in sight, five in five minutes once Program Manager covered
  it.  Half of the drawing was `AlphaBlend` onto a back buffer of the display's
  own 16 colours, which went through CSRSS as a whole each time; sections of 16
  and 256 colours are drawn on in place now (`shimapi17.c`, `DIBTEST ... few`).

### Two volumes on the second disk

NT 3.1 stops with 0x0A while it starts when the second disk has a second
volume, primary or logical (measured with a 4 GB disk): `ExFreePool` in its
own drive letter code, before any driver of RetroExtender is loaded.  One
volume for each disk works.  A third disk on the secondary IDE channel is
seen, but writes to it never end.

## Program Manager

A program that would put a Desktop shortcut on later systems gets a
**Program Manager group named after itself** on NT 3.x ("Mozilla Firefox",
"7-Zip", "WinRAR", "CPUID"), holding the program and an "Uninstall
&lt;program&gt;" item with the red-X icon. A reinstall replaces the items of
the same name (DDE `ReplaceItem`) instead of adding second copies.

## Missing system DLLs and old common controls

NT 3.1's `comctl32.dll` predates list views, tree views, tabs, image lists
and property sheets. NT 3.1 also has no `msvcrt.dll`, `shlwapi.dll`,
`gdiplus.dll`, `msimg32.dll` or `usp10.dll`. Packages built with
`mkpkg.py --rosrt` carry ReactOS's LGPL builds of these in `ROSRT\`.
REXSETUP copies one next to the program only when the host lacks it, or
lacks the export named in `ROSRT.INI` (e.g. `comctl32.dll=InitCommonControlsEx`).
The copy is then patched like the rest. Windows 2000 and XP keep their own
DLLs.

## Tools used

* `tools/vmctl.py`: drives a running guest over QMP (screen dump, keys, pointer clicks).
* `LVTEST.EXE`, `TXTEST.EXE`, `SPITEST.EXE`, `UITEST.EXE` (`build/build.sh test`): guest probes that write what the system really does into a text file - list view labels, `DrawText` format bits, `SystemParametersInfo` queries, control drawing.
* `src/test/rexprobe.c` (`REXPROBE.EXE`): loads DLLs one by one and logs
  each step plus the TEB TLS pointer and each module's TLS index.
* QEMU's gdb stub on the **kernel's** `KiDispatchException` (NT 3.1 build
  511: 0x8013B6E6) and on `kernel32!UnhandledExceptionFilter`: every user-mode
  exception of every process, first and second chance, with CR3, the user
  stack and - once per process - the module map read from the PE headers in
  memory.  This is what showed the CSRSS fault behind a client's
  `STATUS_PORT_DISCONNECTED`, and the UCRT's `_invoke_watson`, which raises
  no exception a user-mode breakpoint sees.  (Detach gdb with `detach`: a
  killed gdb leaves its breakpoints in QEMU and every hit pauses the VM.)
* A probe inside Firefox itself (`mozilla.cfg` AutoConfig, test builds only):
  observers and timers that `dump()` window, document and clock state, with
  Firefox's own console routed to a file (`devtools.console.stdout.chrome`).
* QEMU's gdb stub with a breakpoint on NT 3.1's
  `ntdll!KiUserExceptionDispatcher` (0x771ACE40), dumping the exception
  record and context. That is how the unbound slot above was found.

**Looking inside a frozen guest.** `pmemsave` (QMP) writes the guest's RAM
to a file; from the process's page directory (CR3) every user page can be
read offline, the module list rebuilt from the PE headers in memory, each
thread's TEB found (the page whose word at +0x18 is its own address; stack
base and limit at +4 / +8, thread id at +0x24) and its stack turned into a
list of return addresses (a word counts only if a `call` instruction ends
right before the address it names).  xul.dll's addresses are named with
Mozilla's own symbol file for the build (symbols.mozilla.org, the debug id
is in the DLL's CodeView record), every other module's by its nearest
export.  The owner of a contended critical section is its OwningThread
field.  That is how the frozen Firefox was read: main thread in
`InProcessWinCompositorWidget::EnterPresentLock` (the `WM_SETTEXT`
handler), the lock's owner - the Renderer thread - asleep in
`SwCompositeThread::take_job` on the same condition variable as the
SwComposite thread, the job queue empty, `jobs_completed` false: a
wake-up that never arrived (see CHANGELOG 0.4.0, condition variables).

**Small guest probes** (Open Watcom, load on NT 3.1): `UITEST.EXE` draws
every control `DrawEdge` / `DrawFrameControl` know, through the host (where
it has them) and through REXSHIM, on a plain bitmap and on a REXSHIM DIB
section, and reports the pixels that differ (`UITEST.TXT`, `UIREAL.BMP`,
`UIEMUL.BMP`); `DIBBENCH.EXE` times
each way of putting pixels on the screen and reads back which source row
landed on which screen row; `VISTEST.EXE` checks that a window's visible
region survives `SetWindowLong(GWL_STYLE, style & ~WS_VISIBLE)` around
`WM_SETTEXT` (it does on NT 3.1 - a suspicion that was tested and dropped).
