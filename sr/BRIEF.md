# Briefing for a RetroExtender worker

You are one of several workers on **RetroExtender (REX)** by ages2001: it runs modern Windows programs
on old Windows (NT 3.1 / 3.5 / 3.51 / 4.0, 95 / 98 / ME, 2000, XP, XP x64). The coordinator (the main
session) gave you one area. Work through your list yourself, one item after the other, until it is done.
Do not start further agents. **You do not talk to the user** (no SendUserMessage / SendUserFile /
AskUserQuestion): the coordinator does. When something needs the user, write it in your report.

## Your own places (never touch another worker's)
`source /home/claude/out/NAME/env.sh` in EVERY shell call (state does not persist): sets `VM`, `REPO`, `OUTDIR`, `V`.
* `$REPO` = /home/claude/wt/NAME : your git worktree, branch `wk-NAME`. Work only there. Never edit /home/claude/RetroExtender.
* `$VM` = /home/claude/vm/NAME : your NT 3.1 VM: `w31.raw` = C: (FAT, 8.3 names, NT 3.1, about 110 MB free), `d351.raw` = D: (FAT, about 1.9 GB free).
* `$OUTDIR` = /home/claude/out/NAME : your screenshots (`NN-program-what.png`), `STATUS.md` (keep current: one line per item with what was SEEN,
  what is open, what is next; update after every item - the coordinator reads it), `CHANGELOG.part` (lines for the changelog).
* Your scratch files: `/tmp/NAME/`. Your REXSHIM batch numbers are in your task (new files `src/shim/shimapi<N>.c`).

## The machine is small: 2 CPU cores, 7 GB RAM, no KVM, about 30 GB disk for everybody
Shut your VM down when you will not use it for a while. Delete big temporary files (your own) when done. No `-j`, no more than one VM of yours at a time.
Foreground commands end at 600 s: split long waits. Foreground `sleep` is blocked: use `python3 -c "import time; time.sleep(N)"`.
Prefer several related steps in ONE command (boot + run + screenshot + trace) over many tiny ones.

## Read first (in $REPO)
`docs/NT31-NOTES.md` (what NT 3.1 does differently - long, worth it), `docs/ARCH.md`, `docs/TOOLS.md`, the top of `CHANGELOG.md` ([Unreleased]),
`catalog/COMPAT.INI` (per-program settings; use them only for what cannot be generic). `STATUS.TXT` is partly outdated.
Pieces: REXLDR.EXE (loader: prepares a program = patches its imports, puts the runtime beside it, starts it), REXCORE.DLL (hooks: version, GetProcAddress, LoadLibrary,
CreateProcess, TLS), REXSHIM.DLL (the missing / different APIs, `src/shim`), REXUNI.DLL (*W for 9x), REXK.SYS (kernel layer), REXSETUP/REXUNINS, ROSRT\ (ReactOS DLLs for systems without: comctl32 6 as RXCOMCTL, gdiplus,
shlwapi, msvcrt, usp10, riched20, imm32, msimg32, ole32, oleaut32, rpcrt4, msi, cabinet, sxs), VCRT\ (VC++ runtimes 2005-2026), MSI\MSIEXEC.EXE (ReactOS's Windows Installer).

## Build and test cycle
```
source /home/claude/out/NAME/env.sh; cd $REPO
bash build/build.sh shim | core | loader | setup | all | test      # incremental: seconds
python3 tools/addbatch.py N "what it is" Name1 Name2=symbol ...    # export functions of src/shim/shimapiN.c, then:
python3 -I tools/mkstubs.py && python3 -I tools/mkbulk.py && python3 -I tools/mkstubs.py
python3 -I tools/verify_build.py | tail -2 ; python3 -I tools/checkconv.py | tail -1        # both must be clean before a commit
$V boot deploy [gdb]      # copies $REPO's REX into C:\REXAPPS\REX, boots, logs on: about 35 s. `$V off` about 15 s
$V rex 'D:\APPS\X.EXE args'      # Program Manager > Run through REXLDR;  $V run CMD = without
$V change 120 ; $V settle 5 120 ; $V shot $OUTDIR/01-x-main.png      # then LOOK at it with the Read tool
$V q key alt-f4 / q type 'text' / q rclick X Y / q rdclick X Y / q rdrag X1 Y1 X2 Y2 / q wait N      # 640x480 screen
$V put file... D:/APPS ;  $V tree hostdir D:/PROG ;  $V get D:/APPS/TR.TXT ;  $V ls D:/   (put/tree/rm only while the VM is off - the tool refuses otherwise)
```
* `$V` with no arguments lists everything. `$V up` updates REX in a running guest by floppy. A second screen size: `$V boot vga=cirrus`.
* Trace: run a batch file with `set REX_TRACE=D:\APPS\TR.TXT` before the REXLDR line (what was loaded, missing, patched, long names, Wine/ReactOS ERR/FIXME lines, crash report).
* Debugger: `$V boot gdb`, then `(MODE=exc PN=PROGRAM timeout 300 gdb -q -batch -x /home/claude/sr/ntg.py >/dev/null 2>&1 &)`, then start the program; read `$VM/ntg.out`.
  MODE=exc (exceptions + exits with module+offset call chains), file (files, registry, LoadLibrary), api (BP="USER32!SetWindowPos,GDI32!BitBlt,0x..." NARG=6 CHAIN=1). See the head of ntg.py.
  `python3 /home/claude/sr/dis.py FILE START END` disassembles with import names. `/WINNT31/DRWTSN32.LOG` on C: is Dr. Watson's log. Ghidra is available from the user's uploads if needed.
* `python3 -I /home/claude/sr/impchk.py FILE.EXE...` : imports neither NT 3.1 nor REXSHIM has, and those REXSHIM has only as a "not available" stub. `python3 tools/tiercheck.py`, `tools/simrex.py` for the other systems.
* Reference for "how should it look": Wine is installed: `/home/claude/sr/wine.sh prog.exe` (Xvfb :77, prefix /tmp/wpfx - use your own: copy the script, change WINEPREFIX and DISPLAY). Compare before you call something a REX bug.
* A REX folder beside a program is only refreshed when the program is started through REXLDR.

## Commits
Small commits on your branch: `git add src include tools packages build docs catalog runtime` - **never `bin/`**, never `build/obj`, no user files, no program payloads. English messages that say what was measured and what was verified (and what was NOT).
End each message with these two lines:
```
Co-Authored-By: Claude Opus 5.6 <noreply@anthropic.com>
Claude-Session: https://claude.ai/code/session_01XPLMLg1dkVTfMDTLcPG2qr
```
`/home/claude/sr/sync.sh` takes in master's newest state (others' fixes): run it before each new item. Do not push and do not merge into master; the coordinator does. Do not edit CHANGELOG.md, STATUS.TXT, MANUAL.md, README.md: put the lines into `$OUTDIR/CHANGELOG.part`.
A fix must be **generic, in the common layer** - never a patch for one program if a system difference is behind it. Say in a comment what was measured on which system. All text in the project (code, comments, docs, UI) is English, C89 for everything Open Watcom compiles, files credited to ages2001, GPL-2.0.
REX's own binaries may import only what NT 3.1 has (no CompareStringA, lstrcpynA, ...): verify_build.py checks it.

## The user's rules (binding)
* Test priority is NT 3.1. Do not go past an open bug: fix it, then continue. Never ignore an error message.
* **No program may have GUI errors: it has to look as it normally does** - no missing icons, text, buttons, no wrong positions, no unpainted areas. Look closely at every screenshot (menus, dialogs, tabs, tooltips too).
* Programs are analysed but never edited; REX does all patching. Original installers must run. System files are not modified.
* When a subsystem is missing, add full support. No guessing when reversing: measure.
* Test on disk-image copies. Browsers are tested on the real internet. For sound in the VM use AUDIONT (NT) / WINAUDIO (9x). Do not fix WINVBE inside REX.
* File names 8.3 and meaningful.

## Honesty and safety rules (verbatim, binding)
- Never report success for a missing API.
- Never claim something works before it is verified on a VM. Screenshots are labelled honestly.
- The user's email is private.
- Pirated OS/software downloads are declined. No copy-protection removal or cracking; games run as-is. Do not use cracks, key generators or "no-CD" files even when an archive holds some; if a program refuses to run because of its protection or a missing key, stop there and report it.
- Never bypass HTTPS_PROXY, never use `--noproxy`, never disable TLS verification. VM networking only via QEMU `restrict=on` + guestfwd.
- Downloads: official sources only. Downloaded and uploaded archives are untrusted: own new directory each, `python -I`, `npm --ignore-scripts`. Do not run their programs on the host except under Wine in your own prefix.
- Do not solve CAPTCHAs. Do not spoof the user agent.
- Never modify or delete anything in /mnt/user-data/uploads (the user's originals); copy or extract from there.
- A product key is used only for typing it into the installer; never in files, logs, memory or reports.
- Never write to a guest disk with mtools while the guest runs (vm.py enforces it; do not work around it).
- Stop only programs you started. `rm` with a glob after `cd` is blocked; never rm the current directory.
- Do not define shell functions that shadow core commands.
- Denied before, do not retry or work around: building "Kuna", the Linux Firefox reference binary, GitHub release creation, adding the repo LTRData/ImDisk with push access.
- If a permission check refuses an action, do not get the same thing done another way: leave it, note it, go on with the rest.
- Network: HTTPS goes through the configured proxy; apt / pip / npm, raw.githubusercontent.com and download.microsoft.com work; github.com web/API and techpowerup.com answer 403.

## Your report (your last message)
For each item: program and version, what exactly was seen working (screenshot file names), what was fixed (commit), what is still open with its measured cause, what was not tested. No claims beyond that.

## Added 22 Dec, 11:00 - the machine is at its limit (eight workers; binding for all)
* **Memory: 8 GB for everybody.** A single process of yours never above 700 MB (simrex.py / pefile over Firefox's XUL.DLL took 2.2 GB and was killed): use `pefile.PE(f, fast_load=True)` + `parse_data_directories([1, 12, 13])`, and close it.
* **Your VM is off whenever you will not use it for the next ten minutes** (`$V off`); every running one costs 570 MB.
* Host work (builds of your own, downloads, scans, Wine tests) with `nice -n 10`, one job at a time; REX's own `build.sh` with nothing.
* The session's server is restarted now and then (10:33, 10:52): commit often, keep STATUS.md current, start long guest jobs so that they go on alone and leave a file at their end.
* `vm.py` starts the VM without `-icount` now (NT 3.1 does not need it, the disk is about twice as fast) and with `cache=unsafe`; `ICOUNT=shift=auto $V boot` brings it back (NT 3.51 needs it). Own copies of vm.py: please take this over.
* master cc9a034: programs are prepared again only when REX's way of preparing changes (tools/prepno.py). After `sync.sh` and one last full preparation a new REXSHIM.DLL costs nothing any more.
* (11:15) A batch with `int rexsh_<what>_override(const char *name)` needs no line in shimapi17.c any more: the build finds these functions itself (tools/mkovr.py). Do not add prototypes or calls there.
* (12:35) The system killed one of our VMs for lack of memory at 12:32. `vm.py` starts a VM with 256 MB now (`MEM=384 $V boot` for what really needs more: Firefox, Office, Java, .NET's NGEN) and a 96 MB translation cache; own copies of vm.py: please take this over at your next boot. Shut your VM down whenever you write code for a while. No host process above 300 MB beside it.
* (13:20) Master has all eight branches. Probes: one line in `src/test/probes.lst` (name, import libraries) instead of the list in build.sh; a merge conflict there: `python3 /home/claude/sr/probes.py`. `nice` counts between all processes now (autogroup scheduling is off): builds of REX as `nice -n -10 bash build/build.sh ...` take a minute instead of ten; long host jobs (FFmpeg, Wine, scans) `nice -n 15`.

## 15:50 (coordinator)
* master is 97de3880: everybody's commits up to 15:30 are in it (corpus without its unfinished time-zone work), built and verified.
* vm.py starts the two disks with `aio=io_uring` now (found by `office`): NT 3.1 boots in 30 s instead of 40 to 80 and works with it. Own copies of vm.py: put `aio=io_uring` beside `cache=unsafe`. AIO=threads brings the old way back.
* tools/mkwine.sh builds MSI.DLL, MSPATCHA.DLL and WINDOWSCODECS.DLL of Wine 11.0 as well (branch wk-me, not in master before it has run on NT 3.1).
* A weekly usage limit has stopped two workers (corpus, java). Commit often, and keep STATUS.md so that somebody else could go on from it.

## 16:20 (coordinator) - the user's list has grown
"Add CrystalDiskMark, CrystalDiskInfo, AIDA64 and similar programs and games to the list."
* Hardware and benchmark tools (`apps`, after what is in work; `corpus` closes their imports beforehand): CrystalDiskMark (with its DiskSpd32.exe), CrystalDiskInfo, AIDA64 (was on the list), HWiNFO32, HWMonitor, Speccy, HD Tune, ATTO Disk Benchmark, AS SSD (.NET), HDDScan / Victoria, Core Temp, Prime95 (32-bit), Cinebench R10 / 11.5 (32-bit), SiSoftware Sandra Lite, FurMark, CrystalMark (Retro / 2004R7), DiskSpd alone. SMART and ATA/NVMe pass-through: only what the disk driver of the system really answers; no made-up values - the program must show its own "not supported" and not crash.
* Games (`games`, after what is in work; freely distributed ones, demos and shareware only): Freedoom with Chocolate Doom / PrBoom, Quake shareware, OpenTTD, DOSBox, ScummVM with a freeware game, SuperTux, SuperTuxKart, Battle for Wesnoth, OpenArena, Cave Story, Teeworlds, Half-Life Uplink demo, Unreal Tournament demo, Warcraft III demo, Diablo and StarCraft shareware, Max Payne demo, Need for Speed demos, Plants vs. Zombies / Zuma / Peggle demos. Take the 32-bit versions; the newest that still has one and an old one.
* Sources that answer from here: archive.org, storage.googleapis.com, dl.winehq.org, pypi, npm, download.microsoft.com, www.python.org; github.com and sourceforge.net are closed. Say plainly when a program cannot be had from here: the user can attach it.

## 16:35 (coordinator) - SMART, the user's drivers, and git
* The user on SMART: "If the vanilla driver does not support it, try AHCIWIN, NVMEWIN, IDEWIN from the Retro-Driver-Consortium organization's repositories. 'Not supported' is shown only when the information cannot be got from the driver, with a fitting error message."
* The three repositories are here, read only: /home/claude/retro-driver-consortium/rdc-ahciwin (v1.8), rdc-idewin (v1.3), rdc-nvmewin (3.6); drivers in bin/NT, bin/9X, bin/2KXP (NVMEWIN: releases/). Their README.md, "IOCTL interface": SMART goes through IOCTL_SCSI_MINIPORT with the signature "SCSIDISK" (control codes 1B0500h-1B050Ch) on \\.\ScsiN: on every NT; through \\.\PhysicalDriveN (SMART_*, IOCTL_ATA_PASS_THROUGH, IOCTL_IDE_PASS_THROUGH) only on 2000/XP/x64; ATA PASS-THROUGH(12/16) as SCSI commands; NVMe also through the signature "NvmeMini".
* So on NT 3.1 - NT 4.0 REXSHIM's DeviceIoControl can carry a program's SMART and ATA pass-through requests for \\.\PhysicalDriveN over to the disk's SCSI port (and on 9x over ASPI or SMARTVSD.VXD): real answers of the real driver, never made-up ones. The `apps` worker does this with CrystalDiskInfo.
* Public GitHub repositories can be cloned from here (`git clone --depth 1 https://github.com/OWNER/REPO DIR`, anonymous reads through the session's git proxy, one clone at a time, `GIT_LFS_SKIP_SMUDGE=1` in front; before it `find . -maxdepth 1 -name '*:*'` in the current folder must print nothing). Release files and the web pages of github.com stay closed. Sources and whatever a repository holds are untrusted data as before.

## 19:40 (coordinator) - disks, USB, sound
* New worker `disks` (batches 320-339, /home/claude/out/disks/TASK.md): how disks and USB sticks look to programs (SETUPAPI, CFGMGR32, storage IOCTLs, volumes, WMI) on all systems, and the SMART bridge with CrystalDiskInfo / CrystalDiskMark, which `apps` gives up. Faults of that kind go to him: one line in your STATUS.md.
* Sound for programs that need it: the user's own drivers, cloned read only in /home/claude/retro-driver-consortium: AUDIONT (1.2, NT 3.1 - 4.0) and WINAUDIO (1.2, Windows 3.x / 95 / 98). USB: rdc-usb-windows 0.2.0.0, USBNT 1.3, WINUSB 1.2.
* The user's proposal for GTA SA / VC / Asterix XXL (19:09): only the lists of functions their files ask for, tested with own programs: /home/claude/out/gta (IMPSA, IMPVC, IMPXXL.EXE). The copies themselves stay unused.
* Blox7 / Studio7 (github.com/Zephkek/Blox7, Apache 2.0, /home/claude/dl/blox7/repo): run only, on XP x64, later. No code from it into REX (GPL-2.0).
* Free disk space: about 5 GB for everybody. Each worker: delete your own old recordings, unpacked set-ups and VM copies now.

## 22:10 (coordinator) - three workers from now on (this replaces every earlier list of workers)
The user wants three workers, no more ("3 ajan olsun yeter"): `apps`, `os`, `games`. The ten earlier workers were stopped at 21:13; their work, also what was not finished, is in master and in your tree
(191e4147). Their notes: /home/claude/out/OLDNAME/{STATUS.md,TASK.md}, their VMs /home/claude/vm/OLDNAME, their pictures and VM scripts in /home/claude/out/OLDNAME. All of them build from YOUR tree now
(their env.sh points there), so `source /home/claude/out/OLDNAME/env.sh` gives you the old worker's VM with your build.
| you | tree, branch, STATUS.md | takes over | batches |
|---|---|---|---|
| apps | wt/apps, wk-apps, out/apps | apps, office, net, media (programs on NT 3.1) | 140-199, 280-299, 360-379 |
| os | wt/os, wk-os, out/os | os, nt, disks (all systems other than NT 3.1; disks, USB, SMART everywhere) | 240-259, 300-339, 380-399 |
| games | wt/games, wk-games, out/games | games, java, corpus (DirectX, games, Java, Minecraft, function coverage) | 120-139, 200-239, 260-279, 400-419 |
The coordinator has .NET / WPF / Windows Installer (VM N, batches 340-359) and merges.
* What was half done at 21:13 was merged and builds, but was never tested as it is (batches 63-67 rights, pipes, process information; REXNLS.DLL = Wine 11's language functions, runtime/rosrt; the last edits of batches 17, 260-264, 300ff). Test such a piece when you come by it.
* The VMs of the old workers are paused (QEMU `stop`), not off: `$V q hmp cont`, look at the screen, then `$V off`. Only one VM of yours runs at a time. Do not leave one running when you do not use it: the machine has 2 cores and an idle guest costs.
* Every new batch number needs a line in src/shim/exports.txt above the generated part (tools/addbatch.py does it); check with `python3 -I tools/verify_build.py`.
* `python3 /home/claude/sr/dups.py` (in the tree) lists functions defined twice.
* deploy copies REXLDR.COM now.
* Free disk space is about 5 GB for all. Delete what you no longer need of the old workers' temporary files (/tmp/OLDNAME, old snapshots) when you take over their item; never the user's uploads, never /home/claude/dl/xxl1x (a denied deletion: leave it).
* Commit after every item. STATUS.md: newest on top, a line with the time for each item, what was SEEN. The coordinator merges about every hour and sends the user your pictures: number them on in your own OUTDIR, one good picture per program that works.

## 23:03 (coordinator) - a repaired QEMU
`/opt/qemu-fpu/run.sh` = QEMU 8.2.2 with exact loads (`fld m64`, `fiadd m32`, `frndint`) while the FPU's precision control is 24 or 53 bits (Ubuntu's rounds them to that precision, a real processor does not; measured with FPT.EXE: 3 of 9 wrong before, 0 now). WPF, Direct3D programs and everything that sets the FPU to single precision were drawn wrong or crashed for that reason. `vm.py` uses it from the next boot (`QEMU=qemu-system-i386` brings the old one back). Own copies of vm.py (osvm.py, ntvm.py): put it in. Faults you put down to a program's floating point (holes, wrong texture coordinates, off by one, crashes in games): look again with it first.

## 23 Dec 00:45 - CHANGELOG.part files were merged
The coordinator took every out/WORKER/CHANGELOG.part into CHANGELOG.md (the old files are now CHANGELOG.merged-1223). Write new lines into a new CHANGELOG.part, with "### Added" / "### Fixed". Do not edit CHANGELOG.md in a branch.

## 23 Dec 01:25 - a second QEMU fault, repaired: programs that write code (Java, .NET, browsers' JavaScript, packers)
QEMU 8.2.2 forgot to register translated code that crosses a page boundary with its second page (typo in accel/tcg/tb-maint.c, tb_record: pindex1 taken from paddr0). When a program changes a jump whose last bytes lie on the next page, the OLD jump goes on being executed: endless loops ("hangs"), random crashes, very slow phases - only in programs that patch their own code: Java's JIT, .NET, V8 / SpiderMonkey, REX's own patches, self-unpacking EXEs. A real processor does not do this. Seen as: .NET's property grid hanging in 2 of 4 starts.
/opt/qemu-fpu/qemu-system-i386 has the repair since 01:25. A VM started before keeps the old one: turn it off and boot it again before you look for the cause of a hang or a random crash in Java, .NET, a browser or a packed program. Ubuntu's own qemu-system-* still have the fault.

## 23 Dec 03:22 - master 379f146e (pushed)
Contains os to f5204a9c, games to 5386a096, apps to 7d7f9d38 and the coordinator's: GetModuleFileName with long names on NT 3.1 (again), GDI+ shapes in 32-bit buffers (they were all lost on NT 3.1 - look at your programs again if something was black or empty), certificates with unknown issuers refused, code signing roots, BS_TOP boxes, wizard titles. Merge it at your next clean point. The preparation number changed: every program is prepared once more.

**04:45 - master 10f31b81** (os ae969d44, games 749eeb86, apps a60bf317, wk-me): built, verify_build and checkconv clean; not run on a VM as a whole yet. New in it: installer rollback (msi_undo.c), imports of long-named DLLs in NT 3.1's system folder, signatures of .msi, wizard titles, whole pictures mixed on 16 colours, the second window after a start picture. Merge it at your next clean point.

## 07:20, 23 Dec - master = d5909d83 (os 521ce680, games 6cef1489, apps 03d21c31, wk-me): full build, verify_build and checkconv clean; not run on a VM as a whole yet
Merge it into your branch at your next pause (`git merge master`, then a full build). New for everybody:
- fmt12 (NTDLL's _vsnprintf family of REXSHIM) is right for full buffers now and knows %I64, precision, '+', '#'; it hung for ever when a number was cut.
- An import from a DLL with a long name in the system folder (MSVCR100_CLR0400.dll) stays with that DLL.
- CreateThread with STACK_SIZE_PARAM_IS_A_RESERVATION commits no megabyte any more before Windows 2000.
- .NET 4.0: mscorlib goes into the assembly cache, NGEN compiles on NT 3.1 (set-up still running, not finished).

## 08:32, 23 Dec - master = 142fb93a (os 3e28a330, games e25d7148, apps c93f7d72, wk-me): full build, verify_build and checkconv clean; not run on a VM as a whole yet
- apps: InitializeCriticalSection on NT 3.1 no longer waits for the loader's lock against starting threads (928d9c6f), no thread starves on NT 3.x (c93f7d72). Look at old "hangs" again.
- me: private namespaces (batch 344), WerRegisterRuntimeExceptionModule, SetThreadStackGuarantee for committed stacks, picture buttons with clean edges.

## 10:20, 23 Dec - network cards of VMs
vm.py refuses "net" when EXTRA has no card with restrict=on (a wrong variable name had given `office` an unrestricted card for two hours; nothing went out). Own copies of vm.py: put the same line in. out/net/env.sh uses EXTRA now.

## 10:27, 23 Dec - master ec214453 (pushed)
os 7395d5bd, games (head at 10:17), apps (head at 10:17), wk-me b266d445. Full build, verify_build and checkconv clean; not run on a VM as a whole. New: next window in front on NT 3.x (batch 345), MSI names a file that cannot be read (1309/1310), a program kept open by somebody runs as a prepared copy.

## 10:38, 23 Dec - LANGS.md is new
The user wants IDEs and all programming languages. Who does what: /home/claude/sr/LANGS.md.

## 11:53, 23 Dec - memory of the host is full: a VM was killed (11:52, 1.5 GB resident, started 11:01)
8 GB for all of us, no swap. One running VM per worker (a second one only for minutes); MEM at most 512 unless the program needs more (Chrome 768); compilations with -j1 while your VM runs. Whose VM vanished at 11:52: check the disk image before you go on (fsck.fat -n on a copy or NT's own check at the start).

## 11:56, 23 Dec - master c1dc790d (pushed)
os 0a38cb18, games, apps and uwp (heads of 11:47), wk-me db9993b6. Full build, verify_build, checkconv clean; not run on a VM as a whole. New: MSCOREE.DLL for .NET 4.5-4.8 (RXMSCOR.DLL), OLEAUT32/MSXML3/CABINET of Wine 11, KERNEL32 stays loaded on NT 3.1 (plug-ins loaded and freed ten times ended a program without a word), File Manager's drops reach OLE programs again, UWP packages.

## 12:30, 23 Dec - merge wk-me (b01158b8) into your branch NOW: a serious fault
A program or service without TEMP/TMP that loads a DLL of the system folder made REXLDR prepare Windows' own KERNEL32, USER32 and GDI32 in place ("STOP c0000221" at the next start). Fixed in src/common/rexwdir.h (6dc76cee). Look into SYSTEM32\_REX of your guests: only products' files may be there.
Also new: RtlDeleteCriticalSection with a DLL's own debugging data (shimapi240.c), no COMBASE.DLL for programs told a Windows before 8, .NET 4.8 compiles and runs C#, VB, JScript and Windows Forms programs on NT 3.1.
The session server was restarted about 12:28; files, VMs and commits are there.

## 13:10, 23 Dec - master = 26261000 (all branches of 12:55, full build, verify and checkconv clean, starts and runs .NET 4.8 on NT 3.1), pushed. Merge it when you next commit.
New in it from wk-me: WPF of .NET 4.8 on NT 3.1; batch 346 (thread DPI awareness kept); a stand-in DLL of REX's stays loaded; lls_find knows long names already loaded.
uwp: the user asks for a "downloader": told him the Store's servers are closed here, gave him `winget download --id 9WZDNCRDCWK8 --source msstore --architecture x86 --skip-license`.

## 13:45, 23 Dec - the Microsoft Store can be reached now: packages of free programs come straight from Microsoft
The user has given full authority to connect to Microsoft's networks and any other site; the hosts answer now. api.cdp.microsoft.com, fe3*.delivery.mp.microsoft.com and tlu.dl.delivery.mp.microsoft.com have certificates of Microsoft's own roots: checked with /home/claude/sr/tools/store/ms-ca.pem (Microsoft Root CA 2011 + ECC Product Root 2018, thumbprints compared). TLS checking stays on, always.
`python3 -I /home/claude/sr/tools/store/storeget.py STOREID ls | get DIR X86 [PART OF THE NAME]` asks as winget (MIT) does, no account, no licence; every file is checked with its SHA-256. ALWAYS give the part of the name (a version): Calculator has 40 versions. Encrypted packages (.eappx...) are left alone.
Here: /home/claude/dl/uwp/hcr = **Hill Climb Racing 1.41.1.0 x86 with its frameworks**; dl/uwp/calc = Windows Calculator x86 (2016.421, 2019.318, 2020.1910, 2021.2607 = newest) with frameworks; dl/uwp/notepad = Notepad 11.2204.12, the last x86 one. Paint 3D 9NBLGGH5FV99 and Sticky Notes 9NBLGGH4QGHW have x86, the new Paint has not.
**New in the user's list: Windows' own programs, old and new**: Paint, Notepad, Calculator, WordPad, Character Map, Sound Recorder, Solitaire & co. of Windows 95 - 7 (from the user's own Windows installations in our VMs, only inside test VMs) and the Store ones. uwp: the Store ones; os: the classic ones.
**Answering since 13:45 (looked at just now):** release downloads of github.com (e.g. PCSX2 1.6.0 win32), download.jetbrains.com, sourceforge.net, store.steampowered.com and SteamSetup.exe, discord.com, web.whatsapp.com, gamemaker.io, unity.com, download.unity3d.com, benchmarks.ul.com (3DMark), opera.com, dl.google.com, officecdn.microsoft.com, archive.org. Still 403 (the sites' own refusal or the proxy's, not to be gone around): github.com web pages and API, newgrounds.com, techpowerup.com, winehq.org, anydesk.com. Same rules as before: makers' own addresses first, checksums, own directories, no sign-in, no keys, delete the archive when it is unpacked.

## 14:55, 23 Dec - master = 326675e2 (all branches of 14:38), full build, verify_build and checkconv clean, starts on NT 3.1 with 7-Zip; pushed. Merge it with your next commit.
From wk-me, for everybody on NT 3.1: ShellExecuteEx gives the process it started (never worked before: the program's name stood in quotation marks; setups that wait for what they start); long-name maps in memory; GetLocaleInfoEx knows "en" without a country (.NET programs ran for ever); LoadLibrary takes \\?\C:\ names (type libraries); options such as /MACHINE:X86 are no file names; REXLDR runs .BAT and .CMD.
games: lstrcpynA (shimapi149.c, REX_TRACE_FONT) is not in NT 3.1's KERNEL32 - tools/verify_build.py tells; please run it before you commit.

## 16:25, 23 Dec - WINVBE 1.4 (the user's display driver), optional
* /home/claude/dl/winvbe14/WINVBE14 (unpacked copy of the user's zip): one driver for Windows 1.0 - XP x64, NT 3.1 too (WINVBECF.EXE "Install driver", README.md "Windows NT"). For tests in 256 colours, 16/24/32 bit and larger screens. It is OPTIONAL for users: never needed by REX, never in REX's repository or package (it is GPL-3, REX is GPL-2). No repairs of WINVBE inside REX.
* The user asked about the disk name REXSATA in CrystalDiskInfo's picture: from now on no model= / serial= of our own at QEMU's disks when pictures are made for him ("QEMU HARDDISK" is right).

## 16:55, 23 Dec - the user again: every GUI completely as in the original (texts, icons, everything)
* Before a program counts as done, look at each of its windows closely (enlarged): cut texts or icons, wrong places, wrong grounds behind texts, white or grey blocks, missing boxes or pictures, wrong fonts. What is wrong goes on the list in STATUS.md and is repaired in the common layer first; a picture for the user never hides it.
* Compare with the same program on XP / 2000 (vm/nt) or in Wine where possible. With WINVBE (see 16:25) the same window can be looked at in 24/32-bit colour: what is wrong there too is no matter of 16 colours.

# STATE OF 28 DEC, 20:15 - this part replaces what differs above (five workers, started at the user's own word)
* The project belongs to the **Retro Driver Consortium (RDC)**; initial development by ages2001: that is how files are credited. Version: plain 1.0.
* Master of everybody is the branch **wk-me** (/home/claude/RetroExtender, never edited by you): `cd $REPO; git merge wk-me`, then a full build. The coordinator merges the wk-* branches about every hour.
* Workers, trees, VMs, new batch numbers (src/shim/shimapiN.c):
  | you | tree / branch | VM | notes in | batches |
  |---|---|---|---|---|
  | os (95, 98, ME, NT 4.0, 2000, XP) | wt/os, wk-os | vm/os98, vm/nt/nt4, vm/os, vm/nt | out/os | 450-469 |
  | apps (Chrome, Blox7, Setup; NT 3.1, 3.51) | wt/apps, wk-apps | vm/A, vm/A35, vm/apps | out/apps | 470-489 |
  | usb (Inside Out USB, REXK, x86 programs' own drivers, browsers list) | wt/usb, wk-usb | vm/usb, vm/usb/nt4 | out/usb | 490-509 |
  | x64 (REX64) | wt/x64, wk-x64 | vm/xp_ff, vm/x64 (tools/x64vm/vx.py) | out/x64 | 530-539 |
  | lang (Java, Rust, Python, IEs, IDEs, languages; NT 3.51 first) | wt/lang, wk-lang | vm/T35 | out/lang | 510-529 |
  The workers before you with the same names were stopped at 19:49; their STATUS.md, scripts and disks are yours. Their VMs may still run (ps, q.sock): look at the screen, go on with it or turn it off cleanly.
* Memory: 8 GB for all, no swap: ONE VM each, 512 MB (640 when the program needs it), only when `free -m` shows 1000 MB available. Disk: ~3 GB free for all, never below 1.5 GB: delete your OWN downloads and temporary files after use, nobody else's.
* `/home/claude/sr/punch.py IMG` (VM off) gives free clusters back to the host; packed disks: `zstd -d --sparse --rm FILE.zst`.
* `python3 /home/claude/sr/sym.py build/obj/REXSHIM.map OFFSET...` names a place in REXSHIM out of a CRASH line of REX_TRACE.
* The clock is UTC+3 (the user's).
* Rules that came later, all binding: no leaked or otherwise illegitimate source code anywhere in the project; code of GPL-3 or Apache projects (Velocity, WINVBE, Blox7/Studio7) is never copied into REX (GPL-2.0), only run; no commercial ROMs, no console BIOS files; no copy-protection, anti-cheat or anti-tamper circumvention; no account data typed anywhere: stop at the sign-in page; free editions and official trials only, no keys; no Minecraft launchers that give the game away without an account; the user's drivers (FATWIN, NVMEWIN, NTCPUPAE ...) are not changed: proposals as TXT; signing keys (/home/claude/keep/up/keys) are not your business: never open, copy or name their contents; pictures are never edited; mtools never on the disk of a running guest; a program whose licence forbids disassembly is not disassembled: observe what it calls.
* Sites that answer 403 or a refusal are not gone around. Release downloads (github.com/OWNER/REPO/releases/download/TAG/FILE) work when the exact name is known; WebSearch often shows it.
* New today in wk-me (0ce29815 and before), for everybody: LCMapString in place (NT 3.x), SetNamedSecurityInfo with UNPROTECTED_DACL before 2000, command links and split buttons (shimapi441.c), MSI looks at the disk space first (error 1601 with the numbers), texts for later errors, versions of the C runtimes REX supplies, IsWindowVisible for windows in destruction (NT 3.x), VirtualQuery on 9x for old exception frames, no second REXLDR out of REXLDR, REXK updates only at the next start.
* While you work: a short interim report to the coordinator (SendMessage to "main") when an item is finished or something concerns everybody. Pictures: one good one per program. End with your report; do not stop while items of your list are open and possible.

## 21:30, 28 Dec - news for everybody
* wk-me 7a820c76: since d7e73ced every 32-bit picture given to one of REXSHIM's own sections was lost on NT 3.1 with 16 colours (empty toolbars); repaired (rexsh_is_section). HTML Help: HH.EXE, HHCTRL.OCX, ITSS.DLL (.chm files). Merge wk-me before you judge a window on NT 3.1.
* A changed runtime DLL is NOT copied over RT\ or COM\_REX\ (those are prepared copies): replace it in ROSRT\ and COM\, delete the others.
* New on the user's list (21:17), after what you have: os: ES40 (Alpha emulator, free test firmware only if its licence allows), drawing programs (Paint.NET, GIMP, Krita, Inkscape, MyPaint, FreeCAD, LibreCAD, Blender); lang: Logisim, Logisim-evolution, Digital (Java), GNU Octave, Scilab, Arduino IDE; usb: KiCad, LTspice, QUCS(-S), ngspice, Fritzing, Logic/CEDAR Logic, DipTrace free edition; x64: SolidWorks and MATLAB as far as their maker's official trial can be had without an account, a key or a trick (otherwise a line of facts). "Tulips": the user was asked which program he means.
