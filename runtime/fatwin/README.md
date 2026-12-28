# FATWIN - FAT12/16/32 File System Driver for Windows NT 3.1 - XP x64

*Formerly FATNT. An install made under the old name is taken over by the installer (settings kept, the old service disabled, the old driver file removed).*

An installable file system (IFS) driver that mounts FAT12, FAT16 and FAT32
volumes read/write on Windows NT 3.1, 3.5, 3.51, 4.0, 2000 and XP (x86), and
on Windows XP x64 / Server 2003 x64 (amd64). Built on the same
design as [EXFATWIN](https://github.com/ages2001/EXFATWIN): one source tree,
metadata cached through the Cache Manager, a run-list allocation layer. It is a
from-scratch, single-source, auditable FAT implementation that can serve as a
boot file system all the way down to NT 3.1.

> **Windows 2000 and later already include FAT support** (their own
> `fastfat.sys`). FATWIN runs there too - the x86 `fatwin.sys` is one binary for
> every 32-bit NT from 3.1 to XP, and an amd64 `fatwin.sys` covers XP x64 - for
> one FAT implementation across all of them, or to audit or replace the in-box
> driver. Its main reason to exist is still NT 3.1 - 4.0.

## Status

**Version 1.4** - read/write, boot and paging file on Windows NT 3.1 - 4.0,
FAT32 with drive letters on all of them; read/write and boot on Windows 2000,
XP and XP x64.
See [changelog.txt](changelog.txt) for what changed.

Files and directories can be created, written, extended, truncated, renamed,
moved and deleted; attributes, times and the volume label can be changed.
Memory-mapped writes, the fast I/O write path and write-through work. Writing
can be turned off in the registry (`EnableWriteSupport`).

**Boots Windows NT 3.1, 3.51 and 4.0.** The one `fatwin.sys` has been run as the
boot/system file system, standing in for `Fastfat.sys`, on real installs of each
(x86, under QEMU): NT 3.1 SP0, NT 3.51 SP5 and NT 4.0 SP6. On each it mounts the
FAT16 system volume, passes the boot-time check, loads the boot and system
drivers, reaches the graphical logon and desktop, and serves ordinary file
read/write from a command prompt - a complete boot driven entirely by FATWIN.
**A paging file can live on a FAT volume.** The Memory Manager creates and sizes
`pagefile.sys` there, grows it under memory pressure, and an existing paging
file is opened as it is, never truncated - see *Windows NT 3.1 - 4.0 notes*.

A FAT, read/write, boot-capable IFS must get a number of version-specific
details right that only surface on the real kernel; the ones that mattered are
called out under *Windows NT 3.1 - 4.0 notes* below.

Three programs come with it: `fatinst.exe` installs the driver, `fatfmt.exe`
formats a volume and `fatchk.exe` checks and repairs one. There is no
boot-time (`autochk`-style) check yet.

## Features

- **FAT12, FAT16 and FAT32**, type chosen by cluster count per the Microsoft
  specification
  - 12-bit FAT entries handled across byte-pair boundaries
  - Second reserved entry's clean-shutdown bit (FAT16/32) set and cleared like
    Windows; a volume left dirty stays marked for the check tool. On NT 3.x/4.0
    the system's `autochk` checks and clears dirty FAT12/FAT16 volumes at boot
    (the system volume included); it does not know FAT32, so a dirty FAT32
    volume stays dirty there until `fatchk /F` (or a check under Windows 9x or
    2000 and later) clears it
  - All FAT copies kept in step; the FAT32 FSInfo free count is maintained
  - 512 to 4096-byte sectors, every power-of-two cluster size from 512 bytes
    to 64 KB (a 4 GB FAT16 volume uses 64 KB clusters), files up to 4 GB - 1
- **8.3 and long (VFAT) names**
  - Long-name entry sets read and written, with checksums and `~N` numeric
    tails generated for lossy or long names
  - Lower-case 8.3 names stored with the NT case bits (no long entry needed)
  - Files open by either their long or short name
- **A full IFS, not a converter**
  - Cache Manager integration for file data and metadata: cached reads and
    writes, fast I/O, memory-mapped files and executables, lazy writing
  - FAT keeps no valid-data length on disk, so clusters allocated past the
    last byte written are zeroed before the larger size is recorded - no
    stale data shows through after a remount
  - Non-cached I/O and direct volume (DASD) access
  - Directory listing with wildcards; subdirectories report `.` and `..`,
    the root does not
  - Set information: basic, disposition, rename/move (with replace),
    allocation, end of file
  - Byte-range locks, share access, delete-on-close (directory change
    notification: live on a single-version build; on the universal NT 3.1 - 4.0
    binary the request is held pending rather than delivered - see the notes)
  - `FSCTL_IS_VOLUME_DIRTY`, `FSCTL_MARK_VOLUME_DIRTY`, flush of files and of
    the whole volume
  - Volume lock/unlock/dismount, media change verification, removable and
    hot-plug write-back; a volume formatted over by another file system while
    files were still open on it is let go, so the new file system mounts
  - Paging files: created, sized and grown by the Memory Manager; a paging file
    in use cannot be deleted or renamed
  - **Drive letters for FAT32 partitions on NT 3.1 - 4.0.** Those systems give
    letters only to partition types `01`, `04`, `06` and `07`; FATWIN gives the
    FAT32 types `0B` and `0C` and the LBA FAT16 type `0E` letters itself when
    their boot sector is FAT (see *FAT32 partitions on NT 3.1 - 4.0*)
- **Single source tree**, built with `FAT_NT4` (and `FAT_CROSS` for the GCC
  cross build) into **one** `fatwin.sys` that loads and boots on NT 3.1, 3.5,
  3.51 and 4.0 (x86) - no per-version binary. It binds the executive-resource
  API to the running kernel at load time (see *Windows NT 3.1 - 4.0 notes*), so
  the same image uses each NT's own native resource functions. The same sources
  run on Windows 2000 and XP as well (Plug and Play, volume events, filter
  contexts and the per-thread top-level IRP are bound at load time where the
  kernel has them), and `build/build_amd64.sh` builds the XP x64 driver and
  tools from them.

## Architecture

```
            Application
                 v
          I/O Manager ----------------- Cache Manager / Memory Manager
                 v                              ^ paging I/O
          fatwin.sys  <- This driver ------------'
                 v
      Disk class driver (disk.sys) -> ScsiPort / AHCINT / ATAPI ...
```

Each directory and the FAT are cached through one internal stream. On
FAT12/16 the root directory is a fixed region addressed linearly; on FAT32
it is an ordinary cluster chain. File data is cached in the file's own
section. Requests run synchronously in the caller's thread; a close that
arrives while the volume is busy is finished by a worker thread.

### Key components

- **src\NT\fat.h** - target switch (`FAT_NT4`), VCB/FCB/CCB, prototypes
- **src\NT\fatdisk.h** - BPB and directory entry on-disk structures
- **src\NT\fatsup.c** - BPB validation and geometry, 8.3 + long name handling,
  directory entry decode/encode, DOS timestamps (no kernel calls; shared with
  the tools and the test harness)
- **src\NT\fatinit.c** - `DriverEntry`, registration, settings
- **src\NT\fatres.c** - run-time binding of the executive-resource API to the
  running kernel (Lite on NT 3.51+, legacy on NT 3.1)
- **src\NT\fatdisp.c** - IRP dispatch, exception handling, media-change retry
- **src\NT\fatfsctl.c** - mount (BPB parse, FAT type, root setup, dirty/free/label),
  verify, lock/unlock/dismount, PnP
- **src\NT\fatcreat.c** - open, create, overwrite, supersede, open target directory
- **src\NT\fatdir.c** - directory scan (8.3 + LFN assembly), lookup, listing
- **src\NT\fatdirw.c** - entry sets: create, update, remove, move, directory growth,
  `.`/`..`, the label
- **src\NT\fatread.c / fatwrite.c** - cached, non-cached, paging and DASD I/O;
  valid-data-length zero-fill
- **src\NT\fatsetin.c** - set information: times, attributes, delete, rename,
  allocation, end of file
- **src\NT\fatinfo.c / fatvol.c** - file and volume information, the label
- **src\NT\fatflush.c** - flushing files, the FAT and FSInfo; the clean-shutdown
  bit; shutdown
- **src\NT\fatclose.c** - cleanup, close, dismount, volume teardown
- **src\NT\fatalloc.c** - cluster chains, run lists, free scan, 12/16/32-bit FAT
  entries, FAT mirroring, FSInfo
- **src\NT\fatio.c** - metadata stream mapping, disk requests
- **src\NT\fatstruc.c** - FCB/CCB management, internal streams, names, time conversion
- **src\NT\fatfast.c** - fast I/O and Cache Manager callbacks
- **src\NT\fatmisc.c** - device control pass-through, byte-range locks
- **src\NT\fatletr.c** - drive letters for `0B`/`0C`/`0E` partitions on NT 3.1 - 4.0
- **bin\NT\fatwin.reg** - service registration
- **fmt\ chk\** - the tools
- **test\** - user-mode test run on Linux

## Building

### Windows NT 3.1 - 4.0

Needs Visual C++ 4.x, the Windows NT 4.0 DDK and the free `ntifs.h`
(release 58) by Bo Branten, included unchanged as `src\NT\MSC\ntifs.h`.

1. Adjust `MSVCDIR` and `DDKDIR` at the top of `src\NT\MSC\build.bat`.
2. Run `build.bat` in `src\NT\MSC\`.

The same binary is meant for NT 3.1 through 4.0. It is built with `FAT_NT4`
and `FAT_NT31`: the latter selects the universal profile, so the
executive-resource API is bound to the running kernel at load time
(`fatres.c`) and the one image loads on NT 3.1 (legacy resources) through 4.0
(Lite). The 64-bit arithmetic helpers NT 3.1 lacks are linked from
`libcntpr.lib`; the subsystem version is 3.10 so the NT 3.1 loader accepts it;
and `link -release` writes the PE checksum the NT 3.51+ loader validates.

### The tools

`fatfmt`, `fatchk` and `fatinst` build with Visual C++ 4.x
(`fmt\NT\build.bat`, `chk\NT\build.bat`, `inst\NT\build.bat`), linked with the
static C runtime (`-ML`) so they need no `msvcrt`/`crtdll` at run time on NT
3.1. `fatchk` shares `src\NT\fatsup.c`, compiled with `FAT_USERMODE`. They are
also built by the cross script below (freestanding, with `build\toolcrt.c` /
`build\nocrt.c` as a tiny built-in C runtime), and prebuilt copies are in
`bin\NT\` (see *Prebuilt binaries*).

### Cross build (GCC/clang, no Visual C++)

`sh build/build_cross.sh` produces a native NT 3.1 `fatwin.sys` on a Linux
host using the mingw-w64 DDK headers and import libraries, for building and
boot-testing without Visual C++. It compiles the sources with `-DFAT_CROSS`,
which selects the universal import profile (resource API bound at run time,
stdcall `Io`/`Ob` calls, `ExAllocatePool`, no `FsRtlNotifyFull`/critical-region
exports) and shims the SEH keywords GCC-for-NT lacks (the `__finally`
cleanup and `__leave` unwinding are kept; only catching CPU exceptions is
dropped). `build/fatcrt.c` supplies the few `mem*` routines the code
generator emits that NT 3.1's ntoskrnl does not export. After linking, the
script **strips the image and writes a correct PE checksum**
(`build/pechecksum.py`) - the NT 3.51+/2000-era OS loader validates both and
rejects a driver that fails them as "missing or corrupt" (see the notes below).
The resulting `fatwin.sys` is subsystem native 3.10, image base `0x10000`, and
imports only functions present on every target. The same script also builds
`fatinst`, `fatfmt` and `fatchk` as freestanding NT 3.1 console programs
(subsystem 3.10, importing only `KERNEL32`/`ADVAPI32`), and is built
`-march=i486` so no P6 instruction is emitted. The Visual C++ build
(`src\NT\MSC\build.bat`) uses none of the `FAT_CROSS` shims.

`sh build/build_amd64.sh` builds the **XP x64 / Server 2003 x64** `fatwin.sys`
and native x64 `fatinst`, `fatfmt` and `fatchk` with `gcc-mingw-w64-x86-64`.
The driver is compiled with `-DFAT_CROSS -DFAT_2KXP`: the native Windows
2000/XP profile (no NT 3.x/4.0 compatibility layer, real per-thread top-level
IRP, Plug and Play, volume events, filter contexts) with the same SEH shims.
Set `XP64_EXPORTS` to a list of XP x64 `ntoskrnl`/`hal` exports to have every
import checked.

## Prebuilt binaries

`bin\NT\` holds ready-to-use x86 binaries (all native subsystem 3.10, 486-safe,
and importing only DLLs present on NT 3.1), so no build step is needed to
install; they run on every 32-bit NT from 3.1 to XP. The release archive also
carries an `amd64\` folder with the XP x64 builds of the same files:

| File | What it is |
|---|---|
| `fatwin.sys`   | the file system driver |
| `fatinst.exe` | the installer (see *Installing*) |
| `fatfmt.exe`  | format a FAT volume |
| `fatchk.exe`  | check / repair a FAT volume |
| `fatwin.reg`   | service values for a manual `/DISABLE`-style install |

## Windows NT 3.1 - 4.0 notes

One binary spans four NT releases whose kernels differ in ways that only show up
once the driver runs for real. The ones that mattered:

- **Resource API bound at run time.** The executive-resource functions split
  across versions with no statically-importable common set: NT 3.1 exports the
  legacy names (`ExInitializeResource`, `ExAcquireResourceExclusive`/`Shared`, ...)
  over the *old* `ERESOURCE` layout and has no Lite forms; NT 3.51+ export the
  Lite names over the *new* layout and dropped `ExAcquireResourceShared`
  entirely. A static import the running kernel does not export makes the loader
  reject the driver as "missing or corrupt", and routing the Lite-era code
  through NT 3.51's legacy compatibility path mismatches the structure and
  bugchecks (0xA) inside the kernel's resource wait. So `fatwin.sys` imports none
  of them: `DriverEntry` finds ntoskrnl in memory and resolves each function by
  name - the Lite form on NT 3.51+, the legacy form on NT 3.1 (`src\NT\fatres.c`).
  Each NT then runs its own native, structurally-matched resource code, and true
  shared (reader) acquisition is preserved everywhere.
- **Stripped image with a valid PE checksum.** The NT 3.51+ loader (and the
  Windows 2000-era NTLDR a disk may boot with) verifies a boot driver's PE
  checksum and expects the file to match the image the headers describe; NT 3.1's
  loader does neither. A GNU `ld` driver carries a ~30 KB COFF symbol table past
  the last section and (depending on toolchain) a stale checksum, which NT 3.1
  tolerated but NT 3.51 rejected as "missing or corrupt". The cross build
  therefore strips the binary and writes the checksum as its last step.
- **486 code generation.** NT 3.1 runs on 80386/486 CPUs, so the driver must
  contain no P6+ instructions. The cross build uses `-march=i486`; without it
  the compiler emits `CMOV` and the kernel traps with an illegal instruction
  the first time such a path runs.
- **`ERESOURCE` size.** NT 3.1's `ERESOURCE` is larger than the structure later
  (NT 4.0 / WDK / mingw) headers describe, and the initialise call fills the
  larger one. Every embedded `ERESOURCE` is padded (`FAT_ERESOURCE_PAD`) so it
  cannot run past its field into the next; the same applies to `FILE_LOCK`.
  Harmless on NT 3.5+.
- **The Memory Manager sizes the paging file.** A paging file in use must not be
  deleted or renamed, but Mm *does* set its size (`FileEndOfFileInformation`,
  `FileAllocationInformation`) when it sets the paging file up and when it grows
  it. The driver must allow those on the paging-file FCB; refusing them makes Mm
  report "no properly sized paging file" and run with almost no virtual memory,
  which also starves everything else (directory listings fail for lack of pool,
  the shell crawls). Only delete and rename are refused; truncation at open is
  prevented separately by forcing `FILE_OPEN` for paging opens.
- **No synchronous zero-fill for the paging file.** FAT has no valid-data
  length on disk, so ordinary files get the clusters past their last written
  byte zeroed before a larger size is recorded. Doing that for the paging file
  meant a huge zero-fill inside the modified page writer when Mm grew the file
  under memory pressure, and the system froze. A paging file is treated as
  valid up to its full size: the Memory Manager never relies on the file
  system to zero it.
- **Resizing a memory-mapped file.** A file mapped by the Memory Manager but
  without a cache map must not get a temporary cache map just to report a new
  size: with the volume and the file held, `CcInitializeCacheMap` waits for the
  old cache map's teardown, whose flush needs the file - a deadlock that showed
  up on Windows 2000 as a boot hang at "Preparing network connections...". A
  shrink purges the pages past the new end instead, which needs no cache map.
  The lazy writer's valid-data-length report is accepted even when it comes
  through a file object whose handle is already closed.
- **Directory change notification.** The `FsRtlNotifyFull` package is NT 3.51+
  only, and NT 3.1's older notify package needs a sync object NT 3.1 does not
  export an initialiser for, so the one universal binary does not hand notify
  requests to FsRtl. A notify request must still never be completed on the spot:
  that makes the caller (File Manager, the shell) treat it as "something
  changed", re-read and re-arm instantly, and spin - pinning the CPU and
  freezing the shell. The driver instead holds each `IRP_MN_NOTIFY_CHANGE_DIRECTORY`
  pending on the volume's notify list (with a cancel routine) and completes it
  at handle cleanup. No live auto-refresh (press refresh to re-read), but no
  spin or freeze. A Visual C++ build pinned to NT 3.51/4.0 (without `FAT_NT31`)
  uses the real `FsRtlNotifyFull` package and delivers live notification.
- **Dispatch table size.** `DRIVER_OBJECT.MajorFunction[]` is sized by the
  running kernel's `IRP_MJ_MAXIMUM_FUNCTION`, which on NT 3.1 is smaller than
  the headers' value, so `DriverEntry` fills it only up to `IRP_MJ_CLEANUP`.
- **Metadata streams.** Each metadata stream (the FAT, the fixed root, each
  directory) is a stream file on FATWIN's own volume device, so its cached and
  paging I/O comes back to FATWIN to be mapped from stream offset to disk LBO.
- **Implicit lock on an exclusive volume open.** As with the in-box driver, an
  open of the volume that shares neither write nor delete access locks it (a
  caller that shares read may do so while the other open handles are all
  read-only). `autochk` and `chkdsk` of NT 3.x/4.0 open the volume this way
  and write their repairs and the cleared dirty flag without asking for the
  lock separately.
- **Dismount of the live boot volume.** When a raw (DASD) writer such as
  `autochk` unlocks the system volume, FATWIN drops its cached metadata; if the
  volume still has open handles (it always does while running) it re-reads in
  place instead of a full dismount, which NT 3.1 cannot remount cleanly - and
  takes the dirty state from the disk again.
- **The file system device is `\Fat`.** NT 3.1's FAT recognizer (`Fat_Rec`)
  checks for a file system device of that name before it asks for the FAT
  driver to be loaded; with any other name it kept asking, and the first FAT
  volume to appear after boot (a freshly formatted one, say) hung the system.
  If `\Fat` is taken (Fastfat still loaded), FATWIN uses `\FatWin`.
- **The boot volume is loaded by file name** - the loader loads `Fastfat.sys`,
  which is why the installer's default is to stand in for that file (see
  *Why "replace" is the default*).

## Installing

FATWIN installs on **Windows NT 3.1, 3.5, 3.51, 4.0, 2000 and XP** (x86) and on
**XP x64 / Server 2003 x64** (use the `amd64` `fatwin.sys` and `fatinst.exe`
there; the x86 installer refuses to run under WOW64, which would redirect it to
`SysWOW64`).

Put `fatwin.sys` next to `fatinst.exe` and run the installer.

On **Windows 2000 and later**:

```
fatinst            install (default): copy fatwin.sys to System32\drivers and
                   point the Fastfat service's ImagePath at it; fastfat.sys is
                   left in place
fatinst /SYSTEM    install FATWIN as a separate system-start "fatwin" service for
                   data volumes, beside Fastfat (same as /KEEPFAT there)
fatinst /U         uninstall (put the Fastfat ImagePath back)
```

Windows File Protection restores a replaced `fastfat.sys`, so there the system
file is never overwritten. The OS loader loads the boot file system by the
service name `Fastfat` (whatever its `Start` value - it is `4` on a stock
system) and the file system recognizer loads `Fastfat` on demand for the other
FAT volumes; both follow the service's `ImagePath`, so both get FATWIN, the boot
volume included. The settings stay on the `Fastfat` service key.

On **NT 3.1 - 4.0**:

```
fatinst            install (default): back up Fastfat.sys to Fastfat.sav and
                   put FATWIN in its place, so FATWIN is the FAT driver for every
                   FAT volume, the boot volume included
fatinst /DISABLE   NT 3.5+ alternative that overwrites no file: install FATWIN as
                   a separate boot-start service and disable the Fastfat service
fatinst /DISABLE /SYSTEM    with /DISABLE: system-start (data volumes only)
fatinst /DISABLE /KEEPFAT   with /DISABLE: leave the Fastfat service enabled
fatinst /U         uninstall (restore Fastfat.sav; undo a /DISABLE install)
```

### Why "replace" is the default

The NT 3.1 OS loader loads the boot volume's file system driver by the fixed
file name `Fastfat.sys`, *before* the service database is read; and on NT 3.5+
the `Fastfat` service loads that same file. So the one method that hands the
boot volume to FATWIN **uniformly across NT 3.1 - 4.0** is to stand in for
`Fastfat.sys`. The default install backs up the original to `Fastfat.sav` (once)
and copies FATWIN over `Fastfat.sys`; FATWIN then loads under the existing
`Fastfat` service, and its `EnableWriteSupport` setting lives on that service
key. `fatinst /U` copies `Fastfat.sav` back. This is the only file that is
touched, and it is preserved and reversible.

`/DISABLE` is the earlier, non-destructive method: FATWIN is installed as its own
boot-start `fatwin` service and the `Fastfat` service is set to `Start = 4`
(disabled), overwriting nothing. It works on **NT 3.5 and later** (where the
loader honours the disabled service), but **not for the NT 3.1 boot volume**
(the loader still loads the `Fastfat.sys` file regardless), so on NT 3.1 use it
only for non-boot FAT volumes. `bin\NT\fatwin.reg` holds the same service values for
a manual `regedit /s` of the `/DISABLE` method.

`fatinst` links against no C runtime (it imports only `ADVAPI32`/`KERNEL32`), so
it needs no `msvcrt`/`crtdll` on NT 3.1, and a plain restart applies it.

> Offline install note: tools like `chntpw`/`hivex` cannot edit an NT 3.1
> `SYSTEM` hive (its pre-NT 3.5 cell format is not supported); the default
> replace method only copies files, so it works offline too, while the
> `/DISABLE` registry method should be run inside NT on 3.1. On NT 3.5 and
> later the hive is the standard format and can be edited offline.

### FAT32 partitions on NT 3.1 - 4.0

NT 3.1 - 4.0 predate FAT32: they give drive letters only to partition types
`01`, `04`, `06` and `07`, and their Disk Administrator lists FAT32 (`0B`,
`0C`) and LBA FAT16 (`0E`) partitions as **Unknown**. FATWIN reads the boot
sector of every such partition at startup and gives the FAT ones the next free
drive letters (remembered in the registry, so a partition keeps its letter);
FATWIN mounts them like any other FAT volume. Disk Administrator still shows
them as Unknown - it judges by the partition type alone - and cannot assign
those letters.

If Disk Administrator should show the volume as FAT and NT itself should give
it its letter, give the partition type `06`: `fatfmt X: /T:06 /TYPEONLY`
(no format; applies after a restart). FATWIN and Windows 2000 and later read a
FAT32 volume on a type `06` partition fine; DOS and Windows 9x would misread
it, so do this only on disks that stay with NT.

### Settings

With the default (replace) install the setting lives on the `Fastfat` service
key; with `/DISABLE` it is on the `fatwin` service key
(`HKLM\SYSTEM\CurrentControlSet\Services\...`):

| Value | Type | Meaning |
|---|---|---|
| `EnableWriteSupport` | `REG_DWORD` | `1` (or missing): read/write. `0`: every FAT volume is mounted read-only. |
| `ShowFatType` | `REG_DWORD` | `1` (or missing): the file system is named `FAT12`, `FAT16` or `FAT32` (from the volume's cluster count) in File Manager, Explorer and anything else that asks through a file or directory; a handle to the volume itself (chkdsk, format, label, convert, autochk) still gets `FAT`. `0`: `FAT` everywhere. |
| `AssignDriveLetters` | `REG_DWORD` | NT 3.1 - 4.0 only. `1` (or missing): FAT32/LBA FAT16 partitions (types 0Bh, 0Ch, 0Eh) get drive letters; CD-ROM drives come after them, as NT orders its own letters. `0`: off. |
| `Letter.Serial.XXXX-XXXX` | `REG_SZ` | NT 3.1 - 4.0. The drive letter of the FAT32/LBA FAT16 volume with that serial number (as `VOL` shows it), e.g. `Letter.Serial.7B18-0A7B` = `E`. Written when a volume is lettered; may be set by hand. Follows the volume when its disk moves to another port or its partition to another slot. |
| `Letter.HarddiskN.PartitionM` | `REG_SZ` | NT 3.1 - 4.0. The drive letter of the partition in that place. Written when a volume is lettered; may be set by hand. If this and the serial number's value differ, the one changed by hand since the volume was last lettered wins. A letter asked for that is taken by something else gets a free one for that boot and stays asked for. |
| `Assigned.HarddiskN.PartitionM` | `REG_SZ` | NT 3.1 - 4.0. Kept by FATWIN: the letter it gave the volume in that place and the volume's serial number (`E 7B18-0A7B`), so it can tell a value changed by hand from a place value left by a volume that moved away. Not meant to be edited. |

`EnableWriteSupport` is read at each mount, so a change applies to volumes
mounted afterwards; the other two are read when the driver starts.

## Tools

```
fatfmt drive: [/FS:FAT|FAT32] [/V:label] [/A:size] [/T:xx] [/Y]
fatfmt drive: /T:xx /TYPEONLY
fatchk drive: [/F] [/V]
```

`fatfmt` lays out the boot sector (and the FAT32 backup and FSInfo), the FATs
and an empty root directory, choosing the FAT type from the volume size unless
`/FS:` forces it. `/A:` takes a cluster size in bytes or as `4K`, `64K` and so
on; FAT16 clusters go up to 64 KB, so a 4 GB partition formats as FAT16 the
way NT's own `FORMAT` does it. `fatfmt` also writes the hidden-sectors field
and gives the partition the type that matches the new FAT (`01`, `04`, `06`;
`0B`/`0C` for FAT32 on Windows 2000 and later - NT 3.1 - 4.0 only give drive
letters to the older types, so there a FAT32 partition keeps its type and a
FAT12/FAT16 volume moves to `01`/`04`/`06`). `/T:xx` sets a type of your
choice instead, `/TYPEONLY` changes only the type. `fatfmt` locks and
dismounts the volume before writing, so a mounted volume is formatted cleanly
and remounted fresh. Both tools run on NT 3.1 through 2000. `fatchk` checks the boot sector, the reserved FAT entries and
clean-shutdown bit, every cluster chain (bad links, loops, over-long chains,
cross-links), directory sizes, lost clusters and the free count; `/F` repairs.
A mounted volume is locked first (which writes out everything cached); if files
are open on it, `fatchk` checks what is on the disk so far and `/F` is refused.

## Testing

`python3 test/runtests.py` (needs gcc, dosfstools and mtools) builds the driver
sources together with a small fake NT kernel (`test\kern.c`, `test\ntifs.h`)
and runs them in user mode on Linux against real FAT12, FAT16 and FAT32 images:
mount, 8.3 and long-name reads, directory listing, create/write/read of large
files, sparse extension with zero-fill verified across a remount, delete, then
a remount and an `fsck.fat` consistency check of the result. This complements,
but does not replace, testing on real Windows.

## Which files for which system

| Folder | For |
|---|---|
| `bin/DOS` | MS-DOS 3.10 - 8.0, FreeDOS, Windows 1.x / 2.x |
| `bin/WIN3X` | Windows 3.0, 3.1, Windows for Workgroups 3.11 |
| `bin/WIN9X` | Windows 95 before OSR2 (4.00.950, 950a): FAT32 |
| `bin/NT` | Windows NT 3.1, 3.5, 3.51, 4.0 |
| `bin/2KXP/i386` | Windows 2000, XP, Server 2003 (32-bit) |
| `bin/2KXP/amd64` | Windows XP x64, Server 2003 x64 |
| `bin/VISTA11/i386` | Windows Vista - 10, 32-bit |
| `bin/VISTA11/amd64` | Windows Vista - 11, 64-bit (test-signed) |

The sources are split the same way:

| Folder | What is in it |
|---|---|
| `src/NT` | the driver core: every NT system uses it, and the DOS and Windows 9x programs carry it |
| `src/DOS` | the DOS program, its small NT kernel (`KERN`) and the installer (`SETUP`) |
| `src/WIN3X` | WINFSK.386 and the group helper |
| `src/WIN9X` | the VxD of Windows 95 / 98 / ME and, from the same source, the .386 of WfW 3.11; INF file |
| `src/2KXP`, `src/VISTA11` | the INF files (`i386`, `amd64`); the code is in `src/NT` |

`bash build/build_all.sh` builds everything and fills `bin`.

## DOS, Windows 1.x - 3.x and Windows 95 / 98 / ME

Run `INSTFAT` in `bin\DOS`, `bin\WIN3X` or `bin\WIN9X` (Windows ME: in an MS-DOS window), `UNINFAT` removes
everything again. By hand: `FATWIN.EXE` in AUTOEXEC.BAT (or `LH FATWIN.EXE`), or `DEVICE=` / `DEVICEHIGH=` / DEVLOAD with
`FATLOAD.SYS`; on Windows 95 / 98 / ME also right-click `FATWIN.INF` and Install. A 386 is needed, and extended memory with an XMS driver for the full speed; without protected mode (Windows/386 2.x, no VCPI) a 16-bit layer works.
Everything else is in [FATWIN.TXT](doc/FATWIN.TXT): options, memory managers, Windows 3.x and 32-bit file access in
WfW 3.11, 95 / 98 and ME, limits, what was tested.

These programs are the NT driver of this repository in a small kernel of their own (`src/DOS/KERN`). To build
them: Open Watcom v2, NASM, Python 3 and `gcc-mingw-w64-i686`;
`WATCOM=/path/to/open-watcom bash build/build_dos9x.sh`.

## Windows Vista - 11

The i386 and amd64 `fatwin.sys` run there as they are; no separate files are needed. Tested with the kernels of Windows Vista SP1 / Server 2008, 7, 8.1 and 10 (x86 and x64) and 11 (24H2, x64), taken from Microsoft's evaluation and deployment images (Windows PE): three threads of random file operations, every byte compared, the volume checked afterwards. The INF files were tested on Windows 2000, XP x64, Vista and 7. Explorer on such a volume was not tested. Starting Windows from such a volume was not tested.

- **64-bit:** Windows loads signed drivers only. The amd64 `fatwin.sys` carries a test signature of RDC (Retro Driver
  Consortium), which Windows takes in test mode: turn Secure Boot off, run `bcdedit /set testsigning on` as administrator
  and restart. The certificate is the `.CER` file in the same folder; it does not have to be installed for this. For a
  system without test mode the driver has to be signed by Microsoft. 32-bit Windows has no such rule.
- **Installing:** `fatinst`, or right-click `FATWIN.INF` in `bin\VISTA11\i386` or `bin\VISTA11\amd64` and choose Install (on
  Windows 2000 - Server 2003 the one in `bin\2KXP`). The INF file installs the driver for data volumes, started with the
  system; Windows' own drivers stay. Restart afterwards.
- **Plug and Play** (Windows 2000 and later): "Safely Remove Hardware" writes everything and lets the volume go; while a
  file is open it is refused. A disk that is pulled is let go too, but what was not written yet is lost.
- `fatinst` puts FATWIN beside Windows' own FAT driver there.
- **Paging file** on such a volume: Windows asks for it through Plug and Play, which the i386 driver answers since this
  update. Seen working on Windows 10 22H2 (x86, x64) started from ext4, Btrfs, HPFS, ReFS and UDF volumes.

## License

GNU General Public License v2.0, see [LICENSE](LICENSE).

`src\NT\MSC\ntifs.h` is the free `ntifs.h` (release 58) by Bo Branten, GPL v2 or
later, included unchanged.
