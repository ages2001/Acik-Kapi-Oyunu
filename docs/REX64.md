# REX64 - x64 programs on 32-bit Windows

by the Retro Driver Consortium (initial development: ages2001), GPL-2.0

`REX64 [/I] PROGRAM.EXE arguments` runs an x64 (PE32+) program on 32-bit Windows
NT (console programs; `REX64W` for windowed ones, without a console).

| Part | What it is |
|---|---|
| REX64.EXE, REX64W.EXE | 32-bit: loader for PE32+, threads, the calls between the two worlds, the interpreter |
| REX64.SYS | driver: runs the program's code on the processor itself (long mode) |
| SYSTEM64\\*.DLL | the system DLLs the program sees: own code, calls into REX64.EXE, and Wine 11.0 (C runtime, COMCTL32, SHLWAPI) |

## Two engines, one program
* **Processor with long mode:** REXSETUP puts REX64.SYS into SYSTEM32\DRIVERS; every user
  may start it. Without REXSETUP REX64.EXE does it itself (an administrator the first time) and the program's code runs directly.
* **Without it, without the driver, or with `/I`:** the interpreter (`r64cpu.c`). It is plain
  i586 code, needs CPUID and CMPXCHG8B, no SSE. A program sees the same system; only CPUID
  tells another processor, and it is slower (about 50 times in the tests).

`REX64_TRACE=file` says which engine runs, `REX64_LEVEL=2` (calls) and `3` (results), `REX64_WATCH=1`
what each thread does every 10 seconds, `REX64_PROF=1` which functions took the time (calls, ms, longest), `REX64_AFTER=1` the calls
that follow the start of a program with fewer rights, `REX64_ONLY=text` the calls (level 3) of the one program whose command line ends with it.

## Memory
The program lives in REX64.EXE's process. Below 4 GB its addresses are the process's own, so
pointers go to Windows as they are. Images that can be moved are loaded below 2 GB; one without
relocations and a base above 4 GB gets a *window*: a piece of the process that the program sees
at its own address (HELLO64.EXE of the tests at 140000000h). All of it is limited by the 2 GB of a
32-bit process. Memory above 4 GB (see PSE36NT) is not used yet.
What Windows gives back in 32 bits and may be an address is looked up in the windows. Functions whose result is a number or a
handle are listed (`api/num.txt`, made from the types in the headers) and left out of that; for the rest - parameters of messages -
the windows lie as high in the process as there is room, where few numbers fall. Before that HWiNFO64's white (FFFFFFh) became an
address of its own image and its labels got patches of another colour.

## Calls
Every function of a system DLL is one of these (`tools/mk64.py`):
64-bit code (`dll/*.c`); a hand-written function of REX64.EXE (`SYS(Name)`); or a call by
description: a text such as `pll{<SA}lll` says what each argument is (`api/*.lst` from Wine's lists,
`api/over.txt` for structures, callbacks, results of the size of a pointer). The 32-bit function
comes from RetroExtender where this Windows lacks it or has a different one, by the same tests
REXLDR uses. `!` in over.txt: not offered yet - GetProcAddress says no, a call fails with error 120.
A function that is missing altogether ends the program with a message that names it.

Window messages with structures are converted in both directions (`r64usr.c`). The common
controls are 64-bit code, so theirs need nothing.

## The driver
Per processor one block of 8 pages, mapped at Windows' address, at its physical address and at
FFFF9000'xxxxxxxx. `r64sw.asm`: interrupts off, own GDT / IDT / stack, small 32-bit tables that
hold the block twice, paging off, CR4.PAE, EFER.LME, paging on, 64-bit code, the program's tables,
IRETQ to ring 3. Back the same way at every interrupt, fault or `INT 2Eh`.
* An interrupt of the hardware is raised again by its number (`sti; int n`) on the same processor
  before anything else: Windows' own handler does the work and the EOI. No HAL is asked or patched.
* An NMI on the way finds a valid handler, stack and GDT at every instruction, is remembered and raised afterwards.
* CR0, CR3, CR4 (PAE, PSE, PGE as found), EFER, GDTR, IDTR, TR, LDTR, DR7, the coprocessor's and XMM
  registers - whoever they belong to - and SYSENTER_CS come back as they were.
* The program's pages are locked by Windows (MmProbeAndLockPages) before they get into the
  long mode tables. NtFreeVirtualMemory, NtUnmapViewOfSection and NtProtectVirtualMemory of
  REX64.EXE's own process are watched, so pages that go away or change are forgotten first.
  With several processors the driver waits until the others have left the program's tables.
* PAE or not is read from CR4 of the running system.

## Drivers of x64 programs
What has been seen of it is under "Seen: drivers"; everything else here is written, not proven. A 32-bit kernel cannot load an x64 .SYS.
REX64 runs it outside the kernel: in the *driver host*, a process of its own.

| Part | What it does |
|---|---|
| SYSTEM64\\REX64DRV.EXE | the host (an x64 program): maps the .SYS, calls DriverEntry, takes requests, calls DriverUnload |
| SYSTEM64\\NTOSKRNL.EXE, HAL.DLL | what the driver imports, own 64-bit code: memory pools, strings, events, locks, DPCs, timers, threads, devices, IRPs, registry |
| REX64.EXE | in the program: CreateFile, DeviceIoControl, StartService, ControlService, NtLoadDriver for x64 drivers |
| REX64.SYS | the privileged work, one small request at a time, after checks |

* **Service.** CreateService makes the ordinary entry of the service manager. StartService looks at the file: an
  x64 driver gets a host, everything else goes to Windows. A service that Windows would load when it starts
  (boot, system, automatic) is entered as "on demand": the kernel could only refuse the file.
* **Device.** Each symbolic link of the driver becomes a named pipe `\\.\pipe\REX64-NAME`. CreateFile("\\.\NAME") goes to
  Windows first, then there. The handle is a real one: CloseHandle, DuplicateHandle and the end of the program
  work as for a device, and any number of processes can use one driver.
* **IRP.** METHOD_BUFFERED, IN_DIRECT, OUT_DIRECT and NEITHER with the program's data copied into the host and back.
  A pointer *inside* such a buffer (or in an MDL the driver makes itself) is an address of the program. The low addresses of the
  host are kept empty; the first access faults, the program's page is copied to the same address, and what the driver changed goes
  back when it returns or waits. Limits: up to 4 MB in one request (more goes word by word), a driver that watches the program's
  memory while both run sees it as it was, and an address that is in use in the host itself (above 50000000h) is not noticed.
* **Privileged instructions** (rdmsr, wrmsr, in, out, mov cr, cli, wbinvd ...) fault in the host, are decoded and done by
  REX64.SYS on the processor the driver chose; CPUID and RDTSC run as they are. Device memory (MmMapIoSpace) is not mapped:
  each access faults and is done as one read or write of 1, 2, 4 or 8 bytes. Memory that is RAM (SMBIOS, ACPI) is a copy.
* **Rights.** REX64.SYS does privileged work only for a caller who holds the privilege to load drivers
  (SeLoadDriverPrivilege, switched on), as an administrator does.
  Administrators of NT 3.1 have no such privilege; SeDebugPrivilege counts too (its holder can enter every process of the system anyway). The device is open to the user who started the driver, administrators and
  the system - stricter than Windows, where the driver decides.
* **Checks.** Refused, and reported to the driver as a fault: MSRs the running Windows lives on (SYSENTER, EFER, STAR/LSTAR,
  FS/GS base, APIC base), writes to CR0/CR3/CR4, writes to physical memory that is RAM, writes to the ports of the interrupt
  controllers and counter 0 of the system timer (1 and 2 are free: programs measure the processor's speed with them). PCI configuration space (CF8h/CFCh) is done address and data in one step.
* **Faults.** An exception the driver does not handle, KeBugCheck or a wrong pointer ends the host with a message in
  the trace; the program sees its device disappear. Windows is not touched.
* **The x86 driver instead.** A program that brings an x86 .SYS too is better served by its x86 version with that driver
  (REXK.SYS where Windows lacks functions). The trace says which one runs.

**Cannot work:** drivers that hook or read the x64 Windows kernel (its structures do not exist here), anti-cheat and
anti-tamper drivers (not touched), file system filters and minifilters, network and storage stacks, Plug and Play function
drivers of real hardware (interrupts, DMA), drivers that hand out kernel addresses, hypervisors.

## Seen (QEMU 8.2.2, TCG; no real machine yet)
Only what was seen on a virtual machine. *Direct*: REX64.SYS runs the code on the processor (`-cpu core2duo`).
*Interpreter*: `-cpu coreduo`, no long mode. TEST64: exceptions, 8 threads, locks, TLS. STATE32: a 32-bit
program that watches registers, x87, MMX, XMM, segments, FS, TLS, the GDT and IDT, hardware breakpoints,
heap and memory before, beside and after x64 programs.

| System | HAL | Processors | Engine | What was seen |
|---|---|---|---|---|
| NT 3.1 | Standard PC (8259) | 1 | direct | TEST64, STATE32 (0 wrong), 7-Zip 23.01, 7-Zip File Manager, PuTTY, Notepad++ 8.6.9 |
| NT 3.1 | Standard PC | 1 | interpreter | HELLO64, 7-Zip (unpack, SHA-256), Notepad++ 8.6.9 (typed text drawn; slow) |
| NT 3.1 SP0 | MPS (HALMPS of NTCPUPAE) | 1 | direct | HELLO64, TEST64 |
| NT 3.1 SP0 | MPS (HALMPS of NTCPUPAE) | 2 | direct | TEST64, both processors ran x64 code; 7-Zip with 2 threads, 7-Zip File Manager, Notepad++ 8.6.9 (typed); STATE32 (0 wrong in the state, see 1) |
| NT 3.1 SP0 | MPS (HALMPS of NTCPUPAE) | 4 | direct | HELLO64, TEST64, all four processors ran x64 code (see 3) |
| NT 3.51 | MPS (HALMPS) | 1 (see 2) | direct | TEST64 24 times, STATE32 (0 wrong) |
| NT 3.51 | MPS (HALMPS), loader pair of NTCPUPAE | 2 (see 2) | direct | TEST64, x64 drivers (below) |
| 2000 | ACPI multiprocessor (halmacpi) | 1 | direct | HELLO64, TEST64, a window |
| 2000 | ACPI multiprocessor (halmacpi) | 1 | interpreter (`/I`) | TEST64 |
| 2000 | ACPI multiprocessor (halmacpi) | 2 | direct | TEST64, x64 drivers (below) |
| XP SP3, PAE kernel | ACPI multiprocessor (APIC) | 1 | direct | TEST64, STATE32 (0 wrong), 7-Zip, File Manager, Notepad++ 8.6.9 |
| XP SP3, PAE kernel | ACPI multiprocessor (APIC) | 2 | direct | TEST64, STATE32 (0 wrong), 7-Zip with 2 threads (benchmark, pack, test, unpack, SHA-256), 7-Zip File Manager, PuTTY 0.85, Notepad++ 8.6.9, HWMonitor 1.68, HWiNFO64 8.30, CrystalDiskInfo 9.9.5, OpenGL 4.5 (GL3TEST /T: 23 of 23) |
| XP SP3 | ACPI multiprocessor | 1 | interpreter | HELLO64 |
| XP SP3, PAE kernel | ACPI multiprocessor (APIC) | 1 | direct | Firefox 162.0.2 x64 (one process, see 4): About with "up to date", pages over HTTPS; AIDA64 Extreme 8.50 x64 (trial): main window, Summary; WIC64, IP64, NCTEST (own tests) |
| 2000 SP4 | ACPI | 1 | direct | Firefox 162 x64, sandbox on, five to seven processes: www.example.com over HTTPS, a second tab with Settings (640 MB committed with one tab, 810 MB with two); all probes of "Sandbox"; 7-Zip File Manager started |
| 2000 | ACPI multiprocessor (halmacpi) | 1 | direct | Firefox 162.0.2 x64: About |
| NT 3.1 | Standard PC (8259) | 1 | direct | Firefox 162.0.2 x64: About (about 9 minutes until it stands, in this virtual machine) |
| XP SP3, PAE kernel | ACPI multiprocessor (APIC) | 1 | direct | NT64 (own test) 91 of 91; VLC 3.0.24 x64: a film through DirectDraw and through Direct3D 9 (see 5); HWiNFO64 8.30: first window |
| 2000 | ACPI multiprocessor (halmacpi) | 1 | direct | Firefox 162 x64 with several processes and its sandbox on: www.example.com over HTTPS (512 MB, about 620 MB committed); NT64 121 of 121; VLC 3.0.24 x64 (Direct3D 9), 7-Zip File Manager 23.01, Notepad++ 8.6.9, HWiNFO64 8.30 (first window), CrystalDiskInfo 9.9.5 (values, fields and pictures right), Teeworlds 0.7.5 (first menu, OpenGL) |
| 2000 SP4 | ACPI | 1 | direct | Firefox 153.10 and 164.0a1 x64 (e3k's builds for Windows XP), sandbox on: www.example.com over HTTPS |
| XP SP3, PAE kernel | ACPI multiprocessor (APIC) | 1 | direct | Firefox 164.0a1 x64 (e3k), sandbox on: www.example.com over HTTPS (512 MB is little: 730 MB committed) |
| NT 3.1 | Standard PC (8259) | 1 | direct | Firefox 164.0a1 x64 (e3k), several processes, its sandbox switched off (this kernel has no restricted tokens; with it on only the window comes): a local page with script and canvas; about 690 MB of RAM and paging files needed; four files of the package left out for room |
| NT 3.51 | MPS (HALMPS) | 1 | direct | all probes of "Sandbox"; NT64 143 of 143 |
| 95 (4.00.950) | - | 1 | REX64.VXD (REX64_VXD=1) and interpreter | HELLO64 with both, TEST64; NT64 126 of 139 (13 functions this Windows has not); MITT as on 98 |
| NT 3.1 | Standard PC (8259) | 1 | direct | NT64 90 of 90; VLC 3.0.24 x64: a film of two minutes to its end, through DirectDraw and through Direct3D 9; HWMonitor 1.68; DRV64 40 of 40 |

1. With eight busy threads new programs starve on NT 3.1 with 2 processors - without REX64 too.
2. Without the loader pair of NTCPUPAE (it makes the table of processors) NT 3.51 starts one processor in this QEMU. With it it
   starts two, but not in the unchanged QEMU 8.2.2: that does not look for a waiting interrupt after STI; RET, the idle loop of
   this HAL, and the start stands still. Seen with a QEMU in which that is corrected.
4. MOZ_FORCE_DISABLE_E10S and MOZ_DISABLE_CONTENT_SANDBOX set. With several processes and its sandbox on: see 2000 above and "Sandbox".
3. Seen with a key pressed every second. What was written here before - that the system comes to a stand by itself - was at least
   mostly a fault of the test tool, and the QEMU fault of 2. applies too. To be repeated.

5. The device is REXDX's software one. No sound was heard: the test machines have no sound that works, with 32-bit programs neither.

### Seen: DirectX
REXDX.DLL as x64 code (D3D9, D3D8, DDRAW, DSOUND, DINPUT, DINPUT8 lead there) against the 32-bit one, own test programs, 24 + 24 + 16 + 10
Direct3D pictures and 25 of DirectDraw: on NT 3.1 and 2000 all 99 are the same byte for byte. On XP all of DirectDraw's and 55 of the 74 others;
the one that was looked at differs in a single pixel. DirectInput on XP: keyboard, mouse and a simulated joystick as in 32 bits.

### Seen: drivers
| System | Program | Driver | What was seen |
|---|---|---|---|
| XP SP3, PAE, 2 processors, direct | DRV64 (own test) | TDRV64.SYS (own) | 30 of 30 tests: service, device, the four ways to hand over data, MSR, PCI, BIOS and APIC memory, refusals, DPC, timer, processors, shared page, a duplicated handle; a second process at the same time; the driver's fault ends its host only and it starts again |
| 2000, ACPI multiprocessor HAL, 2 processors, direct | DRV64 | TDRV64.SYS | 36 of 36 (6 more: stopping while a handle is open), second process, fault |
| NT 3.1 SP0, MPS HAL, 2 processors, direct | DRV64 | TDRV64.SYS | 36 of 36, second process, fault |
| NT 3.51, MPS HAL, 2 processors, direct | DRV64 | TDRV64.SYS | 36 of 36 |
| XP SP3, PAE, 2 processors, direct | HWiNFO64 8.30 | HWiNFO_206 (its x64 driver, unchanged) | System Summary: processor, chipset, BIOS, memory modules, drives |
| XP SP3, PAE, 1 processor, direct | DRV64 | TDRV64.SYS | 40 of 40 (4 more: addresses inside a request, timer counters) |
| XP SP3, PAE, 1 processor, direct | AIDA64 Extreme 8.50 x64 (trial) | AIDA64Driver (kerneld-x64.sys, unchanged) | speed of the processor, chipset, ACPI tables; no DMI data (this BIOS has the SMBIOS 3 entry only) |
| XP SP3, PAE, 2 processors, direct | HWMonitor 1.68 x64 | cpuz166 (CPUID's x64 driver, unchanged) | sensors of the virtual machine: memory, SMART of the disks, speeds; About says "Driver version 166" |

A virtual machine has no temperature sensors, fans or voltages of its own: how a driver does on real hardware has not been seen.

CrystalDiskInfo has no driver; it asks Windows' own disk drivers (ATA and SCSI pass-through, SMART), whose structures are converted.

Not tried: NT 3.5, NT 4.0, 2000 with other HALs, XP without PAE or
with other HALs, 95, ME, a real machine.

## PSE36NT (memory above 4 GB as a disk)
1. REX64.SYS takes no memory above 4 GB by itself: its own pages come from Windows and are
   below 4 GB on a system without PAE; on a PAE system Windows gives them out. It has no code that
   maps a physical address Windows has not given it.
2. PSE36NT writes a page directory entry of its own only inside its own transfer with interrupts
   off; REX64.SYS changes tables only of its own and switches only with interrupts off. CR4.PSE is
   left as found. So the two do not meet on one processor in between.
3. For x64 programs that shall use memory above 4 GB later: `docs/PSE36X64.patch`, a proposal
   for PSE36NT (not applied to that project): the setting `X64MB` keeps so many MB out of its disks, and
   `IOCTL_PSE36_QUERY_FREE` on a handle of `\\.\X:` or `\Device\PSE36Disk0` answers "from - to is free".
   A PSE36NT that does not know the code answers STATUS_INVALID_DEVICE_REQUEST: nothing above 4 GB is used then.
4. The patch compiles for both targets (NT, 2KXP32). It has not been run, and REX64.SYS does not ask yet.

## OpenGL
SYSTEM64\OPENGL32.DLL is Mesa 24.3.3 in the 64-bit build of mesa-dist-win (`tools/mkgl64.sh`; not in the repository): llvmpipe
draws in x64 code on the processors, only the finished picture goes to the 32-bit GDI. ChoosePixelFormat, SetPixelFormat, SwapBuffers ... of
GDI32.DLL lead there, as on x64 Windows. A graphics card is not used. In QEMU with `-cpu max` leave out AVX (`avx=off,avx2=off`).

## Internet, TLS, certificates
WININET, WINHTTP, URLMON, CRYPT32, WINTRUST, SECUR32, BCRYPT ... of SYSTEM64 lead to REXNET.DLL, the same code as for 32-bit programs
(docs of the network layer) as 64-bit code (`tools/mknet.sh`). It takes proxy and root certificates from Windows' own settings and adds
Mozilla's list of roots. Test NCTEST: 43 right, 0 wrong on XP; damaged or foreign certificates are refused. WinHTTP through a proxy has not been seen.

## Windows 98: the interpreter
Seen on Windows 98 (first edition, 256 MB, 16 colours, QEMU): HELLO64; TEST64 15 of 16 (writing to address 0 is no fault there, for a 32-bit
program neither); NT64 78 of 90; 7-Zip 23.01 x64 (`7z a` of a file, File Manager with a folder's list); Notepad++ 8.6.9 x64, text typed. `7z t` of an archive packed there says "Everything is Ok" and the three
unpacked files are the same as the originals (FC). Set up by REXSETUP /S, started by REXLDR.EXE, REXLDR.COM, CreateProcess and ShellExecuteEx of a
program that runs with RetroExtender, taken away by REXUNINS. A double click in Windows' own Explorer goes to Windows, as for every program that
was not started with RetroExtender: it says that this is no program for it.
Speed of the interpreter, measured with short loops: about 170 million instructions per second of processor time on a 2.3 GHz Xeon (under Wine),
that is about 13 clock cycles for one; 3 million in this virtual machine. A program of today starts in seconds or minutes, not at once; what
computes for long (packing, films) is not practical on a computer of that time. 95 and ME: not tried. REXSETUP installs REX64 there without the driver, the host for
x64 drivers and OpenGL (8.4 MB instead of 61); REXLDR and programs that RetroExtender runs (CreateProcess, ShellExecute) start x64 programs.
What is different from NT:
* 9x finds resources (icons, menus, dialogs, texts) only in modules that it has loaded itself. The small 32-bit DLL with a copy of a module's
  resources, which NT gets as memory, is a file in the TEMP folder there (`R64*.TMP`); it goes when the program ends, or at the next start.
* Addresses from 2 to 3 GB are real memory (views of files, bitmaps); the heap's blocks begin at multiples of 4.
* 32-bit answers of the W functions come from REXUNI: text is what the ANSI code page can say.
* Refused, NT has them: names and kinds of objects, sections of the native API (NtMapViewOfSection, NtOpenDirectoryObject, NtQueryObject),
  access lists, GetProcessMemoryInfo, drivers of x64 programs.
* Memory: a process has 2 GB of addresses as on NT; what an x64 program may only reserve on NT costs address space here too. Each thread
  has a 32-bit and a 64-bit stack.

## Windows 95 / 98 / ME: REX64.VXD
First step: written, seen on Windows 98 (first edition, 256 MB, QEMU with `-cpu core2duo`) only, and used only when the environment has
`REX64_VXD=1`; otherwise the interpreter runs, on every processor. 95, ME and real computers: not tried.

What was seen with it: HELLO64, TEST64 17 of 17 (also for 50 seconds while a DOS box lists folders, in a window and in full screen), NT64 78 of
90 (the same as with the interpreter), 7-Zip 23.01 (packing 2.8 MB with -mx5 in 15 seconds, `t`, `b`), its File Manager, Notepad++ 8.6.9, three such programs
at once, 24 programs ended by TerminateProcess in the middle of x64 code: free memory afterwards the same. WINSIMD's VxD was loaded all the time.

`sys/r64vxd.c` includes `sys/r64sys.c`: tables, block and switch are the same source; `sys/r64vxd.h` has the services of VMM. What came out differently
from the design below, which is kept as it was written:
* The driver compares, before each entry into x64 code and with interrupts off, the entry of every page it holds with Windows' own table (VMM shows
  its tables from FF800000h on). Without that TEST64 fell: KERNEL32 gives pages of its heaps and thread stacks back, and nothing of
  that can be watched on 9x. Nothing has to be dropped at DeleteObject and the like then. The price grows with the pages held; not measured.
* The switch loads our GDT after our IDT there as well, so for a few instructions a non-maskable interrupt would find a wrong selector. On these systems
  that is a memory error, which ends them anyway.
* The way back ends with a far return, because flat code has the selector 28h there, not 08h.
* A page that is gone when it is unlocked is left alone; whether VMM keeps something of it is not known (24 ended programs cost nothing visible).

### The design, as it was before
The interpreter needs no driver; this is about running x64 code on the processor itself.

**What stays as it is.** `r64sw.asm`: the switch asks nothing of Windows. It wants ring 0, interrupts off, one block of 8 pages
that is locked and whose physical address is known, and it gives every register back. REX64.EXE's side of it (`r64drv.c`: enter
with a RUNCTX, look at the vector that comes back) stays too.

**What each part of REX64.SYS becomes**

| REX64.SYS (NT) | REX64.VXD (VMM) |
|---|---|
| IRP_MJ_DEVICE_CONTROL | W32_DEVICEIOCONTROL from VWIN32: ESI = DIOCPARAMS, buffers are the calling process's and can be used at once. Loaded with `CreateFile("\\\\.\\REX64.VXD", ..., FILE_FLAG_DELETE_ON_CLOSE)`, gone with the last handle |
| MmAllocateContiguousMemory | `_PageAllocate(8, PG_SYS, 0, 0, 0, FFFFFh, &phys, PAGECONTIG + PAGEFIXED + PAGEUSEALIGN)`: linear and physical address |
| MmProbeAndLockPages, MmGetPhysicalAddress | `_LinPageLock` (it may block: only before the switch, never on the way back), then `_CopyPageTable` for the physical pages. Addresses from 2 to 3 GB (KERNEL32, shared memory) can go into the tables in the same way: many answers of Windows 9x are pointers into them |
| MmUnlockPages | `_LinPageUnLock` |
| `KeRaiseIrql`, one block for each processor | one block; VMM runs on one processor and does not switch threads inside a VxD that asks for nothing |
| hooks of NtFreeVirtualMemory ... in REX64.EXE | there is no NTDLL below KERNEL32: REX64.EXE's own calls of VirtualFree, UnmapViewOfFile, HeapFree of large blocks are known, the rest (GDI's DIB sections, stacks of threads that end) is not. Locked pages stay valid memory until the driver lets go of them, so the danger is an old picture, not a crash; the list of pages is dropped at every CreateDIBSection, DeleteObject and thread end |

**The switch itself: three differences.**
1. *Selectors.* The way in loads our IDT first and trusts that selector 08h is flat code in Windows' GDT. In VMM's GDT flat ring 0
   code is 28h and data 30h, and 08h is something else. Order there: our GDT first (its entry 28h is flat code as well, so an NMI
   between the two instructions still ends in VMM's handler), then our IDT, whose gates name 28h. On the way back the reverse.
2. *Paging.* VMM uses plain 32-bit paging, never PAE: the 32-bit tables of the way take the form that is there for NT 3.1
   already (`T32` without PAE). CR4.PSE and PGE as found.
3. *No SYSENTER, no EFER in use* before us: both are put back as zero. The test for CPUID leaf 80000001h stays.

**Interrupts while x64 code runs.** The same rule as on NT: every vector ends the x64 code, the 32-bit world is put back, and then
the VxD does `sti; int n` with the vector that came. VPICD has the 8259s at 50h to 5Fh, so `int 50h` to `int 5Fh` run VMM's own first
level handlers with a ring 0 frame, exactly what they see when a device interrupts a VxD. EOI, virtual interrupts and "someone else is
to run now" are VMM's business.

**V86 mode and 16-bit parts.** They do not know of us. An interrupt that a DOS box or a 16-bit driver handles is simulated by VMM into
the VM (nested execution) in the course of that `int n`: at that time the processor is in Windows' own 32-bit state, x64 state lies in the
RUNCTX of the thread. Long mode has no V86 mode, so *no* VMM code may run inside it, and none does. Two consequences:
* VMM decides about the next thread when it goes back to ring 3, not inside a VxD. So the VxD leaves DeviceIoControl after every
  hardware interrupt (after each on NT it goes on in the driver). REX64.EXE comes straight back; the price is one round trip through
  VWIN32 for each interrupt, about 100 to 1000 in a second.
* Win16Mutex is never held across the switch: x64 code is entered from REX64.EXE's own code only. A callback from USER into the
  program (window procedure, hook) does run with it held, as every 32-bit window procedure does.

**Coprocessor, MMX, XMM.** The block saves and restores the whole FXSAVE area with CR0.TS and EM cleared for that time, so VMCPD's
idea of who owns the coprocessor stays true. What WINSIMD's VxD teaches:
* CR4.OSFXSR / OSXMMEXCPT cannot be taken for granted before 98 SE: they are switched on for the way and put back, never left on (on 95
  nobody would save the XMM registers of 32-bit programs then; with WINSIMD its guard does that).
* FXSAVE's area has to be aligned to 16 bytes also when it comes from VMM's heap (its test results have a protection error from exactly that).
* The gate for vector 7 belongs to WINSIMD's guard (TS set, saves at the first use). With TS restored as found the guard sees nothing of us.
* A VxD needs `verP`, `Rsv1` ... in its descriptor block, or 95 says LoadFailed; it must not call a VMM service at Sys_Critical_Init.
  WINSIMD's sources are GPL-3 (its LICENSE file; what stood here before, GPL-2.0, was wrong): nothing of them is taken, its build tools
  neither. Open Watcom's linker writes the LE file (`format windows vxd`).

**What the VxD must refuse:** a processor without long mode; CR4.PAE found set (somebody else changed the paging); a second open at the
same time as the first enters (no nesting).  Memory: at most half of the physical memory is locked, as on NT.

**What comes first, and is larger than the VxD:** REX64.EXE itself on Windows 9x. NTDLL.DLL there has a handful of functions, the W
functions of USER32, GDI32 and KERNEL32 answer "not implemented" (RetroExtender's REXUNI has them), VirtualAlloc cannot give addresses
that one asks for above 2 GB, and there is no AddVectoredExceptionHandler. The interpreter is the test for all of that; only when
programs run with it is the VxD worth writing. Order: interpreter with HELLO64, NT64, 7-Zip, Notepad++; the VxD with HELLO64 and STATE32
beside a DOS box that plays sound; then the rest.

**How it would be tested:** STATE32 (registers, FPU, MMX, XMM, segments, debug registers) before, beside and after x64 programs, a DOS box
with a timer of its own, a 16-bit program, the floppy (DMA and IRQ 6), WINSIMD loaded and not loaded, 95 and 98 SE and ME; QEMU's TCG and, as
soon as there is one, a real machine: TLB faults do not show in TCG.

## Set-ups of x64 programs

The set-up of an x64 program is a 32-bit program. It asks whether Windows is a 64-bit one and stops, although REX64 runs what it brings.
RetroExtender's answer stays "no" for every program except one: a set-up that brings an x64 program, when the folder REX64 is there and the
user says so (`src/shim/shimapi530.c`).

- Profile key `X64=yes|no|ask`, the page "RetroExtender Compatibility", `REXCFG setup.exe /X64=yes`. Without the key: ask.
- Asked is once, and only when the name of the set-up has `win64`, `x64`, `amd64` ... in it, or it was unpacked into the folder for temporary
  files with an x64 program beside it or one folder below. A set-up that was told to be silent (`/S`, `/quiet` ...) is not asked for: no.
- The answer holds for what the set-up starts. A program that removes another (`unins*.exe`, `helper.exe`) and has an x64 program beside it or
  one folder above gets yes.
- With yes these agree: `IsWow64Process`, `IsWow64Process2`, `GetNativeSystemInfo`, `IsOS(OS_WOW6432)` (NSIS: without it the set-up wrote nothing
  into the registry), `GetSystemWow64Directory` (the system folder), `Wow64Disable/Revert/EnableWow64FsRedirection` (nothing is redirected), the
  variables `PROCESSOR_ARCHITEW6432`, `ProgramW6432`, `ProgramFiles(x86)`. There is one registry and one "Program Files", for the set-up and for the
  x64 program in REX64: `KEY_WOW64_64KEY` and `KEY_WOW64_32KEY` are taken and change nothing.
- Links the set-up makes to x64 programs start REXLDR with the program, which gives it to REX64. Their icon is an .ICO in `ICONS\`: Explorer of
  Windows 2000 finds none in an x64 file. The set-up and its uninstaller read the target and the arguments they wrote.

Seen: Firefox 164.0a1 x64 (e3k's build for Windows XP), its own set-up on 2000 SP4: question, pages, files, icon on the desktop, started from the last
page. With a shortened copy of it (without xul.dll) on 2000 SP4 and XP SP3: registry entries, start from the icon (XP), uninstaller: links and
entries gone. Not seen: Windows Installer packages for x64 (`Template` x64), Inno Setup, NT 3.x, 4.0 and 9x with a real set-up.

## Sandbox
What a browser (or any program) sets up to lock its own processes in. A call says yes only where the thing is enforced; everything else is
refused, and the trace names it. Each line was tested with a program that asks for the protection and then tries what is forbidden
(src/rex64/test: mitt64, ilt64, sbxt64, uit64, job64); "seen" columns only, nothing is taken from one system for another.

NT 4.0 and ME: not tested, no machine for it here.

**K**: Windows' kernel or the page tables of REX64.SYS enforce it. **R**: REX64 enforces it in the process of the x64 program. **-**: refused.

| | NT 3.1 | NT 3.51 | 2000 (without a service pack, and SP4) | XP SP3 | 95, 98 |
|---|---|---|---|---|---|
| Restricted token, groups without use, restricting SIDs | - | - | K | K | - |
| Privileges taken away for good | - | - | K + R (2000 only switches them off, REX64 keeps them off) | K | - |
| Window station and desktop of its own | - | K | K | K | - |
| Job: at most one process | R | R | K | K | R (98) |
| Job: ends with its last handle, or with the program that has it | R | not tested (waits do not end on that test machine, without REX too) | R (helper) | K | R (98) |
| Job: time, memory, more than one process | - | - | K | K | - |
| Job: clipboard, system parameters, display, desktops, shutdown | R | R | R | R | - |
| Job: windows and atoms of others | R | R | K (then with all limits of the line above) | K (the same) | - |
| Integrity levels: no writing upwards (files, registry, objects, processes, windows) | R | R | R, the token below it K | R, the token below it K | - |
| Data does not run (DEP) | K, interpreter R | K | K, interpreter R | K, interpreter R | - |
| Images and memory at changing addresses (ASLR) | R | R | R | R | R |
| No code at run time | R | R | R | R | R |
| Handles are checked | R | R | R | R | R |
| No user interface (USER32, GDI32) | R | R | R | R | R |
| No FSCTL | R | R | R | R | R |
| Only DLLs of the system ("signatures") | R | R | R | R | - |
| No extension points (hooks, input methods, network providers of others) | R | R | R | R | - |
| Only fonts of Windows | R | R | R | R | R |
| Images: not from other computers, not from low integrity, SYSTEM64 first | R | R | R | R | R |
| No child processes | R | R | R | R | R |
| A damaged heap ends the program | R | R | R | R | R |
| Control flow guard, shadow stacks (CET), side channels, high entropy, system call filter, payload restrictions | - | - | - | - | - |

NT 3.5, 4.0 and ME: not tested. A processor without NX: no DEP.

**32-bit programs under RetroExtender** (src/test/job32.c, 0 wrong on NT 3.1, 98, 2000 SP4 and XP SP3; other systems not tested):

| | NT 3.1, 98 | 2000 SP4 | XP SP3 |
|---|---|---|---|
| Job: ends with its last handle, also when the program is ended by force | helper | helper | K |
| Job: at most one process | programs under RetroExtender only | K | K |
| Job: time, memory, more than one process, user interface | refused | K | K |
| A privilege taken away for good | in the process itself | in the process itself (elsewhere only switched off) | K |
| The SID of the logon session (class 28) | NT 3.1 yes, 98 refused | yes | yes |

"Helper" is REXLDR /JOBEND (src/common/rexjob.h): it counts the handles the kernel has of the job, four times a second, and ends the processes
when its own is the last. On Windows 9x nobody tells the number; a job whose handle was given to another process ends there with the program
that made it. x64 programs on 2000 use the same helper. A program that such a job's process starts belongs to the job only where the kernel has jobs.

**What R is worth.** An x64 program reaches Windows only through REX64, so R stops every call it makes, and mistakes and ordinary malicious
calls with it. But REX64.EXE lies in the same process, in memory the program can write to. Somebody who has already taken over the program
completely (a flaw in it that lets him write anywhere) can also change REX64 there and go round everything marked R. Only K holds against
him. On 2000 and XP that is the restricted token, the job and the desktop, and they are what a browser's sandbox rests on; on NT 3.1 and 98
nothing of it is left then. 64-bit Windows 10 enforces all these lines in its kernel.

* "Only DLLs of the system" is stricter than Microsoft's: SYSTEM64, Windows' SYSTEM32 and RetroExtender's folder; a DLL that Microsoft has
  signed and that lies elsewhere is refused.
* Limits on the user interface: Windows 2000 and XP take away the windows of all other programs with ANY of them (measured, all eight).
  A browser that limits only the clipboard of its drawing process then draws nothing. So these six are REX64's (src/common/rexuilim.h). A
  32-bit program put into such a job gets the kernel's limits, windows and all.
* No extension points and "signatures" at the start of a process are refused while AppInit_DLLs is set: those DLLs come before REX64.
* KERNEL32 asks a function that a sandbox has put in front of NTDLL's NtCreateFile, NtOpenFile, NtQueryAttributesFile ..., as 64-bit
  Windows does (dll/files.c). FindFirstFile and LoadLibrary do not yet.
* Not done: labels by SetFileSecurity and SetNamedSecurityInfo; 32-bit programs (REXSHIM) - this table is about x64 programs.

## Known limits
* The processor needs CPUID, a coprocessor and CMPXCHG8B (Pentium); on an older one REX64.EXE says so and ends. (The message has not been seen.)
* COM within the program: its own classes, WINDOWSCODECS.DLL (pictures; Wine 11.0's), x64 DLLs that are registered. The classes of 32-bit
  Windows and servers in other processes are "not registered" for x64 programs. No drag and drop, no running object table.
* Visual styles on XP: the controls of USER32 (buttons, fields, boxes); the common controls are drawn in the classic way.
* Hooks and templates of common dialogs are left out; global hooks are refused.
* GetThreadContext and debugging are refused (`!`). Thread pools and fibres are own 64-bit code; tested on XP (TP64), not on other systems.
* No Uniscribe (USP10) before Windows 2000: refused with E_NOTIMPL, except ScriptItemize and ScriptBreak in a simple form. XMLLITE and WINSCARD are missing.
* Direct3D 11 for x64 programs is refused.
* Exceptions of SSE arithmetic are not reported by the interpreter; denormal results may be off by one unit in the last place.
