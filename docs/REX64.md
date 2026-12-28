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
* **Processor with long mode:** REX64.EXE installs REX64.SYS as a service (needs an
  administrator the first time) and the program's code runs directly.
* **Without it, without the driver, or with `/I`:** the interpreter (`r64cpu.c`). It is plain
  i586 code, needs CPUID and CMPXCHG8B, no SSE. A program sees the same system; only CPUID
  tells another processor, and it is slower (about 50 times in the tests).

`REX64_TRACE=file` says which engine runs, `REX64_LEVEL=2` (calls) and `3` (results), `REX64_WATCH=1`
what each thread does every 10 seconds.

## Memory
The program lives in REX64.EXE's process. Below 4 GB its addresses are the process's own, so
pointers go to Windows as they are. Images that can be moved are loaded below 2 GB; one without
relocations and a base above 4 GB gets a *window*: a piece of the process that the program sees
at its own address (HELLO64.EXE of the tests at 140000000h). All of it is limited by the 2 GB of a
32-bit process. Memory above 4 GB (see PSE36NT) is not used yet.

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

## Seen (QEMU 8.2.2, TCG; no real machine yet)
| System | HAL | Processors | Engine | What |
|---|---|---|---|---|
| NT 3.1 | Standard PC (8259) | 1 | direct | TEST64, 7-Zip 23.01 x64 (7z, File Manager), PuTTY x64; Notepad++ 8.6.9 x64 with the restriction in STATUS |
| NT 3.1 | Standard PC | 1, Core Duo | interpreter | HELLO64, 7z (unpack, SHA-256), Notepad++ (drawn, slow) |
| XP SP3 x86, PAE kernel | ACPI multiprocessor (APIC) | 1 | direct | TEST64, 7z, File Manager, Notepad++ 8.6.9 |
| XP SP3 x86, PAE kernel | ACPI multiprocessor (APIC) | 2 | direct | TEST64 (8 threads, locks, exceptions) under disk load |
| XP SP3 x86 | ACPI multiprocessor | 1, Core Duo | interpreter | HELLO64 |

Not tried: NT 3.5 - 4.0, 2000, the other HALs, 95 / 98 / ME, a real machine.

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

## Known limits
* No COM servers for x64 programs (CoCreateInstance: "not registered"), no drag and drop, no visual styles.
* Hooks and templates of common dialogs are left out; global hooks are refused.
* GetThreadContext, debugging, thread pools, fibers, ReadDirectoryChanges ... are refused (`!`).
* Exceptions of SSE arithmetic are not reported by the interpreter; denormal results may be off by one unit in the last place.
