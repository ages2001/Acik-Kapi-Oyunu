# RetroExtender - where the work stands (28 December 2026, 20:55)

- Everything reviewed is in branch `retroextender` of the backup (wk-me): full build and verify clean at 20:10, later merges built.
- STATUS.TXT in it is the list of what was seen, what is open, what is missing; CHANGELOG.md "1.0" the changes since prerelease1.
- Five workers (os, apps, usb, x64, lang): task lists out/NAME/TASK5.md, rules sr/BRIEF.md (last part), notes out/NAME/STATUS.md.
- Package: `bash tools/mkgecko.sh; bash tools/mkgl64.sh; bash build/build.sh all; REX_VERSION=1.0 bash tools/mkrelease.sh OUT.zip` (237 MB),
  then its own SETUP on a clean NT 3.1: the first start of a program right after the installation, too (7-Zip's set-up found a fault that way).
- The user's answers of today: REXK may answer yes for SeLoadDriverPrivilege on NT 3.1 for administrators; five workers.

# Older notes: 24 December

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

- PAE and memory above 4 GB (decided by the user, 24 December):
  - No PAE for systems that have none (NT 3.1 - 4.0, 95, 98, ME): dropped.
    PSE36NT does that work there.  No AWE of our own either.
  - Systems with a PAE kernel (2000, XP, NTKRNLPA.EXE) ARE supported:
    REX64.SYS has to work with CR4.PAE on (page tables of 8 byte entries, CR3
    with 4 top entries, NX in EFER) as well as off, and finds out which from
    CR4 of the running system, not from the /PAE switch.  Memory above 4 GB
    belongs to Windows there and is only asked for from Windows.
  - 64-bit programs may use memory above 4 GB on every system through the
    page tables of long mode: wanted.
  - It must never collide with PSE36NT:
    1. REX64.SYS takes no memory above 4 GB by itself.  Is PSE36NT there (its
       service, also when it starts later), its range is left alone as a whole.
    2. Shared use only by agreement: PSE36NT is told by its own setting to
       leave a part, and answers a control code with "from - to is free".  An
       older PSE36NT that does not know the code: nothing above 4 GB for x64.
    3. The other way round: what REX64.SYS holds is entered in one place
       (named object plus registry) that PSE36NT looks at before it starts.
    4. Without room above 4 GB x64 programs run with memory below it, and with
       Windows' paging files (also those on PSE36NT's disk X:).
    5. PSE36NT refuses PAE kernels, so the two cases never meet on one system.
    6. CR4.PSE and the PAT are left as they were found at each switch back.
    Test: a pattern written over all of X: while an x64 program fills its
    memory, then compared, on NT 3.1, 4.0 and 2000.
  - The source of PSE36NT is here now, and its development is ours since
    29 December: /home/claude/keep/pse36nt (backup branch dev-pse36nt).  Its
    next version, 1.1, gets points 2 and 3: a setting for the part it leaves,
    the control code, the look at what REX64.SYS holds.  The copyright and
    version texts are already those of the RDC in its source; the binaries of
    1.0 still say ages2001 until 1.1 is built (and signed where it applies).
  - WINSIMD is ours too: /home/claude/keep/winsimd14 (dev-winsimd).  Next
    build: version resources with the RDC's name, the driver for XP x64
    signed.  Its LICENSE is GPL version 3, the user's rule is GPL-2.0: ask.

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

## Added 28 December (14:04 - 14:27)
- Blox7 / Studio7: right after Chrome (apps agent). Run only.
- Drivers that programs bring with them: x86 through REXK (usb agent), x64 through a driver host in REX64 (x64 agent).
- OpenGL: llvmpipe (Mesa 24.3.3, tools/mkgl3.sh) instead of softpipe; REX's OpenGL on every system without a hardware ICD; 64-bit OPENGL32 in SYSTEM64; batching bridge to a 32-bit ICD (GPUWIN / Velocity) for x64 programs; Vulkan (lavapipe) later.
- Chat programs: Discord (official x86 / x64), Rust-based clients (Dorion, oxicord and others), Vesktop, Legcord, Abaddon, Ripcord, discordo; Telegram, Signal, WhatsApp, Slack, Teams, Element, Mattermost, Mumble, TeamSpeak, Zoom. No account data typed in: stop at the log-in page; tell the user that Discord does not allow third-party clients in its terms.

### D. Windows' own set-up started from an old Windows (user, 28 Dec 23:33) - nothing tried yet
1. XP and 2000: setup.exe of Windows 7 and Windows 10 (x86) through REX, "Custom" (clean) installation, up to the restart and through it.
2. The same from NT 4.0 and NT 3.x.
3. x64 media (Windows 10 x64, Windows 11) through REX64: clean installation only.
4. XP to Windows 10 x86 keeping programs: an experiment on a copy of a disk, no promise.
Not possible: a 32-bit Windows (NT 3.1 ...) to Windows 11 keeping programs (Microsoft's set-up does not go from 32 to 64 bits).
Needs: Microsoft's own evaluation media (no keys), some GB of free disk space on the host.

### E. x64 programs on Windows 95 / 98 / ME (user, 29 Dec 00:14)
1. REX64's interpreter (no driver) on 98: memory, threads, exceptions, SYSTEM64 on REXSHIM's functions instead of NT's own; own tests, then 7-Zip and Notepad++ x64.
2. A VxD (REX64.VXD) that does what REX64.SYS does on NT: to long mode and back, interrupts handed to Windows in its own mode; one processor.
3. Limits to state: address space 2 GB shared with 16-bit parts, RAM of 9x, one processor.

## New wishes of 29 December (afternoon)

- All repairs and features for ALL systems, not only 2000 and XP.
- The sandboxes of browsers in full (restricted tokens, jobs, desktops,
  integrity levels, mitigations), really enforced, on every system as far as
  it goes; x64 programs first, then the same code for 32-bit programs.
- "Media playback and sandboxing" together (user, 15:43): sound and video in
  the browsers WITH their sandbox on (their media and utility processes):
  H.264/AAC, VP9/AV1/Opus, WebM and MP4, in Firefox 115, Firefox newest,
  Chrome newest, x86 and x64; also media players.  Seen means: a picture that
  moves, sound that is written by the sound card of the test machine.
- Firefox 115 ESR opens URLs and Settings (tester matthewbs10).
- Office 2010, the newest Office, download managers (APPLIST.TXT).
- PSE36NT 1.1 and WINSIMD: RDC's name everywhere, signing where it applies.

## 29 Dec, 17:57 (user): Explorers of later Windows on older ones, with themes
- "Listeye 98, 2000, XP, Vista, 7, 8.x, 10, 11 explorer'larini da ekle daha eski OS'lar icin. NT4'te yaptiginin daha iyisini yap. Temalari da unutma."
- EXPLORER.EXE + SHELL32/SHDOCVW/BROWSEUI/COMCTL32/UXTHEME ... of Windows 98, 2000, XP, Vista, 7, 8.x, 10 and 11 as shell on the systems before each; better than NT 4.0's Explorer on NT 3.1 (taskbar, Start menu, desktop, folder windows, tray, clock, drag and drop, properties, all pictures).
- Themes: classic colour schemes, .THEME files, visual styles (.MSSTYLES: Luna, Aero, 8.x, 10, 11) through REX's own UXTHEME; title bars and frames of other programs' windows too.
- Files only from the user's own Windows installations (VM to VM; Vista and later: Microsoft's evaluation ISO); never in repository, package, pictures folder. Not disassembled. Windows 11 has no 32-bit Explorer: x64 through REX64 only.
- Order: 98 and 2000 on NT 3.1/3.51/4.0/95, then XP with Luna, then 7, 8.1, 10, 11.

## Notes on the test guests (29 Dec, worker lang)
- NT 4.0 image (vm/nt/nt4/nt4.raw.zst; the user's usbnt.sys is installed there): it needs a USB controller, `-device piix3-usb-uhci`
  (wvm.py: EXTRA="-device piix3-usb-uhci"). Without one: no desktop after the logon, "Can't access this folder. Path is too long",
  "Error loading Shell32.dll". Met with 256 MB and with 512 MB of memory, so the memory is not the reason. Cause in the driver not looked for.
- NT 4.0 SP6a on a 4 GB FAT16 disk (clusters of 64 KB), RetroExtender on it, test programs taken off: vm/lnt4/base.qcow2. out/lang/bigfat.py
  copies an NT boot disk onto such a larger one; out/lang/ex.sh shows a qcow2 overlay as a raw file, so that mtools work on it.
- Windows 2000 SP4: vm/lw2k/base.qcow2 (holds what a failed set-up of Office 2007 left in Common Files).
