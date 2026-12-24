# RetroExtender - where the work stands, and what comes next

Written 24 December 2026 for the next session (Monday, 28 December 2026).
by ages2001

## Where everything lies

| What | Where |
|------|-------|
| Source, docs, bin of 1.0-prerelease1 | branch `retroextender` of the backup repository, commit f8825c05 or later |
| Unfinished work of the four workers (not built, not reviewed) | branches `retroextender-save-os`, `-games`, `-apps`, `-uwp` |
| Scripts, notes, pictures, small tests | branch `retroextender-work` (this one) |
| Virtual machines (27 GB), downloads | only in the work environment, `/home/claude/vm`, `/home/claude/dl`; not in the repository (size, and Microsoft's files) |

If the environment is new: clone the branches above; `sr/BRIEF.md` explains
the test machines, `sr/vm.py` runs them, `sr/collect.py` makes this branch.
The virtual machines then have to be installed again from the user's images.

Package: `REX_VERSION=1.0-prereleaseN bash tools/mkrelease.sh OUT.zip` after
`bash build/build.sh all`, `tools/verify_build.py`, `tools/checkconv.py` and a
run of the package's own SETUP on NT 3.1.

## First on Monday

1. Merge what the workers left (review first), build, short check.
2. Visual C# 2008: look at the editor's edge once more (TransparentBlt), then
   Toolbox, Options, Help, "New Project" (groups of templates, black buttons),
   short text in the Properties box, IntelliSense's tip window.
3. Java's own set-ups: 1.4.2 to the end, then 5, 6, 7, 8 and later (.exe, .msi).
4. VS Code: F5 and tasks.
5. Notepad of Windows 11: typing, menus, files; Paint and other Store programs.
6. REXSTORE: a Store client of our own (search, details, get; free x86
   packages from Microsoft's servers; the system reported as Windows 10 22H2,
   build 19045, x86; encrypted packages are shown, not opened).
7. The newest Office (Click-to-Run, x86, from officecdn.microsoft.com; version
   16.0.12527.22286 was offered, 1.4 GB stream, Word alone first); 2007 SP3.

## New wishes of 24 December

### A. Set-up like InstallShield (REXSETUP)
A wizard on every system from NT 3.1 on, drawn by our own code:
- coloured picture at the left (Welcome, Finish), banner with icon on the pages;
- pages: Welcome, Licence (GPL-2, "I accept"), Folder, Components, Ready,
  Progress (file name, bar), Finish ("Restart now / later", "Start
  RetroExtender", "Show the manual");
- Back / Next / Cancel with a question; keyboard; 16 colours and more;
- components: RetroExtender, 64-bit support (optional, B), sample tools, manual;
- run again: Modify / Repair / Remove; uninstaller with the same look;
- Program Manager group on NT 3.x, Desktop icon and Add/Remove elsewhere;
- /S stays silent.

### B. x64 programs on 32-bit Windows (optional component)
Name: folder `SYSTEM64` in RetroExtender's own folder, component "REX64"
(REX64.SYS, REX64.EXE).  Not WOW32 (NT's 16-bit layer has WOW32.DLL) and not
SysWOW64 (on 64-bit Windows that folder holds the 32-bit files).
Idea: the processor runs the x64 code itself, no translation.
- REX64.SYS: checks CPUID for long mode; own page tables (4 levels), GDT, IDT,
  TSS on a page mapped at the same address in both worlds; switches the
  processor 32-bit -> long mode, runs the program's code in ring 3, and goes
  back for each interrupt, exception and system call.
- Interrupts of the hardware are given back to Windows by raising the same
  vector after the switch back.
- 64-bit NTDLL / KERNEL32 / USER32 / GDI32 ... of our own (base: REXSHIM x64
  and the x64 runtime DLLs there are), which hand their calls to a 32-bit
  helper: structures and handles translated, memory above 4 GB by copying.
- First steps: (1) switch there and back in QEMU (qemu-system-x86_64) on XP and
  NT 3.1; (2) a function that adds numbers in ring 3; (3) exceptions and
  interrupts under load; (4) console "hello" through our NTDLL; (5) window;
  (6) threads, SMP; (7) 7-Zip x64, then larger programs.
- Open risks: NMI and SMM while in long mode, more than one processor, HALs,
  Windows 9x (VxD instead of a driver), limit of physical memory a 32-bit
  Windows gives to a driver.  Kernel drivers of x64 programs are out.

- REQUIREMENT (user, 24 December): it has to work with EVERY HAL, with one
  processor or several.  No HAL is asked for its name and none is patched:
  the driver only uses what is the same everywhere (the vector that came, the
  processor's own registers, Windows' own IDT).  What that means:
  - all 256 vectors in the long mode IDT; the vector that came is raised again
    after the switch back and Windows' own handler sends the EOI (to the 8259
    or the local APIC), REX64.SYS never does; CR8 / the task priority stays as
    the HAL set it;
  - page tables' root, GDT, IDT, TSS and stack for each processor; CR0, CR3,
    CR4 and EFER are per processor, so the others stay in 32-bit mode;
  - a thread may go on on another processor: the state is loaded anew at each
    entry; global pages are flushed (CR4.PGE) at each switch;
  - IPIs (TLB flush, freeze) are interrupts like the others: the sender waits
    until the switch back, so that has to be short;
  - NMI in the few instructions of the switch: a handler that is valid in both
    modes, or the machine resets.
  To be tried, each with a 64-bit program under load (timer, disk, network,
  keyboard) and with the 32-bit side working at the same time:

  | HAL | Interrupts | Processors | Systems |
  |-----|-----------|------------|---------|
  | Standard PC (HAL.DLL, HALX86) | 8259 | 1 | NT 3.1 - XP |
  | MPS uniprocessor (HALAPIC) | APIC | 1 | NT 4.0, 2000, XP |
  | MPS multiprocessor (HALMPS; the user's halmps on NT 3.1) | APIC | 1, 2, 4 | NT 3.1 - XP |
  | ACPI PC (HALACPI) | 8259 | 1 | 2000, XP |
  | ACPI uniprocessor (HALAACPI) | APIC | 1 | 2000, XP |
  | ACPI multiprocessor (HALMACPI) | APIC | 1, 2, 4 | 2000, XP |
  | Other makers' HALs (EISA / MCA, Compaq, ...) | own | 1 and more | as far as a machine for them can be had |
  | none: Windows 95, 98, ME (VxD instead of a driver) | 8259 | 1 | 95, 98, ME |

  Multiprocessor kernels on one processor and PAE kernels (2000, XP) are part
  of the list.  A combination that is not seen working is refused by the
  component with a clear message, never by a crash; the 32-bit part of
  RetroExtender goes on as before.

- PAE and memory above 4 GB (asked by the user, 24 December):
  - 2000 and XP have a PAE kernel of their own (NTKRNLPA.EXE); its licence
    limit is the business of the user's NTCPUPAE, not of RetroExtender.
  - NT 3.1 - 4.0, 95, 98, ME: entries of 4 bytes are built into the memory
    manager, the HAL and drivers.  PAE for the whole system would mean a new
    memory manager: not planned.
  - 64-bit programs need none of it: long mode has page tables of its own with
    entries of 8 bytes.  REX64.SYS switches CR4.PAE on with long mode and off
    again before Windows goes on.  So such a program can use memory above
    4 GB even on NT 3.1, which does not see that memory itself.
  - To be solved: which memory above 4 GB there is (memory map of the BIOS;
    see how PSE36NT finds it); sharing it with PSE36NT's disk X: (one of the
    two asks the other, neither takes what the other has); a kernel that runs
    with PAE already (2000, XP: the memory belongs to Windows there).
  - Later, maybe: AWE (AllocateUserPhysicalPages, MapUserPhysicalPages) for
    32-bit programs on systems without PAE, with 4 MB pages by PSE-36.

### C. Programs and games added
- WordPad and programs like it (Write, Jarte, AbiWord, RichEdit-based ones).
- GTA IV (32-bit, Direct3D 9): the user has to supply his own files.
- GTA V (64-bit only): needs B on 32-bit systems, else XP x64; own files and
  own account; no change of its protection or anti-cheat; a graphics driver
  with Direct3D 10 / 11 for the old system is needed for a playable speed.

## Further open work
See STATUS.TXT, section B, of the branch `retroextender`, and `sr/LANGS.md` for
the list of programs, languages, IDEs, browsers, engines, emulators.

Notes for the common layer:
- MSVCRT.DLL: Wine 11's in place of ReactOS's (writes ccs=UTF-8 files right).
- COMCTL32: move to Wine 11's version 6 and add groups to the list view.
- Classes AutoComplete, ACLMulti, ACListISF; HTML engine (Wine MSHTML + Gecko)
  as an optional package.
- Real use of FindActCtxSectionGuid / StringW, QueryActCtxW,
  ExpandEnvironmentStringsForUser, GetFileMUIPath (generated stand-ins now).
- .NET 4.8: native images, System.Transactions, repeat with the final build;
  .NET and WPF on the systems other than NT 3.1.
- Group "Uninstall" is the selected icon after the set-up on NT 3.x: the first
  icon should be.

## Rules that stay
- Programs are analysed, never edited; REX does all patching, in the common layer.
- Nothing is said to work before it was seen on a machine.
- No cracks, no circumvention of licence checks, encryption or anti-cheat; no
  account data typed in.
- BIOS and ROM files, product keys, Microsoft's Segoe fonts and WINVBE never go
  into a repository or a package.
