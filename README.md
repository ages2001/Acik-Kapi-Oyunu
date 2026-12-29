# PSE36NT 1.0

**The RAM above 4 GB as one FAT32 disk, X:, with Windows' paging files on it, on Windows NT
3.1, 3.5, 3.51 and 4.0 and Windows 2000 and XP (32-bit).**

These systems use only the physical memory below 4 GB:

- Windows NT 3.x and 4.0 have no PAE;
- Windows 2000 and XP with their standard (non-PAE) kernel do not use PAE either.

That leaves 3–3.5 GB on most boards because of the PCI hole. The rest of the installed RAM,
which the chipset remaps above 4 GB, stays unused. PSE36NT puts all of that memory into one
FAT32 disk, **X:**, and makes Windows page to it:

- at every start the driver formats X: with the folders `PF01`, `PF02`, … and writes one
  paging file per folder into Windows' paging-file list (`X:\PF01\pagefile.sys`, …; at most
  4095 MB each, the most one paging file may have);
- Session Manager creates them right after, so Windows pages to memory instead of a hard disk.
  A page fault then costs microseconds instead of milliseconds;
- paging files on other disks stay as they are.

X: lives in the RAM above 4 GB only; it takes no space on any real disk and is empty at every
start. PSE36UI adds the total to the RAM line that Windows shows:

| Windows | Where | Example |
|---|---|---|
| NT 4.0 / 2000 | System Properties, General | `3,145,012 KB RAM (12,582,196 KB RAM with PSE36)` |
| XP | System Properties, General | `2.10 GHz, 1.00 GB of RAM (2.00 GB RAM with PSE36)` |
| NT 3.x | Program Manager, Help → About | `524,352 KB (9,437,248 KB RAM with PSE36)` |

The RAM below 4 GB is not touched, and the memory limits of Windows do not change:

- each program still has at most 2 GB of address space;
- Windows itself still manages at most the memory below 4 GB. What grows is the commit
  limit (RAM plus paging files): for example 12.4 GB on NT 4.0 with 3 GB below and 9 GB above
  4 GB.

Windows 95, 98 and Me are not supported. Their earlier port (an IOS port driver with FAT16
disks) is kept in the separate archive `PSE36WIN9X_v1.0.zip`.

## Release layout

| Folder | Windows | Files |
|---|---|---|
| `bin/NT` | NT 3.1, 3.5, 3.51, 4.0 | `PSE36NT.SYS` (3.10 image), `FATWIN.SYS` and `FATINST.EXE` (FATWIN 1.4) |
| `bin/2KXP32` | 2000, XP (32-bit) | `PSE36NT.SYS` (5.0 image) |

Each folder also holds:

- `PSE36SET.EXE`: setup, built for that family;
- `PSE36UNI.EXE`: the uninstaller;
- `PSE36UI.EXE` and `PSE36UI.DLL`: the RAM line in System Properties / About;
- `PSE36NT.REG`: the service entry, for installing by hand.

Run the setup of the folder that matches your Windows; a setup started on the other family
says which folder to use.

The sources follow the same split:

- `src/NT`: the kernel driver;
- `src/2KXP32`: its 2000 / XP build (the same source with `P36_2KXP`);
- `src/setup` and `src/ui`: the Win32 programs;
- `tools`: build scripts.

### FATWIN

Windows NT 3.1 – 4.0 cannot read FAT32 by itself. `bin/NT` therefore carries **FATWIN 1.4**
(ages2001's FAT12 / FAT16 / FAT32 file system driver, GPL-2.0, its own project), which reads
FAT32 and takes paging files on it. Windows 2000 and XP read FAT32 themselves, also volumes
larger than 32 GB, so they need nothing more.

## Requirements

- **CPU with PSE-36:** Pentium III and later, Athlon and later; `CPUID.1:EDX` bit 17.
  Every Core-era and Ryzen/EPYC CPU has it.
- **RAM above 4 GB:** a board that remaps memory above 4 GB, with more than about 3.5 GB
  installed. At least 64 MB above 4 GB.
- **Windows:**
  - NT 3.1, 3.5, 3.51 or 4.0 (x86), with FATWIN (setup installs it).
  - Windows 2000 or XP (32-bit), running the **standard kernel**.

    A PAE kernel is refused. Setup does not look at `boot.ini` switches. It reads the file of
    the kernel that is running (the first module the system reports, whatever name it was
    loaded under, `/KERNEL=` included) and searches it for the module name that every PAE
    build carries in its version resource, `ntkrnlpa.exe` or `ntkrpamp.exe`. The driver
    itself checks CR4.PAE at start-up.

    That covers `/PAE`, and also Data Execution Prevention on XP SP2 and later, which loads
    the PAE kernel on CPUs with NX. To use PSE36NT there, start the standard kernel, for
    example with `/NOPAE` in the `boot.ini` entry; on XP SP2 and later, use
    `/NOPAE /EXECUTE` instead of `/NOEXECUTE=…`.
- **NT 3.1 with more than 64 MB below 4 GB:** a newer loader pair, for example `bin/LDR` of
  NTCPUPAE (Server 2003 SP2 `NTLDR` / `NTDETECT.COM`). That pair also stores the BIOS E820
  memory map, which PSE36NT then uses.
- **Physical address width:** PSE-36 carries physical address bits 32–39, so memory up to
  1 TB can be reached if the CPU's MAXPHYADDR allows it. X: is at most 2 TB.

## Installation

Run `PSE36SET.EXE` from the folder for your Windows, as an administrator.

1. **Checks.** Setup checks the system first. It stops with an error message, and installs
   nothing, when:
   - the processor has no PSE-36;
   - Windows 2000 / XP runs a PAE kernel, found from the running kernel's file (the message
     says how to start without PAE);
   - Windows is not of this folder's family, or is 95 / 98 / Me, newer than XP or 64-bit;
   - the account is not an administrator, or files are missing.
2. **Confirmation.** If nothing is in the way, a window lists what will be done: Install or
   Cancel.

   Setup's windows have a dark blue band with the PSE36NT icon (a memory module with an
   arrow up) and the title, then the message with its icon, and the buttons. Each window is
   sized to its text, measured with the window's font, so no line is cut off, on 640 × 480
   as on larger screens. Only the 16 VGA colours are used: the windows look the same on NT
   3.1's 16-colour displays. The error messages use the same window.
3. **FATWIN (NT 3.1 – 4.0 only).** If FATWIN is not installed, a second window says that it
   is needed for X: and what it does: Install FATWIN or Cancel. Setup then runs
   `FATINST.EXE` from its folder, which puts `FATWIN.SYS` in the place of
   `system32\drivers\FASTFAT.SYS` and keeps the original as `FASTFAT.SAV`. Cancel installs
   nothing.

   When FATWIN (or FATNT, its earlier name) is already installed, nothing is asked. Setup
   looks at the file the FAT file system is loaded from:
   - the Fastfat service, when it is enabled: its `ImagePath`, or `drivers\FASTFAT.SYS`;
   - otherwise an enabled `fatwin` or `fatnt` service (`FATINST /DISABLE`): its
     `ImagePath`, or `drivers\FATWIN.SYS` / `FATNT.SYS`;
   - otherwise `drivers\FASTFAT.SYS`.

   That file must contain "fatwin" or "fatnt" (UTF-16 or 8-bit text, any case). Microsoft's
   `FASTFAT.SYS` of NT 3.1, 3.5, 3.51 and 4.0 contains neither. So an original `FASTFAT.SYS`
   copied back by hand is noticed, even while a `fatwin` service is still listed.

   If the installed FATWIN or FATNT was built before the `FATWIN.SYS` in the setup folder (the
   link times of the two files are compared), Setup's confirmation says so and Install updates
   it: the new driver takes the same file name, and the old one stays beside it as
   `FATWIN.OLD`. A newer one is never replaced.
4. **What Setup does:**
   - stops a running PSE36UI first (it removes its hook and leaves);
   - copies `PSE36NT.SYS` to `system32\drivers`, and `PSE36UI.EXE`, `PSE36UI.DLL` and the
     uninstaller `PSE36UNI.EXE` to `system32`. A file in use (the loaded driver of an earlier
     version) is renamed to `NAME.EX~` and replaced at once; the old file goes at the
     restart. `PSE36UI.DLL` is replaced at the restart instead when an earlier PSE36UI that
     cannot be stopped still hooks with it;
   - adds the service `PSE36NT` (kernel driver, Start = 1, System);
   - starts PSE36UI at every logon: through the `Run` key on NT 4.0 and later, and through
     Winlogon's `Userinit` list on NT 3.x;
   - adds an Add/Remove Programs entry on NT 4.0 and later;
   - leaves hibernation as it is: the driver saves X: itself (see **Hibernation and stand-by**).
5. **Restart.** Windows must be restarted to start the driver. Setup offers **Restart Now** or
   **Restart Later**. After the restart X: holds the paging files (the next free letter if
   X: is taken).

Do not change the paging files on X: in Control Panel: the driver writes them again at every
start. Paging files on other disks can be set as before; together there can be 16.

**Removing PSE36NT.** Use Add/Remove Programs (NT 4.0 and later), or run `PSE36UNI.EXE`
(Start → Run, or File → Run on NT 3.x). `PSE36SET /REMOVE` does the same.

- It asks first (Remove or Cancel).
- It removes the driver entries, the start-up entry and the Add/Remove Programs entry.
- The paging files on X: are taken out of the paging-file list. If none would be left, one on
  the system drive takes their place.
- The files are deleted, those in use at the restart. Removal offers Restart Now or Restart
  Later.
- FATWIN stays installed (it also serves the other FAT disks). `FATINST /U` from `bin/NT`
  puts the original `FASTFAT.SYS` back.
- The hibernation save files `PSE36HIB.*` are deleted. On 2000 / XP the driver's power device
  (`Root\PSE36NT\0000`) is removed at once and hibernation is turned off, because X: can
  no longer be saved until the restart; turn it on again in Power Options afterwards.

**By hand.** Copy `PSE36NT.SYS` to `system32\drivers` and import `PSE36NT.REG` (on NT 3.x
use `regedt32` or enter the values by hand). On NT 3.1 – 4.0 also run `FATINST.EXE`.

**What the driver found.** It writes it to
`HKLM\System\CurrentControlSet\Services\PSE36NT\Parameters\Status`, for example:

```
PSE36NT 1.0: X: 35840 MB FAT32, 9 paging file(s), 35828 MB (+1 elsewhere), MAXPHYADDR 40; memory from E820 0x0100000000-0x09C0000000
```

`TotalMB` (REG_DWORD) holds the MB on X:. It is 0 when the driver did not start, and then
`Status` says why (`PSE36NT 1.0: not started: …`); the driver's paging files are then taken
out of the list for that start.

## Settings

All values are optional, under `HKLM\System\CurrentControlSet\Services\PSE36NT\Parameters`.

| Value | Type | Default | Meaning |
|---|---|---|---|
| `BaseMB` | REG_DWORD | from E820 / SMBIOS | physical start in MB (4096 or more); with it `SizeMB` is needed |
| `SizeMB` | REG_DWORD | all | how much memory to use, in MB |
| `PagingFiles` | REG_DWORD | 1 | 1: the driver writes its paging files at every start; 0: it leaves the paging-file list alone (X: is then an empty FAT32 disk) |
| `DriveLetter` | REG_DWORD | `0x58` ('X') | drive letter; a letter already taken is skipped |
| `SingleVolume` | REG_DWORD | 1 | 0: the earlier layout, FAT16 disks R:, S:, … of at most 2047 MB (no FATWIN needed, no paging files set) |
| `DiskSizeMB` | REG_DWORD | 2047 | `SingleVolume` = 0 only: size of each disk, 16–2047 MB |
| `MaxDisks` | REG_DWORD | 8 | `SingleVolume` = 0 only: at most this many disks (1–8) |
| `Hibernate` | REG_DWORD | 1 | 0: X: is not saved, and a hibernation is refused |
| `HiberPath` | REG_SZ | the Windows folder | folder of the save files `PSE36HIB.*`, as `D:\SAVE\` (or an NT path) |
| `HiberJournalMB` | REG_DWORD | 64 | 2000 / XP: the most memory the journal of writes to X: may take during a hibernation |

**Where the memory comes from.** The first of these sources that has any memory at or above
4 GB is used:

1. `BaseMB` / `SizeMB` in the registry;
2. the BIOS E820 map that `NTDETECT.COM` stores. Windows 2000 / XP and the NTCPUPAE loader
   pair do this, under `HARDWARE\DESCRIPTION\System\MultifunctionAdapter\<n>` with
   Identifier `ACPI BIOS`. The usable (type 1) ranges are taken;
3. SMBIOS type 19 (Memory Array Mapped Address). Some BIOSes report there one range of the
   installed size (for example 0–8 GB) instead of the remapped layout. The driver then uses
   less than it could, never memory that is not there. If such a BIOS hides memory, set
   `BaseMB` / `SizeMB`.

Then every 4 MB page is checked: two dwords are written to each page, then all are read
back. A range ends at the first page that does not keep its values. All ranges together make
X:, in address order.

## Hibernation and stand-by

The memory above 4 GB is not in the hibernation image, and it loses its contents while the
computer is off. PSE36NT therefore keeps what X: holds in save files of its own and puts it
back at resume. Stand-by (suspend to RAM) keeps the memory: nothing is saved then.

**The save files.** `PSE36HIB.000`, `.001`, … (at most 2 GB each, hidden and system) in
`HiberPath`, by default the Windows folder. They are made at the first hibernation and grow
in steps of 256 MB as X: holds more data; 64 MB of the volume are always left free. Only the
128 KB blocks of X: that were written are saved, and at a later hibernation only the blocks
written since. Without enough free space the hibernation is refused, with the reason.

**Windows 2000 / XP.** The driver has a power device of its own, `Root\PSE36NT\0000`
(reported at its first start, class System, hidden in Device Manager; it needs no INF). At
the query for hibernation, while every device is still on, it saves X: to the files; if it
cannot, it refuses the hibernation and Windows says that the device prevents it. Writes to
X: after the save are copied to a journal in memory below 4 GB, which goes into Windows'
image (at most `HiberJournalMB`). At resume a token on X: tells whether the memory above
4 GB kept its contents: if it did, the journal is dropped; if not, requests to X: wait while
the blocks are read back from the files and the journal is replayed. If the power device
does not start within 90 s of the start, or is removed, the driver turns hibernation off, so
that nothing hibernates without X: being saved.

**Windows NT 3.1 – 4.0.** These have no power management. WINPOWER's `WPSLP3.SYS` (from
WINPOWER 1.0, `bin/NT3SLEEP`) puts them to stand-by, suspend or hibernation, and RLDR 1.1
resumes the hibernation image. NT 3.1 – 3.51 need the fixes to WPSLP3 described in
`tests/WINPOWER-CHANGES.TXT` (run-time start on NT 3.1, free memory for RLDR and the first
`\hiberfil.sys` on NT 3.50 / 3.51); they are given to WINPOWER's developer. PSE36NT finds WPSLP3 by itself (it looks for
`\Device\WpSleep3` every 5 s until it is there) and puts itself in front of WPSLP3's
device-control entry: before WPSLP3 writes its image, PSE36NT saves X:, or refuses the
hibernation in WPSLP3's own result (WINPOWER then shows "PSE36NT: …" and the reason).
Writes to X: from then on wait in a queue until WPSLP3 comes back: their pages are in the
memory below 4 GB, which the image holds, and no copy takes the small non-paged pool of NT
3.x. At resume the token decides as on 2000 / XP. NT 3.1 – 3.51 have no
`FSCTL_GET_RETRIEVAL_POINTERS`: there every sector of a new save file gets a marker and the
volume is read until all are found (as WPSLP3 does for `\hiberfil.sys`), once per start;
NT 4.0 asks the file system. A save file that grows is flushed at once, so that its directory
entry is on the disk before WPSLP3 stops the machine.

**What happened** is written under `Parameters`:

| Value | Example |
|---|---|
| `Hibernation` | `ready: save files PSE36HIB.* in \SystemRoot\ are made or grown at a hibernation (blocks of 128 KB)`, then after a resume `resumed: 1036 MB restored and 85 journal write(s) replayed in 10 s` |
| `HiberSave` | `saved: 1036 MB written in 9 s; X: holds 1036 MB of data; save files 1280 MB in 1 file(s)`, or `hibernation refused: not enough free space for the save files (needed 311 MB)` |

## How it works

PSE-36 (Page Size Extension, 36-bit) lets a 4 MB page-directory entry (CR4.PSE = 1, no PAE)
carry physical address bits 32 and up in its bits 13–20. The driver owns an 8 MB non-cached
allocation, which holds a 4 MB-aligned window.

For every piece of a transfer (at most 64 KB, never across a 4 MB page) the driver runs one
short step, with interrupts off and its window lock held:

1. it sets CR4.PSE on this processor if it is clear;
2. it saves the window's page-directory entry through the self-map (`C0300000h`);
3. it writes the large-page entry for the target 4 MB of physical memory (write-back, not
   global) and runs INVLPG;
4. it copies;
5. it puts the saved entry back and runs INVLPG again.

The window's addresses are never used by anything else, and the entry has its own value
again as soon as the step ends. No worker thread, processor affinity or IRQL handling is
needed, and the NT build imports nothing newer than NT 3.1.

**The disk.** X: is a `FILE_DEVICE_DISK` device `\Device\PSE36Disk0` with a `\DosDevices`
drive letter and no partition table (partition type reported as 0x0C). The driver formats it
at every start as FAT32:

- 32 reserved sectors with the FSInfo sector (1) and the backup boot sector (6), 2 FATs;
- 32 KB clusters, the largest that every FAT32 driver accepts (smaller only where FAT32's
  minimum of 65,525 clusters would not be reached, below about 2 GB). The disk holds a few
  huge paging files, and a FAT driver allocates them one FAT entry at a time at every start:
  a 4 GB paging file is 131,072 entries instead of 1,048,576 with 4 KB clusters;
- the root directory (cluster 2) with the label `PSE36 DISK` and the folders `PF01` … `PFnn`,
  dated at the start.

There is no 32 GB limit: the driver formats X: itself, and FAT32 volumes of any size up to
2 TB are read by FATWIN and by the FAT driver of 2000 / XP.

**Paging files.** Session Manager reads `Session Manager\Memory Management\PagingFiles` after
the system-start drivers have run, so the driver writes the list in its `DriverEntry`:

- entries of the form `?:\PFnn\pagefile.sys` (its own, from the last start) are dropped,
  every other entry is kept;
- the free space of X: less 2 MB is split into paging files of at most 4095 MB, one per folder
  (a rest under 16 MB is left out), up to 16 paging files in all;
- each is written as `X:\PFnn\pagefile.sys <size> <size>`.

On Windows 2000 / XP a paging file is created only after the disk has accepted the
`IRP_MN_DEVICE_USAGE_NOTIFICATION` (paging) that the file system passes down; the 2000 / XP
build answers it. Other PnP requests keep their status (`STATUS_NOT_SUPPORTED`).

The driver answers:

- `IRP_MJ_READ` / `IRP_MJ_WRITE` (direct I/O);
- `IOCTL_DISK_GET_DRIVE_GEOMETRY(_EX)`, `GET_PARTITION_INFO(_EX)`, `GET_LENGTH_INFO`,
  `CHECK_VERIFY`, `IS_WRITABLE`, `VERIFY`;
- `IOCTL_STORAGE_GET_HOTPLUG_INFO` and `CHECK_VERIFY(2)`;
- flush and shutdown (nothing to do);
- 2000 / XP: `IRP_MJ_PNP` as above.

**PSE36UI.** `PSE36UI.EXE` loads `PSE36UI.DLL` as a global `WH_CALLWNDPROC` hook and
waits until the session ends or until PSE36SET / PSE36UNI set the event `PSE36UI_QUIT`; then
it removes the hook and leaves, so that no process loads a new `PSE36UI.DLL` for the old
hook. It leaves at once when `TotalMB` is 0.

On NT a global hook covers only its own desktop, and Winlogon starts the Userinit programs on
its own desktop (seen on NT 3.50). So PSE36UI first starts itself again on
`WinSta0\Default`, and that copy installs the hook. If the copy has not started within 10 s,
the hook goes in from the first one.

1. When a static control (or XP's "Link Window") gets a text with a size in it, the hook
   starts a zero-delay timer in that thread.
2. The timer runs after the dialog has set its text and checks whether it is the RAM line:
   - `<n> KB RAM` (NT 4.0 / 2000);
   - `<n> MB of RAM` or `<n> GB of RAM` (XP);
   - `<n> KB` next to a "… Memory:" label (NT 3.x About box).
3. If it is, the timer appends `(<total> <unit> RAM with PSE36)`. The total is the RAM that
   Windows shows plus X:, in the same unit and with the same separators.
4. The text must still fit:
   - a property page gets a second line, when only empty texts are below the RAM line;
   - a dialog box of its own (the NT 3.x About box) gets wider, its rules and one-line
     texts with it, and its buttons move to the middle.

## Tests

See `TESTS.TXT`. All runs are in QEMU:

- NT 3.1 (8.5 GB above 4 GB) and NT 4.0 SP6a (9 GB): FATWIN question, X: with three paging
  files, paging under memory pressure, reinstall without the question, removal;
- hibernation and stand-by with 64 GB of RAM: XP and 2000 (hibernation with the memory above
  4 GB wiped, stand-by), NT 4.0, NT 3.1, NT 3.50 and NT 3.51 with WINPOWER's WPSLP3 and
  RLDR 1.1 (hibernation with the memory above 4 GB wiped, suspend), memory checked by a
  program that kept running across the sleep (2000's stand-by only with a CPU without a
  local APIC under QEMU's SeaBIOS; NT 3.51 driven by the test service `tests/p36run.c`);
- NT 3.1 with 64 GB of RAM (61 GB above 4 GB): X: with fifteen paging files of 4095 MB, About
  box "3,145,792 KB (67,108,928 KB RAM with PSE36)";
- XP SP3 and 2000 SP4 with 35 GB above 4 GB: a 35 GB FAT32 X: with nine paging files, paging
  under memory pressure (XP), PAE refusal, removal.

## Building

```sh
bash tools/mkall.sh      # everything into bin/NT and bin/2KXP32
```

The parts:

```sh
bash tools/mkdrv.sh OUT NT|2KXP32       # PSE36NT.SYS: MinGW-w64 i686 (gcc-mingw-w64-i686), python3-pefile
bash tools/mkapps.sh OUTDIR NT|2KXP32   # PSE36SET.EXE, PSE36UNI.EXE, PSE36UI.EXE, PSE36UI.DLL
```

`tools/mkicon.py` makes the 16-colour icon `src/setup/pse36.ico`. None of them uses a C runtime. The Win32 programs import only functions that the oldest
Windows of their family has; anything newer is looked up at run time. No DDK file is needed
or included. `FATWIN.SYS` and `FATINST.EXE` are the FATWIN 1.4 release files, built in the
FATWIN project.

`tests/p36test.c` is the test program (`p36test file PATH MB`, `p36test hog MB SEC`,
`p36test set NAME VALUE`, `p36test show`, `p36test hiber on|off`);
build it with

```sh
i686-w64-mingw32-gcc -O2 -nostdlib -fno-builtin -Wl,-e,_start -Wl,--subsystem,console:3.10 \
  -Wl,--major-os-version,3 -Wl,--minor-os-version,10 -Wl,--major-subsystem-version,3 \
  -Wl,--minor-subsystem-version,10 tests/p36test.c -o P36TEST.EXE -lkernel32 -ladvapi32
```

`tests/p36run.c` is a test service for images whose account password is not known: installed
offline as the auto-start service `P36RUN` (LocalSystem), it carries out the lines of
`D:\RUN.TXT` at the start (`sleep N`, anything else through `cmd /c`) and logs them to
`D:\RUN.LOG`. Built like `P36TEST.EXE`, with `tests/p36run.c -o P36RUN.EXE`.

## Limits

- **No PAE.** Windows still manages only the memory below 4 GB. X: raises the commit limit
  and makes paging fast; it does not give programs more RAM.
- **16 paging files** (Windows' limit) of at most 4095 MB: about 64 GB of X: can be used for
  paging. Paging files elsewhere count against the 16.
- **Hibernation** needs free space for the save files (as much as X: holds data). Not covered:
  a hibernation without the query first (2000 / XP: a critical battery), and a stand-by after
  which the memory above 4 GB did not keep its contents (requests to X: then fail). On NT
  3.x / 4.0 it needs WINPOWER's WPSLP3 and RLDR 1.1, and WPSLP3's own limits (one processor,
  the Windows disk on an IDE channel, free memory for RLDR).
- **The driver cannot be unloaded.** Removal takes effect at the restart.
- **Memory that Windows does not see** (above 4 GB) must not be used by anything else, such
  as another RAM-disk driver.

## License

GPL-2.0 (`LICENSE`). © 2026 Retro Driver Consortium. Initial development by ages2001.
