# os - every system other than NT 3.1, and disks / USB / SMART everywhere (batches 240-259, 300-339, 380-399)

**11:45 SMART and CrystalDiskInfo 9.9.5: Windows 2000, NT 4.0, NT 3.1** - last commit 0a38cb18; master ec214453 is merged (c64bec51). My NT 3.1 guest: `source /home/claude/out/os/env31.sh; source /tmp/os/ahci31.sh` (/home/claude/vm/os31, base image + his AHCINT 1.86 + a SATA disk). NEXT STEP: WinRAR and Notepad++ once on NT 3.1, SMART on 98 / 95, balenaEtcher's list, then LANGS.md (GCC, TCC, Rust, Go in one .BAT).

| System | driver | CrystalDiskInfo SEEN |
|---|---|---|
| **Windows 2000** | his AHCINT 1.86 (the 1.0 of September in the image has no SMART) | **both disks: health, temperature, 7 attributes, tooltip, tabs; looks as natively on XP (`63`, `64`)** |
| **NT 4.0 SP1** | the system's own ATAPI.SYS | **both disks (`65`)** |
| **NT 3.1** | his AHCINT 1.86 | **the SATA disk; labels, menus right (`66`)** |
| NT 3.1 | the system's own ATDISK | "not supported" (error 50): the driver has no way for ATA commands; the program does not list such a disk |
| Windows XP | the system's own | natively, for comparison |

Found (generic):
1. ATAPI.SYS of NT 4.0 SP1 keeps 60 of the 256 words of a drive's IDENTIFY data and gives the NEXT drive's data for the rest: "Disk Not Found". Cleared; size and SMART put in only as measured.
2. Edit fields painted with a pattern: the frame ran through the text on every NT before XP (batch 331).
3. NT 3.1: a menu item made a string lost its submenu (crash); an item in a submenu was not found; labels made owner-drawn later were empty.
4. NT 4.0 / 3.51: menu texts set with MIIM_STRING (Windows 98's) were silently dropped (batch 332).
Open: a program started from a floppy without room for REX's files: "REXSHIM.DLL was not found" (XP, seen with a probe).

**FOR THE USER (driver, not REX): USBNT 1.3 on NT 4.0 SP1 without a USB controller in the machine** - after the logon no program and no service starts (blank desktop, no Task Manager, no EventLog entry of the start); seen in two starts (11:11, 11:15). The same disk with the USB controller starts normally (11:19). Not worked around.

**10:08 Windows XP SP3: Rufus writes, BOOTICE lists all disks** - last commit 7395d5bd; master 142fb93a is merged. NOW (10:40): SMART bridge written (batch 325, a4b44f09), CrystalDiskInfo runs on 2000, its fields are being put right (batch 331). NEXT: CrystalDiskInfo / SMART on NT 4.0, NT 3.1, 95 / 98; balenaEtcher's list; then my part of /home/claude/sr/LANGS.md (compilers without windows on all systems: GCC, TCC, Rust, Go in one .BAT).

| Program | SEEN on Windows XP SP3 | Open |
|---|---|---|
| **Rufus 4.16** | **no question about its origin, window and pictures right, START by mouse, 49152 of 49152 sectors equal, nothing behind changed, F: back as REXWRITE (`60`), a file copied back has the right MD5** | formatting with Rufus itself |
| **BOOTICE 1.3.4** | **HD0 (10.0 GB, C:), HD1 (299.7 MB, D:), RM2 (256.0 MB, F:) (`61`); Parts Manage right (`62`)** | - |

Found on XP (generic):
1. XP SP3's own check cannot read a signature with SHA-256 (measured: 80090008 with its own provider, read AND verified with PROV_RSA_AES). It gets that provider; certificates stay the system's. A file with one byte changed is still refused (80096010, seen).
2. A program that gives no place for the number of bytes made DeviceIoControl write to address 0 (Rufus fell over).
3. "Segoe UI" in a dialog's template became Tahoma Bold; toolbars of version 6.0 grew over the buttons beside them (START could not be clicked), as on 2000.

**08:55 Windows 2000: Rufus writes, BOOTICE lists all disks** - last commit 7a522368; master d5909d83 is merged (5a9a2ca0). The VM is a copy of the user's win2000test image; it needs AHCI (his AHCINT driver is in it), the stick runs on Windows' own USB drivers. 08:05 and about 08:37 the session was restarted: nothing lost.

| Program | SEEN on Windows 2000 | Open |
|---|---|---|
| **Rufus 4.16** | **signature trusted, stick listed "(F:) [268 MB]" with its USB id 46F4:0001, window and pictures right, START by mouse, 49152 of 49152 sectors equal, nothing behind changed, F: back as REXWRITE (`57`), a file copied back has the right MD5** | formatting with Rufus itself: not tried |
| **BOOTICE 1.3.4** | **HD0 (1.6 GB, C:), HD1 (299.7 MB, D:), RM2 (256.0 MB, F:) (`58`); Parts Manage right (`59`)** | - |

BOOTICE lists the floppy as "IFS: Virtual Disk" on Windows 2000 too, where the list is the system's own: that is how BOOTICE is, no fault of REX on 98 / NT 4.0.

Found on 2000 (generic, most of it counts for XP too):
1. DISK_GET_DRIVE_GEOMETRY_EX and DISK_GET_LENGTH_INFO came with XP: every disk tool of today said "no media".
2. 2000's CRYPT32 cannot read a signature with SHA-256: REXNET's set is used where the system does not know SHA-256.
3. Lists of devices with a filter of Windows 7 were refused as a whole (also on XP).
4. Segoe UI became bold Arial; image lists with flags of version 6 were not made; toolbars grew over the buttons beside them.

For the coordinator: verify_build names one problem that is not mine: ICNTEST.exe (0e9bbc1e, a probe) imports SHGetFileInfoA and cannot start on NT 3.1 / 3.5.

Next: XP, then balenaEtcher's list, SMART, the open faults of NT 4.0.

**07:55 Windows NT 4.0 SP1: Rufus writes, BOOTICE lists all disks** - his USBNT 1.3 installed with "usbinst /install"; the VM of the former worker nt.

| Program | SEEN on NT 4.0 SP1 | Open |
|---|---|---|
| **Rufus 4.16** | **stick listed, START by mouse, 49152 of 49152 sectors equal, nothing behind changed; F: is back as REXWRITE (`54`); DIR and MD5 of a file copied back right** | formatting with Rufus itself |
| **BOOTICE 1.3.4** | **HD0 (398.7 MB, C:), HD1 (1.9 GB, D:), RM2 (256.0 MB, F:) (`55`); Parts Manage right (`56`)** | the floppy as "IFS: Virtual Disk" (as on 98) |

| Windows 95 RTM, state of 06:40 | |
|---|---|
| Rufus | writes again: 49152 of 49152 equal, now with the mouse on START |
| BOOTICE | both disks |

Found on NT 4.0 (generic):
1. **NT 4.0 said "The system has detected tampering with your registered product type" whenever Rufus looked at a drive.** Nothing had been changed: Rufus copies and closes every handle in the system to find who keeps the drive open, and NT 4.0's kernel takes the closing of a copy of its own key for a change. REX refuses copies of the System process's registry keys before Windows 2000. The check itself is not touched.
2. Volumes went away with their drive letter; Rufus takes the letter away for the write. They stay now and get a letter again.
3. A disk was taken for a USB hub that had the same handle number before (REX's CloseHandle was not used by packed programs on NT 4.0).
4. "\\?\usbstor#..." and "\\?\Volume{...}" could not be opened; the status line of Rufus was empty (ETO_NUMERICSLOCAL).
5. Windows 95/98/ME: GetDlgItem(-1) found nothing, the white part of Rufus's messages was too small (`53`).

Next: 2000, XP.

**06:35 Windows 98 FE: Rufus writes, BOOTICE lists the disks** - last commit 521ce680; verify_build clean. (05:51 the machine restarted: one build and my guest were cut off; the guest's disk had one lost cluster, repaired in my copy, nothing else was lost.)

| Program | SEEN on Windows 98 FE | Open |
|---|---|---|
| **Rufus 4.16** | **no question about its origin any more; laid out right (`49`); START clicked with the MOUSE; the 24 MB image written to the stick (a copy): 49152 of 49152 sectors equal, nothing behind it changed; the list shows "REXWRITE" at once (`50`); DIR shows both files, the 9 MB file copied back has the right MD5** | formatting with Rufus itself (no image) answers with an error, on 95 / 98 not written yet; "?" in its language menu for names outside the code page |
| **BOOTICE 1.3.4** | **both disks: HD0 (10.0 GB, C:), HD1 (256.0 MB, D:) (`51`); Parts Manage: FAT16, LBA 2048, 47104 sectors, as written (`52`)** | it also lists the floppy as "IFS: Virtual Disk (1.4 MB, A:)": whether it does that on a system of today is not known to me |
| CRTEST (own probe) | WinVerifyTrust: Rufus's signature is trusted; the signer's name; AES-128, MD4, RSA right | - |

What was in the way (all generic, so it counts for more than these two):
1. **REXNET wrote names for debuggers into the process heap on 98** (a field that critical sections have on Windows NT only): any program that used certificates or HTTPS there could crash later. My finding of today, older than my work.
2. **REXNET entered its own providers in the CryptoAPI of systems that have one (98, NT 4.0, 2000)**: the system answered 8009001A for AES then. It leaves them alone now and takes its old entries out again (seen on 98).
3. Windows 9x cannot copy a registry key with DuplicateHandle (error 6): certificate stores did not open.
4. WINTRUST's decoders have other names in the registry of 1998.
5. **A file read with an OVERLAPPED was done, but its event was not set on 9x**: "Read error" in Rufus. This showed only now; 95 may have the same fault with the present state.
6. The first toolbar of a comctl32 6 program was the system's old control: the box that was 18 pixels too wide.

Next: the same once more on 95 (everything since 02:55 is untested there), then NT 4.0, 2000, XP. ME: no image among the user's files.

**04:55 Windows 98 FE (IN WORK)** - last commit 3d68a730 = my work with master 10f31b81 merged; builds, verify_build and checkconv clean; that merged state was not run on a VM yet. The VM is the user's win98FE image (a copy, /home/claude/vm/os98), his WINUSB 1.2 put in with "Have Disk".

| Program | SEEN on Windows 98 FE | Open |
|---|---|---|
| DSKTEST, FMTTEST (own probes) | hard disk, stick (bus 7, REX00000001, below hub and device), CD-ROM, volumes by name, the hub's port; FormatMessageW 9 of 9 right | - |
| **Rufus 4.16** | **starts; lists "REXSTICK (D:) [268 MB]" (`48`); takes the image; the log has a text for the missing Internet connection** | **asks "not produced by its official developer" (certificates: in work); NOTHING WRITTEN on 98 yet; the box "Boot selection" is 18 pixels too wide and covers the check mark** |
| BOOTICE | - | not started on 98 |

| Windows 95 RTM since 02:55 | |
|---|---|
| BOOTICE 1.3.4 | both disks in its list: "HD0: GENERIC IDE DISK TYPE95 (1.0 GB, C:)", "HD1: QEMUQEMU HARDDISK (256.0 MB, D:)" (`47`) |

Causes found on 98 (generic):
1. **98's InitializeCriticalSectionAndSpinCount returns whatever is in EAX: programs of today's Visual C++ ended in a loop of exceptions** (358b6765).
2. 98, ME and NT 4.0 have a SETUPAPI.DLL without disks in it, and REX's list was only used where the DLL is missing (batch 327, ae969d44).
3. **ReactOS's toolbar takes the width of its parent: in Rufus an invisible part of the icon row lay over START and CLOSE, no mouse click reached them** - on every system with these controls, NT 3.1 too. (This was the click that "did not arrive" on 95; not my mouse script.) Corrected, the click is NOT seen yet.
4. My own fault: two locks taken in both orders (DSKTEST stood still on 98; it could have happened on 95).
5. WINUSB is asked through its documented protected-mode entry now, as its own USBTREE does it.

Correction to 01:05: the WINWHEEL message ("WINMOUSE.DRV is not the active mouse driver") is no fault of WINUSB: its manual says to run INSTUSB first, which sets mouse.drv; I had used "Have Disk" only.

QEMU, for the coordinator: after a RESET (warm start) of Windows 98 the timer interrupt stays pending in the PIC (irr 11, isr 0, IF 1) and is never delivered; IO.SYS waits for ever. A cold start of QEMU always works. Seen three times on the repaired QEMU; not tried on Ubuntu's.

Next: certificates on 98, Rufus writes on 98, BOOTICE on 98, Rufus' box; then NT 4.0, 2000, XP. **ME: there is no image of it among the user's files, so nothing can be tested there.** Rufus' own formatting (partition table, FAT) on 9x is not written yet: it answers with an error.

**02:55 Windows 95 RTM: Rufus writes** (master 698873b5 is merged into wk-os: bbd91604, builds clean; that merged state was not run on a VM yet)

| Program | SEEN on Windows 95 | Open |
|---|---|---|
| **Rufus 4.16 writes an image to a USB stick** (his WINUSB 1.2; a copy of the stick, in the VM) | **24 MB image, 49152 of 49152 sectors equal, nothing behind it changed (compared on the host); afterwards Rufus and DIR show "REXWRITE" and its two files at once, a 9 MB file copied back has the MD5 of the original (`45` warning, `46` finished; `44` log of the first write)** | formatting (partition table + FAT) by Rufus itself; hot plug; a stick WITHOUT a number of the BIOS (WINF_RAWIO): the code is there, no run went through it yet |

What was in the way (all generic): (1) 95 could not lock a disk; (2) names of volumes did not work in ANSI functions; (3) **Windows 95's NTDLL has 15 empty functions, 8 of them take the wrong number of bytes off the stack (RtlAllocateHeap, RtlFreeHeap ...): callers went on with wrong registers**; (4) **"ext-ms-win-ntuser-dialogbox" was KERNEL32 on ALL systems: today's C runtime believed there were no message boxes, and a failed assertion ended a program without a word** - with this, programs that "vanish" on NT 3.1 too may show why; (5) REX's own watcher for window titles crashed slow programs in USER.EXE; (6) 95 went on with the old layout of the stick after the write (`43`: label garbage) - it mounts it again now.

Small things seen: a white strip below the text of Rufus' warning (`45`) - not looked into; a mouse click on START did not arrive once, the keyboard did (my mouse script or a fault: not known).

**02:05** - QEMU with both repairs is used by osvm.py and ntvm.py (95 booted on it since 01:22); XP x64 will start `/opt/qemu-fpu/run64.sh` (put in, not started yet).

| Program | SEEN on Windows 95 since 01:05 | Open |
|---|---|---|
| **Rufus 4.16 with a USB stick** (his WINUSB 1.2) | **the stick in the list: "REXSTICK (D:) [268 MB]", MBR, FAT; its log has the partition and the disk's signature (`41`, `42`); the Open dialog, REXIMG.IMG accepted, "ALL DATA ... WILL BE DESTROYED"** | **writing: not one sector written yet.** First "Could not open media" (a disk could not be locked on 9x), now an assertion of Rufus' own (its search for blocking processes ends early): in work |
| DSKTEST | the stick: PhysicalDrive1, bus 7, QEMU / QEMU HARDDISK / REX00000001, D: on disk 1 partition 1, USBSTOR node below hub and device | - |

Causes found: runtime DLLs were prepared before the thread-block rewrite was on and kept for other programs (Rufus crashed in OLE32; fcfecc3a); CreateFileW did not give "\\?\usbstor#..." to REXSHIM, USB hubs did not answer on 9x (181972b4).

Order from the coordinator (02:03): writing with Rufus on 95 (a copy) - Rufus' "Could not open Internet session" (0x2F83) - balenaEtcher later on 95 (Electron) - the same three on 98/ME, NT 4.0, 2000, XP. Merge master 698873b5 at the next clean point.

**01:05 Windows 95 RTM, disks and USB (item 1 of the 00:42 order, IN WORK)**

| Program | SEEN on Windows 95 | Open |
|---|---|---|
| **Rufus 4.x** | **main window right, "signed by Akeo Consulting", icons, headings (`38-w95-rufus-main.png`)** | the list with a stick ("0 devices" without one); writing an image |
| **BOOTICE** | **list "HD0: GENERIC IDE DISK TYPE95 (1.0 GB, c:)", MBR, PBR, sector editor (`39`, `40`); sector 0: the first 48 bytes equal to the image** | a stick's entry; sector editor's pale background is dotted at 16 colours |
| DSKTEST (own probe) | \\.\PhysicalDrive0: geometry, size, layout, name; device tree controller - disk - volume. With his WINUSB 1.2: the stick is PhysicalDrive1, 268435456 bytes, D: REXSTICK, files readable | the stick was "bus 0", no maker / product / serial number, "not removable": code for it is written and builds, NOT seen yet |

Causes found since 23:40 (generic): GetUserName fails without a logon on 95 (Rufus called itself unofficial); signature functions read the prepared file instead of the original; DOS memory for the disk services came from a function 95 does not have for 32-bit programs (GlobalDosAlloc now); 95 has no SetupDi disk list (made from the registry's device tree, batch 322).

For the user (WINUSB 1.2, not worked around): put in through "Have Disk" on 95, WINWHEEL says "WINMOUSE.DRV is not the active mouse driver" (mouse.drv is not set in SYSTEM.INI); the comment in winapi.h says winusbnode is 160 bytes, it is 156; the driver does not report whether a stick is a removable medium.

Known and not fixed: BitBlt from a display bitmap into a 32-bit section leaves garbage in the 4th byte on 95; REXMEDIA.DLL still has 6 places that read the thread block; the 29 functions of rexuni11.c are bound, but no test calls them; the rebuilt Wine DLLs were on NT 3.1 seen only through WPF (by the coordinator).

**23:40 Windows 95 RTM (item 1, IN WORK)** - the repaired QEMU (/opt/qemu-fpu) is in osvm.py and ntvm.py since 23:20; the faults below were seen on it, too.

| Program | SEEN on Windows 95 | Open |
|---|---|---|
| **WinRAR 7.01** | **main window right: toolbar, icons, sizes, total (`37-w95-winrar-main.png`)**; before: divide error | an archive opened / extracted; settings; the banner of its installer |
| CrystalDiskMark 9.0.3, set-up | licence page (before: access violation in OLE32) | its title bar was empty - fixed in the source, to be seen; to its end; the program |

Causes found (all generic, commits d86ad143, c7a6fedd, 34c31c20 and the next one):
1. ReactOS's OLE32 / RPCRT4 and every DLL built from Wine's sources (GDI+, WindowsCodecs, MSI, QUARTZ, REXNET ...) read and wrote Windows NT's thread block; on 95 those places are the kernel's own (+34h: the thread's flags). RexTeb for the first, the others built again (21 DLLs and REXNET.DLL; **they are new on NT 3.1, too: not tested there yet**).
2. A program prepared by an older REX was kept when the computer's clock is behind: the number of the way it was prepared stands in the file now.
3. GetDIBits on 95: garbage colour table for top-down DIBs, garbage in the fourth byte: icons in lists and toolbars were stripes.
4. 44 *W functions of REXSHIM were never reached on 95, 29 more written.
5. Inno Setup's title (WM_NCCREATE without a structure).

Not changed: runtime/rosrt/rexmedia.dll (built with FFmpeg) still has 6 places of cause 1.
Next: Rufus, IrfanView's set-up, BOOTICE's list, then the contact sheet of 95.

---- older notes of the worker os (to 21:13) ----
# os - REX on Windows 95 RTM and Windows 98 FE (branch wk-os, batches 240-259)

Updated 2026-12-22 19:50 (host time). Order: (1) what is open on 95, (2) a quick round over many programs on 95 with one picture and one line each and a contact sheet, (3) the faults one by one, (4) 98 FE the same way. master 245d7d7a is merged (ba3104b9).

VM: `osvm.py` in this folder, 640x480, 16 colours, 256 MB. Boots in 18-175 s, depending on the host's load (now 13-15 on two processors). Disk 100-250 KB/s: preparations take minutes.

## Windows 95 RTM - what was SEEN

| Program | SEEN on Windows 95 (picture) | Open |
|---|---|---|
| REX's own setup from a CD | installs to C:\REXAPPS\REX, icon, "installed" message (01); progress window (08, 09) | the new Setup to its end; Add/Remove entry; uninstaller |
| 7-Zip 26.06 | installer (02, 03); File Manager with folders, archive opened, About, Options, Copy, extraction of 13 files / 3 381 283 bytes (19-22) | folder tree in Copy; Start menu entry of the installer |
| PuTTY 0.85 | configuration, pages, About (05), Browse (27), Font (28) | no connection tried; colour dialog |
| Notepad++ 8.9.9.1 | typing, Find, menus, Preferences, languages, C++ colours (10-18), File > Open (25), Save As with its own check box (26), closes and brings the unsaved text back | "Open Folder as Workspace"; its installer again |
| BOOTICE 1.3.4 | its window (29; the font was too big, fixed since) | **its disk list is empty**: Windows 95 has no \\.\PhysicalDriveN |
| Everything 1.4 | its window (30) | crashed when closed (fixed in the source, to be seen); 0 objects (a folder must be added on FAT) |
| **WinRAR 7.01** | installer (32), its options (33), "successfully installed" (34), Start menu group (35) | **WinRAR.exe itself: divide error (36)** - its toolbar pictures are PNG files through GDI+, it gets none; the banner of the installer is missing for the same reason. IN WORK |
| IrfanView 4.76 setup | - | ends silently: the wizard's sheet is not made. IN WORK (probe PSTEST: also without any hook) |
| Rufus 4.16 | - | ended silently: seven NTDLL functions were missing (written, to be seen) |

### Function lists of three games (IMPSA, IMPVC, IMPXXL of the coordinator)
To be run next; numbers here.

## Faults found and fixed since 17:00
* File dialog object of Vista with the program's own controls (batch 243) - SEEN (23-26).
* UNICOWS.DLL (Microsoft Layer for Unicode) answered by REXUNI - SEEN (Everything's window).
* NTDLL for the systems based on DOS (batch 244, 154 functions) - not seen yet.
* Fonts of later systems became the bold System font - SEEN fixed (32: WinRAR's installer; before: 31).
* RegQueryValueExW gave a wrong size without a buffer - SEEN fixed (32: "C:\Program Files\WinRAR").
* Control messages wrote through a stray pointer when the item's mask had no text - not seen yet.

## Test machine
* QEMU with `aio=io_uring` makes Windows 95 stand still sooner or later (a disk interrupt is lost, the kernel waits for a page for ever). `AIO=threads` is the setting for 95 (osvm.py has it).
* CD drive on the disk's own IDE channel: ESDI_506.PDR's interrupt handler returns with its stack 4 bytes off under load. The VM runs without a CD drive.
* C:\OSHLT.VXD (mine) halts the processor while Windows 95 is idle; not part of REX.

## Found, not fixed yet
* A program started from a CD or a folder that cannot be written: "Could not prepare the application: write failed" (all systems).
* 7-Zip's and WinRAR's items do not appear in Explorer's context menu on 95 (no error message either): Explorer is not prepared, the extension DLLs need newer functions.
* PeaZip cannot be had from here (GitHub releases and SourceForge are closed).
- 13:26 coordinator: EDGETST.EXE natively on XP -> /home/claude/out/os/EDGETST.XP.TXT (being done now); merge master 26261000 at the next commit
- 13:36 EDGETST.XP.TXT is there: XP SP3 natively, Windows Classic theme (colours h=ffffff f=c8d0d4 s=808080 d=404040), 8193 lines, last line E0f Ff81f
- 13:45 coordinator: after balenaEtcher and before the compilers: Windows' own classic programs (mspaint, notepad, calc, wordpad, charmap, sndrec32, sol/winmine/spider/pinball, taskmgr, regedit of 2000 and XP) through REX on NT 3.1, 98, 95, NT 4.0, 2000; files only VM to VM, never into repository/package/pictures folder; pictures at the end of each

## 14:45, 23 Dec - balenaEtcher's list right on NT 3.1, NT 4.0, 2000, XP, 98 (no stick); CrystalDiskInfo right on 98
Commits f2c83c42, 06d16cb2, adcc354a.
- CrystalDiskInfo on 98 (picture 69): GetDeviceCaps told it 32 bits (the true-colour view, late261), CreateCompatibleBitmap still gave 4 bits; it compared the two and drew no label, tab or button. The view is of one piece now on every system. Also: batch 331 (pattern of edit fields) on 9x; a program prepared under its short name (Explorer of 9x) is found again under its long one.
- balenaEtcher's list (its own list.cpp, compiled as DRVLIST.EXE): XP's driver says yes to properties 2-13 and writes nothing (sector size was stack garbage) -> refused / answered from IDENTIFY; 2000: removal policy; NT 4.0: hard disks were "read-only" (ATAPI.SYS and MODE SENSE), box "drive not ready" for USBNT's empty places; 98: adapter description (Windows' own disk was not marked "system").
- EDGETST.XP.TXT is there.
Next: the list on 98 with a stick and on 95; SMART on 95; then Windows' own classic programs (coordinator 13:45); then compilers (LANGS.md).
- 15:15 coordinator boots vm/nt/xp himself: hands off that machine until he writes again (RS.EXE is settled)

## 15:50, 23 Dec - carrying on after the server's restart
Last commit 80cc5321 (master 326675e2 merged). Own temporary files in /tmp/os cleared: about 140 MB back (322 -> 187 MB; one snapshot left, w95-clean.raw, 147 MB). /tmp/nt (165 MB) belongs to the former worker `nt`, not to me: left alone.
Seen on 95 (his AHCINT9X 1.8 put in): CrystalDiskInfo with SMART through ASPI (picture 70: fields grey); with the stand-in for large pattern brushes the fields are right, the title had a field's frame -> mended in 80cc5321, being looked at now. balenaEtcher's list right on 95 and on 98 with a stick.
Next: Windows' own classic programs of 2000 and XP on NT 3.1 (D:\W2K, D:\WXP are on my NT 3.1 guest's disk), then 98, 95, NT 4.0, 2000; then compilers.

- 16:20 coordinator: (1) XP's own games from vm/nt/xp (yours again): pinball, sol, freecell, spider, winmine, mshearts (Internet Games as far as they start), NT 3.1 first, then 98, 95, NT 4.0, 2000; (2) Windows 7 games from Microsoft's own evaluation ISO by HTTP ranges (never whole; URL in his message: care.dlservice.microsoft.com .../evalx/win7/x86/EN/7600.16385.090713-1255_x86fre_enterprise_en-us_EVAL_Eval_Enterprise-GRMCENEVAL_EN_DVD.iso, http; reader /tmp/net4/vs/udfr.py), into /home/claude/dl/w7games, no patching, no bypass of a licence check: a game that refuses on licence grounds is written down and left; (3) then compilers. Tell the coordinator when a round of pictures is ready.
- Seen 16:15 on NT 3.1 (2000's programs): Calculator, Notepad, Character Map, Solitaire, Minesweeper, FreeCell, Sound Recorder, Paint, Media Player, CD Player, Registry Editor's export right; WordPad as small as a window can be (edge taken off -> no WM_SIZE; mended in shimapi158.c/80.c, not seen yet); Task Manager: missing functions (batch 334, being written).

## 18:20, 23 Dec - Windows' own programs on NT 3.1, compared closely with the originals (coordinator 16:55)
Commits 031223a1 (batch 335), 694d80e1 (336: scripts of a font, WordPad's boxes are filled), a95912cb (337, 338: Calculator of XP / 2000: colours, "sqrt", figures at the right, normal font).
What I had called right was not: the Calculators had bold black keys and the number at the left. Every program is put beside its own picture on 2000 / XP now, enlarged.
Next: the rest of 2000's programs beside the originals, XP's natively (vm/nt/xp), then 98, 95, NT 4.0, 2000; then the Windows 7 games; then compilers.

## 20:20, 23 Dec - round of pictures on NT 3.1 ready: 74 (XP's games, played), 75 (XP's programs), 76 (2000's programs), 77 (Pinball: XP itself at 16 colours beside NT 3.1)
Commits 7687579a, 86cd4b0f, 42f63ea8 (last).
- **Pinball is right**: XP itself at 640 x 480 puts the title above the screen's edge too (the game centres itself with the menu's height taken off), and XP at 16 colours shows the same colours (picture 77). A ball played: 10000 points.
- Spider, FreeCell, Hearts, Minesweeper, Solitaire played a few moves; compared with XP (vm/nt/xp, classic look) window by window.
- Mended on the way: engraved pictures of disabled toolbar buttons, bold System font in MFC's boxes, Calculator, WordPad's boxes, programs that stood behind Program Manager with a grey title.
- Internet Games (zClient): the starter runs, says "unable to start" as long as ZCLIENTM.EXE is not registered (Windows' set-up runs /RegServer); /RegServer hangs in COM here (ACTXPRXY) - to be looked at again with Wine 11's OLE32 / RPCRT4 (coordinator is moving them).
Open, small: the focus in Task Manager is on the tabs, on XP / 2000 it is on the list (grey instead of blue selection); Media Player's second tick mark; "?" About box of NT 3.1 cuts "Space Cadet"; HKEY_CURRENT_CONFIG has no subkeys on NT 3.1.
Next: the same on 98, 95, NT 4.0, 2000.

## 22:20, 23 Dec - Windows 98: XP's Task Manager; master 72b5174f merged; Windows 7's games stop at the licence question
Commits 3c8930d8, e910c3fe, bc6e3324 (merge), and the one of 22:20.
- **Task Manager of XP on 98**: runs now (fell before): number 245 of SHELL32 is another function there; processor time, memory, cache, memory of each process right; one icon beside the clock instead of thirteen (hidden icons). Open: its list of programs is still empty.
- **CLB.EXE on 98**: 1-29 right, 30 and 31 gave the brush instead of the number -> mended in rexuni8.c, to be seen again. 95, NT 4.0, 2000 to come.
- **Windows 7's games** (order 3): all nine are unpacked from Microsoft's evaluation ISO (97 MB, /home/claude/dl/w7games; 79 MB read by ranges in 5 s, wimr.py). Each asks SLC.DLL `SLGetWindowsInformationDWORD("Shell-InBoxGames-<name>-EnableGame")` and ends when Windows' licensing service does not say 1 (FreeCell.exe 0102f197). That is a licence check: no answer is made up for it, so they stop there. REXSHIM's stand-in for that function takes the wrong number of arguments (mingw's import library is wrong): to be mended, it has to fail cleanly.
Next: the task list on 98, then the games and 2000's programs there, 7-Zip and Notepad++ once on 98 and NT 4.0 (new OLE32), CLB on 95 / NT 4.0 / 2000, Internet Games' /RegServer.
