# Worker `nt`: REX on Windows NT 4.0, 2000, XP, NT 3.51, NT 3.5 and XP x64

Read `/home/claude/sr/BRIEF.md` first (rules, tools, honesty rules - all binding). Differences for you:
* Your places: `source /home/claude/out/nt/env.sh` ; REPO=/home/claude/wt/nt (branch wk-nt, made from master 97de3880) ; VM=/home/claude/vm/nt ; OUTDIR=/home/claude/out/nt ; scratch /tmp/nt ; REXSHIM batches **300-319**.
* The worker `os` does Windows 95 and 98 (his folder /home/claude/out/os: STATUS.md, TASK.md, `osvm.py` = the VM script for other systems than NT 3.1, with a table per system). Copy his osvm.py to
  /home/claude/out/nt/ntvm.py and add your systems to the table (disk file, partition offset, how "desktop ready" looks, how Run is opened: Ctrl+Esc then R on NT 4.0 / 2000 / XP, Program Manager's File/Run on
  NT 3.5x as in vm.py, how to shut down). Keep its safety check: never write to a disk image while that guest runs. A CD image (genisoimage) or a floppy image brings files into a running guest. Use aio=io_uring.
* The systems are the user's own test images, zipped VHDs / VMDKs in /mnt/user-data/uploads (read only, never touched; extract COPIES one system at a time into /home/claude/vm/nt/<sys>/, run them through a qcow2
  overlay with the disk as backing file, format checked with qemu-img info; delete your copy when that system is done or space is short: only about 8 GB are free for everybody, tell the coordinator in STATUS.md when it gets
  below 3 GB). `python3 -I /tmp/os/lz.py` lists them, /tmp/chk_split.py has the class that reads the split zips: NT40SP1NEW (2 parts), win2000test.zip, xp32_test399M (split), XP64test399M (split), NT351.zip,
  Windows_NT_Workstation_3.50_VMDK (6 parts).
* Two processor cores for ten machines: keep yours off while you read or write code; no test longer than needed.

## Why
The user, 22 December 16:46: "Not only for NT 3.1 - it is to be for all OSes." Nearly all work since 18 December ran on NT 3.1 only; it was written to be generic. So on every system: (a) nothing may have broken,
(b) what the system lacks has to be closed in the common layer.

## Order
**NT 4.0 SP1, then Windows 2000, XP (32 bits), NT 3.51, NT 3.5, XP x64.**

## On each system
1. REX's own setup (`SETUP\REXSETUP.EXE` as the release has it: tools/ and build/ make the tree): install, Desktop shortcut and Start menu (Program Manager group on NT 3.x), Add/Remove entry with icon, REXCFG, uninstall.
2. **First a quick round** over many programs, started through REXLDR, the newest versions (they need Windows 7 or 10 today): 7-Zip 26.06, Notepad++ 8.9.9.1, PuTTY 0.85, SumatraPDF, Everything, Process Explorer, HxD,
   Rufus 4.16, BOOTICE, IrfanView 4.76, WinRAR, PeaZip, Winamp 5.92, Pale Moon 35, Firefox 115, Java 8 with Swing, a DirectX and an OpenGL test program, a video. One picture each, one line each: right / what is wrong.
   Then a contact sheet of that system for the user (several windows in one PNG). That sheet is the first thing the coordinator needs, for NT 4.0 as early as possible.
3. **Then every fault, one after the other, in the common layer** (REXSHIM / REXUNI / REXCORE / REXLDR / REXDX): measured on that system, fixed, short test aimed at that fault, looked at again. Do not go past an open bug.
   Where a system differs from NT 3.1, write the measured fact into docs/NT4-NOTES.md (docs/W2K-NOTES.md ...), as docs/NT31-NOTES.md does.
4. Then the larger ones with their original installers: .NET 2.0 SP2 / 3.5 SP1, VC++ redistributables, Office 2007, Python 3.15, VS Code, Visual Studio, Chrome 159 / Supermium 150, the game demos in /home/claude/dl/demos, Minecraft with --demo.
   /home/claude/out/*/STATUS.md say where the other workers have their files and what they found. On XP x64 also the 64-bit programs with bin/x64.
5. docs/COMPAT-MATRIX.md for what you have SEEN (V) - nothing else.

After every item: a line in $OUTDIR/STATUS.md (what was seen, what is open, what is next), pictures `$OUTDIR/NN-sys-program-what.png` (sys = nt4, w2k, xp, nt351, nt35, xp64), small commits on wk-nt.
Run `/home/claude/sr/sync.sh` before each new item. Driver problems of a guest are not fixed inside REX: use another QEMU device and note it.
Do not open the archives GTA*, AO_XXL*, FLT-AO-XXL*, Minecraft18* (decided: not used).
