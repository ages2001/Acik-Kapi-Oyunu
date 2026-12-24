# Worker `os`: REX on every system beside NT 3.1

Read `/home/claude/sr/BRIEF.md` first (rules, tools, honesty rules - all binding). Differences for you:
* Your places: `source /home/claude/out/os/env.sh` ; REPO=/home/claude/wt/os (branch wk-os) ; VM=/home/claude/vm/os ; OUTDIR=/home/claude/out/os ; scratch /tmp/os ;
  REXSHIM batches **240-259**.
* Your VM is NOT NT 3.1: `/home/claude/vm/os/w95.raw` is a fresh copy of the user's Windows 95 RTM image (C:, FAT16, 1 GB, ~930 MB free, 640x480, no REX in it).
  `vm.py` knows only NT 3.1's Program Manager: write your own `/home/claude/out/os/osvm.py` from it (same commands: boot / deploy / off / run / rex / shot / q / put / tree / get / ls / fl),
  with a small table per system (disk file, partition offset, how "desktop ready" looks, how to open Run: Start key or Ctrl+Esc then R on 95/98/NT4/2000/XP, how to shut down).
  Keep its safety check: never write to a disk image while that guest runs. `/home/claude/sr/run95.sh` + `/home/claude/sr/qmp.py` show how 95 was booted before
  (`-cpu coreduo -m 256 -vga std -rtc base=localtime`). Files into a running guest: a floppy image or a CD image (genisoimage) - a CD is quickest for big things.
* The user's other images are zipped VHDs in /mnt/user-data/uploads (read only, never touched; extract COPIES one system at a time into /home/claude/vm/os/<sys>/, run them through a
  qcow2 overlay with the VHD as backing file (format vpc or raw - check), delete your copy when that system is done; only ~9 GB are free for everybody). `python3 -I /tmp/os/lz.py` lists them,
  /tmp/chk_split.py has the class that reads the split zips:
  win95RTM_AHCI_test_1 (166 MB), win98FE_AHCI_test_1 (376 MB), NT40SP1NEW (107 MB), NT351.zip, Windows_NT_Workstation_3.50_VMDK (434 MB, 6 parts), win2000test (791 MB),
  xp32_test399M (1.5 GB), XP64test399M (2.2 GB). There is no ME image.
* Do not open the archives GTA*, AO_XXL*, FLT-AO-XXL*, Minecraft18* (decided: not used).

## Why
All work since 2026-12-18 was run on NT 3.1 only. The user: "Do not forget Windows 95 and the others beside NT 3.1". Every fix there was written to be generic, so (a) nothing may have broken on the
other systems, (b) what they lack must be closed as well. Order: **95 RTM, then 98 FE, NT 4.0 SP1, NT 3.51, NT 3.5, 2000, XP, XP x64**. Give Windows 95 the most care.

## What to do on each system (Windows 95 first, completely)
1. **REX's own setup** (`SETUP\REXSETUP.EXE` as the release zip has it - see tools/ and build/ for how the release tree is made): install, Desktop shortcut (Program Manager group on NT 3.x),
   Start menu, Add/Remove Programs entry with icon, REXCFG, uninstaller from Add/Remove: everything gone afterwards. Screenshots.
2. **Probes and own test programs** in src/test (built by `build.sh test`): run the ones that make sense, compare with NT 3.1's recorded results; also a console test of the UNICODE layer.
3. **Programs**, each started through REXLDR, original installer where it has one, looked at closely (menus, dialogs, tabs, tooltips, icons, text positions):
   7-Zip 26.06 (installer + 7zFM), Notepad++ 8.9.9.1, PuTTY, Everything, Process Explorer, SumatraPDF, HxD, Rufus 4.16, BOOTICE (its "key not supported by BIOS" message on 95 is an open bug of ours),
   IrfanView 4.76, WinRAR, UltraISO, Winamp 5.9.2, DiskGenius (DGEng), CPU-Z, GPU-Z, AIDA64; then Firefox 115 ESR with its ORIGINAL installer (open: NS_ERROR_FILE_NOT_FOUND on 95) and the real internet
   (see docs/NETWORK.md and how the net worker does it: /home/claude/out/net/STATUS.md), the Electron 44 self-test (open: window never seen on 95), Python 3.15, then the .NET 2.0 SP1 redistributable
   (Windows 98 is its official minimum; 95 needs REX), VC++ redistributables, Office 2007, Mario Forever World, the demos in /home/claude/dl/demos.
   Program files: /home/claude/apps (dl, dl2, hxd, pkg), /mnt/user-data/uploads, /home/claude/out/*/STATUS.md say where the other workers have theirs. On 2000 / XP / XP x64 also the programs whose
   newest versions need Windows 7 or 10 there (that is where REX has most to give); on XP x64 the x64 programs with bin/x64.
4. **Fix every fault in the common layer** (REXSHIM / REXUNI / REXCORE / REXLDR), short test aimed at that fault, then go on. Do not go past an open bug. If something works on NT 3.1 and not here, compare
   how the two systems differ and write the measured difference into docs/W9X-NOTES.md (new, in the style of docs/NT31-NOTES.md; later docs/NT4-NOTES.md etc. if there is enough to say).
5. Update docs/COMPAT-MATRIX.md for what you have SEEN (V) - nothing else.

After every item: a line in $OUTDIR/STATUS.md (what was seen, what is open, what is next), screenshots `$OUTDIR/NN-sys-program-what.png` (sys = w95, w98, nt4 ...), and small commits on wk-os.
Run `/home/claude/sr/sync.sh` before each new item (the coordinator is just now committing font fixes for .NET and GDI+ dithering; the other workers' fixes arrive through master).
If a WINVBE / AHCI / WINAUDIO driver problem of the guest shows up: do not fix drivers inside REX; use another QEMU device and note it.
The first thing the coordinator needs, as early as possible: a screenshot of REX and one or two programs running on Windows 95 with today's build, and a list of what is broken there.
