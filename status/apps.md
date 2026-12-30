## 30 Dec, stopped on the user's wish - download managers, ChromeSetup on 98 / NT 4.0
MAY BE MERGED NOW: 67db638c (e57ab64b + 67db638c on top of the merge of wk-me). NOT YET: the commit after it (class brush, shimapi474.c): built, never run.
SINCE 02:10, already merged: OLE32 finds RXOLEAUT, REXSETUP on a full drive (132/133), note about Chrome 0.2 (134), CLSID_GlobalOptions, Program Manager not asked (137, 139).
DOWNLOAD MANAGERS, all on NT 3.51 only (test server of my own, 20 MB):
* Free Download Manager 3.9.7: WORKS. Crash at its start repaired (e57ab64b: item data of an owner-drawn menu bar item was dropped; probe bardata 0 wrong).
  Six connections, stopped at 74 %, program left and started again, resumed, complete, sha256 the same (140, 141). Boxes behind the selected row's words
  repaired (67db638c; the list view's DC as measured on 98 and XP, probe lvod; gone in FDM with and without the focus). "FDM Community service is currently
  unavailable" comes at each download: its own service, asked through the test proxy; not looked into further.
* Neat Download Manager 1.4: installs, starts, 20 MB complete (142). NOT compared, NOT paused/resumed. FAULT: its window keeps what dialogs left behind.
  Cause measured: it deletes the brush of its class; XP clears white then, 98 keeps the brush, NT 3.x paints nothing (probe clsbrush). Repair written, untested.
* Internet Download Manager 6.43 trial: installs, refuses to run with RetroExtender (its own check of foreign DLLs) (136, 138). Nothing tried around it.
* Free Download Manager 6.24 (Qt 5, x86): only its file list read, never started. None of them on 98, NT 4.0 or NT 3.1. aria2, uGet, XDM, JDownloader left out.
ChromeSetup on 98: "Setup error: INVALID_OPTION" (135), access violation after OK; cause unknown. On NT 4.0: updater asks for GlobalOptions, then ends
(80000003 at 004bdb6b); cause unknown. On NT 3.51: complete (127). A run on NT 3.1 with the present state: not done.
TAKEN BACK: "SetMenuItemInfo with data alone is lost" was a wrong reading; bardata shows it is kept.
NOT TESTED: lvod after the repair on 98 (the fault was measured there), 67db638c on any system but NT 3.51, custom draw of programs other than FDM.
NEXT: 1. clsbrush through REX on NT 3.51 (expected: white after DeleteObject), Neat's window after its dialogs, pause/resume/compare. 2. FDM 6.24. 3. all on 98 (lvod too).
4. ChromeSetup on 98 and NT 4.0 with REX_CALLS + REX_TRACE. 5. NT 3.1 when there is room. 6. SetMenuItemBitmaps answered 0 in Neat on NT 3.51 (seen in the record).
7. The older list: Chrome 159's vanished process, sound gaps, sandbox on 2000/XP, item 6 programs.
PLACES: guest A35 (NT 3.51, off; has FDM 3.9.7, Neat, IDM, Chrome 159 and 0.2; proxy exception 10.0.2.101 set), ap98 (98, off), my scripts and test server: tools-apps.tar.gz here.

## 30 Dec 02:10 - Google's set-up and a full drive, Chrome 0.2, RPC, proxies (NT 3.51 / NT 3.1)
MERGED by main: up to 100b56de. In the tree, not committed: REXSETUP's part for a full drive (untested).
* RPC (5a7b198d, NT 3.1): COMSRVF /L 2 x 2400 calls 0 faults, beside load 0 faults, 17 short starts 0 faults. NOT SEEN: Google's updater window with it.
* Chrome 0.2.149.27 (f8a969bf, NT 3.51): no PSTOREC.DLL -> call to address 0 at "Saved passwords"; now E_NOTIMPL. Import, new tab page, https page
  by a proxy SEEN (118-121). OPEN: the first tip bubble stays pale (it is not known yet which call draws it).
* WinHTTP (fe56de9c): WINHTTP_OPTION_PROXY used; cookies belong to the server, not the proxy. Probe whproxy 0 wrong (NT 3.51).
* Tester's ChromeSetup on NT 3.51, all three messages reproduced (100b56de): "version of Windows is not supported" = system-wide mode older than the file
  asks for (126; which setting the tester has is not known); "REXSHIM.DLL could not be found" and "%1 is not a valid Windows NT application" = full
  system drive (122-125). An x64-tagged ChromeSetup is offered the same x86 package (seen in the updater's log): no 64-bit Chrome comes.
* Corrections: runs without the vanished browser were about 66 minutes, not 95. No write gathering for the set-up in REX: paging is the cause (agreed).
* Media in Chrome 159 on NT 3.1 (29 Dec, no sandbox): VP9+Opus, H.264+AAC, AV1+Opus, MP3 with picture and sound; HTTPS film; sound has gaps (114-117).
* aria2 (GitHub refuses this session) and uGet (robots.txt) are left out.
Test tool: fatfill.py marks clusters in the FAT, no space used here. (FILLUP wrote real zeros into the image; removed.)
NEXT: update question (Chrome 0.2, 159), NT 3.1/4.0/98 briefly, REXSETUP on a full drive, download managers.

## 29 Dec 17:55 - Chrome on NT 3.1: uninstaller, text, processor shares
Commits (for wk-me): 477078ed 87912538 76b4b57b 1b329f0c 98a22742 7723bc8f.
SEEN on NT 3.1 (512 MB, build 7723bc8f): "Installing..." whole after the covering window has gone (112), error page whole; Chrome's own uninstaller code 19,
folder, icon and temporary folder gone, setup.exe's copy gone after the restart (113). Installed by setup.exe with code 0, but AFTER the updater's 15 minutes
(0x80040904) in runs 1, 2 and 4 of today (20.7, 26 and 27 minutes). Run 2 had a system-wide trace, runs 3 and 4 my watcher CLIPLOOK in it: too slow by that. Run 3 I broke off (host disk).
Run 5 without either (17:47): the limit passed as well (18:10:26); its setup.exe was still working.
MEASURED: the unpacking (437 MB, processor) takes most of it; the host gives this guest 24 to 60 % of one processor.
PROBES on NT 3.1 (256 MB): KIDSHARE /R 0-2 -> 25-32 of 100 (five runs); STARVTST 0 wrong (two runs); STALECLIP /S 4 of 4 wrong without REX, 0 through REX;
TICKHOG 79 of 81 ticks, other program 55 of 100; RECOMMIT 5 -> 0 wrong. NOT run on NT 3.5 / 3.51.
CORRECTIONS: my "paused" guest never stood still (vm.py continues it with each command; pz.py and guard.sh hold it now); the drawing area was not cut, WM_PAINT never came;
87912538 alone lowered threads a program had put below normal (repaired in 1b329f0c). Plain runs of probes with a child failed on NT 3.1 (quotation marks).
(3) of the coordinator, WHY THE UNPACKING IS SLOW, measured: PAGING, not small writes. setup.exe holds the whole 437 MB archive in one block; with 512 MB it goes to
D:\PAGEFILE.SYS, is read back (2570 operations/s of 512 bytes) and written to C:. All of it through NT 3.1's ATDISK, one sector at a time, 1.5-2 MB/s.
Nothing to gather for REX. What would help: more memory (28 Dec: complete with 1024 MB) or a disk driver that moves several sectors at once.
OPEN, seen once in 5 runs (17:47, no trace): the updater's window never got the service's last call (61 objects left open in the service), it stayed on "Installing..."
after the limit; Esc gave "Canceling...". The four other runs got it. Cause not known.
CHROME STARTS BY ITSELF once after a logon when it was open at the shutdown: seen twice, who does it not looked into.
DOWNLOAD MANAGERS fetched from their makers (/tmp/apps/dm, checksums in the log): IDM 6.43 b21 (trial), FDM 6.24 x86, FDM 3.9.7, Neat DM 1.4 (unsigned).
aria2: GitHub refuses its releases in this session (403); XDM: x64 only; uGet's site could not be read. Media test page: /tmp/apps/media/MEDIA.HTM.

## 29 Dec 15:58 - in work: Chrome on NT 3.1
SEEN (pictures 109-111, 512 MB): Chrome installed by the offline set-up (setup.exe code 0, but 20.7 min: the updater's window said 0x80040904),
icon, first start, https://www.iana.org/domains/reserved whole; a page drawn while Chrome is in front (4 min after its window; before: "Page Unresponsive").
Enter in the address bar worked twice with 87912538; the earlier failure was not reproduced, its cause is not proven.
REPAIRED: 477078ed NtAllocateVirtualMemory over committed pages (RECOMMIT 5 wrong -> 0); 87912538 several processes of one program (KIDSHARE /R
0-2 -> 16-24 of 100); 76b4b57b REX's table server kept Chrome's folder (uninstaller: 20) - NOT yet repeated with Chrome.
OPEN: text "Installing..." (reproducible); time of the set-up; uninstaller again.
NEXT, by the coordinator (15:43): (1) media WITH sandbox: <video>/<audio> WebM (VP9+Opus), MP4 (H.264+AAC), AV1, local and HTTPS, picture moves and sound in
QEMU's wav file; Chrome newest 32-bit on 3.51 or 3.1; take --disable-gpu-sandbox away when the GPU process lives without it; sandbox parts come from x64 and os.
(2) download managers from their makers' sites: IDM (trial), Free DM, Neat DM, Xtreme DM, uGet, aria2, JDownloader: download with pause and resume, file compared.
Then Blox7, REX's own Setup on NT 3.1, FRONTGO, item 6.

## 29 Dec 12:00 - Chrome 159 on NT 3.51: online set-up, icon, uninstaller SEEN - item 2 of TASK5 DONE
SEEN (vm/A35, 16 colours): online set-up to "Installation complete", exit code 0, 175 MB loaded by the guest (106, 108; 512 MB; Program Manager was in
front while it unpacked and installed); icon in "Programs (Common)" (107), Chrome started from it; uninstaller (105): status 19, folder, shortcuts,
icon gone (build d5b29993). Only GoogleUpdater stays (Google's own).
CAUSES: icon: a service has its own window station from NT 3.5 on (8986667c). Status 20: InterlockedIncrement gives no number on NT 3.x, files moved
away in one moment got one name (d5b29993, seven places). My first explanation (1b03e518, a deletion still going on) was wrong; the wait never came.
NOT finished in time: two more offline runs with d5b29993. 512 MB: "Installer timed out" at stage 22 (paging). 640 MB: Chrome's installer ended 77 s after
the updater's 15 minutes; my guest had 35 % of one processor (six guests on two). The offline set-up in time was SEEN with e870588f only (04:59).
Second priority step of a busy window: the working process had 57 of 60 samples beside the updater's window (16 of 100 before).
Test set-up: the CA has to be in the computer's store for services (ADDROOT -m).
NEXT: NT 3.1: COMSRVF, CTXM, RECOMMIT, TICKHOG, REX's Setup (item 4); then items 5 and 6.

## 29 Dec 08:45 - Chrome 159 on NT 3.51: set-up, About page, page over HTTPS SEEN (vm/A35)
SEEN: offline set-up from start to end, exit code 0 (101, 640 MB); first start, "Stay signed out" (102); About page 159.0.8154.113 (103, 640 MB);
https://example.com shown, 7288 bytes over TLS (104, 512 MB). NOT without help: the page came only after the window had been minimised for a minute;
with the window open Chrome is too slow for the proxy's limit of 9.5 s (emulated processor, shared host). The relay of the test (cr/lazyrelay.py) dials
when the guest's first byte comes. Flag --disable-gpu-sandbox is REX's.
REPAIRED on the way, all generic: e870588f busy window's priority (also IsDialogMessage); 1ed6da8e use count of API set DLLs; 13fe94b1 window watchers;
a69b6e04 direction of sections (UpdateLayeredWindow, SECTDIR 0 wrong); 32-bit sections onto few colours twice as fast (SECTBLT 0 wrong).
SEEN: CTXM 0 wrong, COMSRVF 28 of 28, LCTEST /D 0 of 4 wrong (NT 3.51, build b50901b8).
WITHOUT EFFECT so far / not seen: "a thread that draws all the time takes turns" never triggered.
OPEN: no Chrome icon in Program Manager on NT 3.51; online set-up; uninstaller; COMSRVF and CTXM on NT 3.1; items 4 (NT 3.1), 5, 6.
Probes: TICKHOG, LCTEST /D, SECTDIR, SECTBLT (src/test), COMSRVF (tools: /tmp/apps/bin/comsrv.sh).

## 29 Dec 03:00 - Chrome's offline set-up on NT 3.51: crash of the updater's window repaired, clean run in progress (640 MB)
MEASURED: the updater's service started and worked; the updater's window then crashed (c0000005, RXOLE32+833c = IRpcChannelBuffer::FreeBuffer).
CAUSE (probe COMSRV, extended by an interface of a type library): two OLE32 in one program. NT 3.51's OLEAUT32 marshals objects with NT 3.51's OLE32,
where nobody called CoInitialize: 800401F0 for every call that gives an object back, then FreeBuffer with a message without a buffer.
REPAIRED 03c72d35: REXLDR puts RXOLEAUT.DLL beside RXOLE32.DLL (NT 3.x only), OLE32 takes OLEAUT32's proxies from there, FreeBuffer bears it.
SEEN on NT 3.51: COMSRV 28 of 28 right (before: crash). NOT measured: NT 4.0, 95, 98, 2000 with RXOLE32 and the system's OLEAUT32 (may have the same).
Also since 23:55: c121df59 SetSecurityInfo reopens the key; 50ba057e services after WINSIMD; 8040c903 OLE32's own proxies; 7eb14814 AlphaBlend only on
what can be seen, services put in order before each start.
RULE: Microsoft's OLEAUT32 was disassembled at the place of the crash (a few lines) before I looked at the rule again; stopped, the cause was found
from our side with the probe.

## 28 Dec 23:55 - Chrome's offline set-up on NT 3.51: fourth cause, run in progress
SEEN on NT 3.51 (23:20): updater's window whole and as on NT 3.1 ("Initializing..."), no crash; then 0x124fb again: the service entry on my disk was from
before the repair (DependOnService=RPCSS) and the updater leaves it alone. StartService cures that now, only for services whose program REX prepared
(again95, prepared95 in shimapi95.c): being tested with a trace (C:\PRB3\G3.BAT, trace C:\TR.TXT, 512 MB).
Probe RECOMMIT (coordinator, VirtualAlloc over committed pages): NT 3.51 itself gives the new protection (plain: right, through REX: right). REXCORE has
the correction for NT 3.x since the import of the project. NT 3.1 and 4.0 not measured by me.
The VM was killed twice for lack of memory (21:10, 23:45); disks checked read only: clean. log on: /tmp/apps/bin/log35.py; Setup: /tmp/apps/bin/inst35.sh.

## 28 Dec 23:10 - item 4 (REX's own Setup) DONE on NT 3.51
SEEN on NT 3.51, package of wk-apps 22:45 (vm/A35, 256 MB), every page looked at: Welcome, Licence, Folder, Ready, progress, "is installed" (98, 99);
over an older one "Program Maintenance" (96), update (97); uninstaller from its icon (100), restart: nothing of REX left, a saved file in CD\ stays.
Files compared with the package: same (REXSHIM, REXCORE only moved to their new base).
REPAIRED: log of an update forgot the first installation; leftovers; REX as its own predecessor of .msi; Markdown in MANUAL.TXT (tools/md2txt.py).
REX64.EXE / REX64W.EXE: verify_build says GetLocaleInfoA is missing in NT 3.1's KERNEL32 (x64's).
OPEN: item 4 on NT 3.1. NOT looked at: Setup on 95/98/NT 4/2000/XP with these changes.
SumatraPDF, CrystalDiskMark, AIDA64, DiskGenius, EasyBCD (NT 3.1): the coordinator has them.
NEXT: Chrome on NT 3.51 when 1700 MB are available; else item 4 on NT 3.1 (vm/apps, 256 MB).

## 28 Dec 22:15 - NT 3.51 has TCP/IP now; dialogs, REG.EXE repaired
SEEN on NT 3.51 (vm/A35, 256 MB): SP5's TCPIP/AFD/NDIS/WSOCK32 + the user's RLTKLANT: Winsock connection to the relay, proxy's answer (NETTEST). `lang` told.
SEEN: probe DLGUNIT through REXLDR 0 of 11 wrong (5 before): extended templates were bold, unit 7 (shimapi25.c, noex25).
SEEN: REG.EXE import of ANSI .reg files 5.00 and REGEDIT4, values right (prog_reg.patch; before: one character for each byte).
MEASURED, not changed yet (item 5): FRONTGO on NT 3.51: a window in front that goes hands the foreground to Program Manager although the program's main
window is there (5 of 8 ways). Needs the same probe on 2000/XP before anything is changed.
Blox7 / Studio7: x64 programs, handed to `x64` with the import check (complete in REX64); not started anywhere.
Test CD vm/A35/rex.iso has the SETUP of 21:20.
NEXT (when x64 is done with his pictures: 512-640 MB): Chrome offline again, then online, page, uninstall; then item 4.

## 28 Dec 21:15 - Chrome's offline set-up on NT 3.51: three causes found, not complete yet
Item 1 (TASK5) DONE: probe PROFRACE /O on NT 3.51 with the merged build: 12 of 12 right.
SEEN on NT 3.51 (vm/A35, build of 0ce29815 + mine): splash, unpacking, the updater's window with its progress bar; then "Startup error: 0x124fb".
1. d54bcd99 "vDbgPrintExWithPrefix could not be located in ntdll.dll": REXLDR.COM missing in the lists of REX's own programs. Confirmed gone.
2. b310a719 "one OLE32 for a program" (shimlook.c): CoInitializeEx asked RXOLE32, CoCreateInstance NT 3.51's OLE32. Confirmed: past that point.
   RpcSs start waits while REXRUND is being prepared: built, NOT run.
3. StartService 1075: the updater's service depends on RPCSS, which NT 3.51 without networking does not have (deps95, shimapi95.c). Built, NOT run.
OPEN there: the updater's window is a sixth too wide on NT 3.51 (dialog units 7 instead of 6; on NT 3.1 right): probe DLGUNIT ready, not run.
Splash: a few pixels at its edges.
TCP/IP for NT 3.51: SP5's TCPIP.SYS, AFD.SYS, NDIS.SYS, WSOCK32.DLL (archive.org, allowed by the coordinator; SHA-1 as listed, Microsoft 3.51) and
the user's RLTKLANT 3.5x driver with a .REG file are ready in /tmp/apps/sp5/flp (NET.BAT); NOT installed yet. `lang` wants to know when it runs.
The VM was killed at 21:10 for lack of memory; c35.raw and d351.raw checked read only: clean. OFF until x64 has finished his pictures.
Item 5: probe FRONTGO ready (who gets the foreground when a window in front goes), not run.
NEXT: boot A35 (512-640 MB), DLGUNIT, FRONTGO, NET.BAT, then Chrome again.

## 28 Dec 18:55 - Chrome on NT 3.1: installs and uninstalls cleanly
SEEN on NT 3.1, merged build (838c0932): package of the online set-up installed directly, code 0, no CR_*.tmp left; uninstall by Chrome's own
uninstaller: code 19 (successful, was 20), folder Google\Chrome, icon and browsing data gone (94, 95). GoogleUpdater stays (Google's own way: it
removes itself later; that was not waited for).
CAUSE of "requires Windows 10": the first program prepared after an update of REX got REXLDR's own profile (CompatMode=none). 838c0932.
NOT complete with the merged build: ChromeStandaloneSetup.exe through the updater's window. With 640 MB on this loaded host unpacking takes longer
than the updater's 15 minutes (0x80040904); it was seen complete with 1024 MB this morning (80). ChromeSetup.exe (online) complete: 91.
Seen once, not reproduced: gap in the frame of the progress bar after NT's own "low on virtual memory" message (probe uncover: 0 wrong).
NEXT: NT 3.51 (/home/claude/vm/A35, CD and second disk are ready).

## 28 Dec 17:20 - Chrome on NT 3.1: uninstall and repeats
* Uninstall at 16:01 with 830c5167: icon, entry and browsing data gone, REX's DLLs no obstacle any more, but Chrome still returned 20: its
  helper was being prepared by REXLDR at that moment (race). Repaired in 464cac2d (probe usedir 1 wrong -> 0). NOT yet repeated with Chrome.
* Offline set-up at 16:16: setup.exe saw Windows NT 3.10 and refused (the online run at 15:12 too, it tried again by itself). Cause NOT known
  (40 of 40 in probe profrace were right). 5164028c: without a readable profile a program is told the Windows its file asks for (310 -> 1000).
* Offline set-up at 16:33: error 0x80040904 (15 minutes) - my own load probe ran beside it, no REX fault.
* Offline set-up at 17:02: the VM (1024 MB) was ended by the kernel at 17:09 for lack of memory. Disks checked: one log file, else clean.
  The VM has 640 MB from now on. NEXT: merge of wk-me, full build, this run again, uninstall, then NT 3.51.

## 28 Dec 16:00 - ChromeSetup.exe (online) installs on NT 3.1
SEEN on NT 3.1 (1024 MB): ChromeSetup.exe from the start: "Downloading..." (90), "Installation complete" (91), Chrome's log "returning: 0",
icon (92), no CR_*.tmp or GoogleNNN_ folder left; first start by the icon, first-run page, "Stay signed out", https://www.example.com/ (93).
First tries to open the page timed out: Chrome's certificate check answered after 2-39 s in its first minutes (its limit is 30 s) with four
VMs on two cores; minutes later the same page came at once. Not a wrong check: the network log says valid path, status 0.
Repaired: 01a91c98 ... 9c7d2c0a, f49362c5 (folders deleted by handle), 830c5167 (REX's loaded DLLs deleted one by one, links, known folders).
Uninstall before 830c5167: icon and entry gone, but code 20 (failed) and folders left. Repeating it with the repaired build now.
NEXT: result of that uninstall; NT 3.51 (/home/claude/vm/A35/c351.raw); Blox7/Studio7 (/tmp/apps/bx/rel, from the project's release page).

## 28 Dec 11:55 - Chrome's own set-ups (NT 3.1)
SEEN on NT 3.1 (1024 MB; with 512 MB the set-up passes the updater's 15 minutes on this loaded host):
* ChromeStandaloneSetup.exe through REXLDR: "Installation complete" (80), exit code 0, icon with Chrome's picture (81), start by it, menu (79),
  https://www.example.com/ (78), new tab page (82). First-run page without "managed by your organization" (83); new tab page zoomed out (84).
* Picture 80, grey corner: Google's own background picture has a green glow there, (192,222,203) at the corner; in 16 colours that is C0C0C0. Not a REX fault.
* Picture 82, arc at "hrome": Google's search box lies over its "Customize Chrome" button at 480 lines; 84 shows both whole. The frame at the
  lower edge is Chrome's window frame of NT 3.1.
* Second start opens the page in the running Chrome (was: ended with code 21).
Repaired since: 9399ddf5..d3d246a3 (see git log), probes lyrtst rgnbtn basetst dwfall msgwfind yieldtst starvtst isostst.
OPEN: Close button's corners in the updater's own window (probe only so far); splash specks; Chrome fills its window black itself until its first
picture is ready; uninstall; ChromeSetup.exe (online); NT 3.51; 95/98.
To be decided by the coordinator: the bar "unsupported command-line flag: --disable-gpu-sandbox" is Chrome's own, true warning; not hidden.

## 28 Dec 06:20 - Chrome's own set-ups (NT 3.1), in progress
Seen on the VM (NT 3.1, 512 MB): ChromeStandaloneSetup.exe -> updater + services installed, "Installing..." (75), Chrome 159.0.8154.113
unpacked and copied to C:\Program Files\Google\Chrome; installed chrome.exe opens its first-run page (76) and its main window (77).
NOT yet: the updater's own window ended with "Install error: 0x80040904" (its limit of 15 minutes; setup.exe needed 18 here, paging);
no icons in Program Manager in that run (deadlock, fixed afterwards in 33707e9b, not re-run yet); setup.exe did not end by itself in that run;
page loading, uninstall, ChromeSetup.exe (online), NT 3.51, 95/98.
Open faults: bar "unsupported command-line flag" (REX's switches); "Your device is managed by your organization"; corners of the
updater's buttons black; splash with specks.
Commits: 91b9809a a3d071df 8fe9cd18 b5dee2d7 2af7e563 3496b137 9399ddf5 c85e0dfb b3c3811d 33707e9b b1c78eec b7195594

# apps worker - status (branch wk-apps; since 22 Dec 22:10 with the programs of office, net, media)

## 23 Dec, 21:45 - VS Code on NT 3.1: closes completely with a folder open; an extension installed from a .vsix; three faults of the common layer repaired
**NEXT STEP (after a restart, go on here):** merge of master 72b5174f is in the tree, the full build runs (log /tmp/apps/full.log), then `python3 -I tools/verify_build.py`, commit, `source /tmp/apps/cr/net.env; MEM=704 $V boot deploy net gdb; bash /tmp/apps/cr/nic.sh`. Extensions are in D:\EXT now (C:\VSC.BAT starts Code with --extensions-dir=D:\EXT; C: has too little room), files to install in D:\VSIX (dracula.vsix, python.vsix 2023.22.1, the newest for VS Code 1.83). VS Code's own command line: `CODE.EXE resources\app\out\cli.js --ms-enable-electron-run-as-node --extensions-dir=D:\EXT --install-extension NAME` with ELECTRON_RUN_AS_NODE=1. Then: marketplace (code-runner), Python extension, F5 with SUM.JS and HELLO.PY, tasks, settings; then Word with an Excel chart on the new OLE32 (coordinator, 21:36).
SEEN on NT 3.1:
* VS Code closed with Alt+F4 with the folder open: ends completely, guest idle (19:33) - f944bfe6 confirmed in VS Code itself.
* `code --version`, `--install-extension dracula.vsix` ("successfully installed", in under a minute), `--list-extensions` shows dracula-theme.theme-dracula@2.25.1. Not yet looked at in the window.
* The marketplace answers in the Extensions view, but the list did not appear within 8 minutes: VS Code 1.83 asks for ALL versions of the Python extension (7 MB; its newest needs a newer VS Code), and the connection was cut off after 206 s before that had arrived. An extension with few versions was downloaded completely by the command line, which then hung (repaired, see 4., to be seen again).
Repaired, each with a probe:
1. e981b7ca: ReadDirectoryChangesW with a completion routine was refused before NT 4.0; VS Code's folder watcher failed and was started again every few minutes (a new process each time). Probe watapc.
2. 281a070c: CREATE_NO_WINDOW is unknown before NT 4.0: black console windows "git.exe" stood over VS Code (GUI fault). Probe nowin. (95/98/ME get the same way; not looked at there.)
3. 281a070c, 61ebea18: processes that never end: git.exe stood in REXCORE's runtime library, which waited for the lock of a thread that ExitProcess had ended. REX's DLLs no longer tidy up in a process that ends; ExitProcess on NT 3.x takes loader and heap first, as Vista does. NT 3.1 itself leaves 5 of 60 such processes standing, with REX 0 of about 700 (probe endtst). Open: in about 1 of 300 the console window stays although every process has ended.
4. Winsock 2 on 1.1: a wait for data could miss data that had come (measured: 7300 bytes in the socket, Node.js waiting). My probe zeroread did not show the fault with the old build, so the cause is read from the code and the repair has to prove itself with the marketplace.
5. b595898f: REXLDR.COM hands files and pipes on to window programs and waits for them.
Tried and given up: a third disk on the second IDE channel (NT 3.1's FASTFAT crashed in the disk check, FORMAT stood at 0 percent).

## 23 Dec, 18:58 - VS Code on NT 3.1: Python and Node.js in its terminal, search in files, Git from its own views; it ends completely again
(done or replaced) `source /tmp/apps/cr/net.env; export MEM=704; $V boot deploy net gdb; bash /tmp/apps/cr/nic.sh`, `$V run 'C:\VSC.BAT C:\WORK'` (no trace: with it everything takes twice as long), then debugging of C:\WORK\SUM.JS (breakpoint on line 3, F5, Node.js), a task, the settings page, the marketplace over the network. Shut the guest down with /tmp/apps/bin/off2.sh (answers "End Task", checks the disks).
SEEN on NT 3.1 (each picture a step of its own):
* **66** a folder opened, Explorer with file icons, Welcome page. **67** the question "Do you trust the authors". **68** Git's state in the status bar and at the files, terminal in the folder. **69** `python hello.py` and `node sum.js` in the terminal, Node's colours too. **70** search in files (rg.exe). **71** a file staged. **72** committed from the source control view, `git log --stat` in the terminal: "6159c8d (HEAD -> master) First commit on NT 3.1".
* Repaired: VS Code stayed in memory without a window when it was closed with a folder or terminal open, or after "Reopen": a watched folder's pending call was not reported when its handle was closed (f944bfe6, probe watport). To be seen again in VS Code itself.
GUI list, open: (a) the tooltip of a Welcome card was visible at its right end only (18:14), (b) the check box in "Do you trust the authors" is not to be seen on 16 colours - to be looked at with WINVBE in more colours, (c) "The window is not responding" comes when the renderer needs more than 15 seconds for one input: with the emulator at half a processor core that happens; the time is Electron's own.

## 23 Dec, 18:05 - the terminal works in VS Code on NT 3.1; Git, Node.js 18 and Python 3.8 run there as well
(done or replaced) VM `office` runs with the restricted network card (`source /tmp/apps/cr/net.env; export MEM=704; $V boot deploy net gdb; bash /tmp/apps/cr/nic.sh`). Start: `$V run 'C:\VSC.BAT C:\WORK'` (PATH with C:\PY, C:\GIT\CMD, C:\NODE; proxy). Then your list of 17:05: (2) run hello.py, debug sum.js, tasks, search in files (rg.exe), source control, settings page; (3) marketplace, one extension from it and one .vsix; then the question "not responding". After that: a process of VS Code stayed when it was closed with a terminal open (17:33, NT's shutdown had to ask); FULL build (quick ones since 15:47); Chrome with a normal page; SP3.
SEEN on NT 3.1:
* **64-vscode-terminal-nt31.png, 65-vscode-terminal-commands-nt31.png**: VS Code's terminal with NT 3.1's cmd.exe: cd, dir, type.
* How: a real pseudo console in the common layer (batch 369): CreatePseudoConsole / Resize / Close and the start attribute; a hidden console owned by a mode of REXNONE.EXE is read and sent as a terminal's sequences. Probe ptytst 0 wrong (size seen from inside, colours, 20 lines on a screen of 12, cursor keys, new size, Ctrl+C, end); an emulator that is not ours (pyte) shows the same screen. Limits: 16 colours, no mouse, no AttachConsole from outside, the cursor's start position is not taken over.
* Outside VS Code: `git version 2.45.2.windows.1`, git init and status; Node.js v18.20.8 with a script, a child process, os.hostname; Python 3.8.10 with ssl, ctypes, sqlite3.
* VS Code's window is dark from the first moment, without NT's title bar and without the old screen in it.
Repaired, each with a probe: WM_NCPAINT for the whole window (captst), RtlNtStatusToDosError for Windows errors kept as statuses ("read UNKNOWN", uvread), GetFinalPathNameByHandle showed REX's own folder (Git, modtst), PAGE_TARGETS_INVALID (Node.js, cfgtst), a description for Node.js.
**For everybody:** (1) `vm.py up` fails: REXSHIM.DLL does not fit on a floppy any more, compressed as well; (2) `vm.py up` does not copy REXLDR.COM and REXNONE.EXE - probes run through REXLDR.COM then use old tables; (3) `vm.py tree` loses the small letters of 8.3 names (Python does not find _ssl.pyd then) - unpack archives in the guest; (4) verify_build.py now compares rexcorel.h with REXCORE's exports: a missing one stops every program (c0000139).
Mistake of mine: at 17:33 the VM was turned off while a VS Code process hung; 19 log and database files of VS Code had one cluster too many, repaired with fsck.fat -a, nothing lost.

## 23 Dec, 16:45 - VS Code 1.83.1 on NT 3.1: write, save, commands, side bar work; it ends as it should
(done or replaced) (1) NT's title bar in VS Code's window while it loads (WM_NCPAINT for the whole window, shimapi80.c, probe captst); (2) the terminal: CreatePseudoConsole and its companions (Windows 10) as a new batch 369+ with a helper program that owns the hidden console; (3) VS Code again: language server, terminal, run hello.py needs a Python on the guest, breakpoint in a JavaScript file (VS Code brings its own debugger for it).
SEEN on NT 3.1 (build of 96753de2):
* **58, 59**: the page "Get Started with VS Code", with the pictures of the colour themes. **60**: Ctrl+S, the Save As dialog. **61-vscode-python-file-saved-nt31.png**: three lines of Python typed, colours of the language, path line, saved; the file on the disk is right to the byte. The command palette (F1) with search, "Terminal: Select Default Profile" finds NT's cmd.exe. **63**: Explorer side bar, output panel.
* VS Code closed with Alt+F4: ends completely, processor 98 % idle afterwards (batch 367; before, it kept the processor for ever).
* No "not responding" question in this run. Start to usable window: about 6 minutes, until idle about 12.
* **Measured where the time goes** (857 looks at the processor while it loads): VS Code's own code 65 %, NT's kernel 17 %, REX 2 %. The slowness is the emulator and the shared machine (load 3 to 6 on two cores), not REX.
NOT working yet: **terminal** (62: VS Code wants PowerShell, a user can choose the Command Prompt; then "Cannot launch conpty": the pseudo console of Windows 10, REX says honestly that it is missing). **JSON language server** ended ("read ENOTCONN"): cause found and repaired (pipe names "\\?\pipe\...", probe uvpipe), not looked at in VS Code again yet.
Repaired since 15:20: batch 367 CancelSynchronousIo (tried now, probe synccan), batch 368 (no old screen in a window that has not painted yet, probe basetst), pipe names (probe uvpipe). Merged e11bdc1f, FULL build + verify_build good at 15:47 (quick builds since then).
**For everybody: `vm.py up` fails since the merge** - REXSHIM.DLL is larger than a floppy even when compressed ("Disk full"). My way round it, for my VM: /tmp/apps/bin/up2.sh (two halves on two floppies).

## 23 Dec, 15:55 - VS Code's window without the question (picture 57); why the machine stood still after it was closed; disk space
(done or replaced) VM `office` is off, both disks checked (fsck.fat -n: clean). Full build of the merge with e11bdc1f runs (log /tmp/apps/bfull.log); then `$V boot deploy gdb` (MEM=640, EXTRA unset), probe synccan (`REX=1 bash /tmp/apps/bin/pr.sh /tmp/apps/o/SYNCCAN.EXE 60`), then VS Code through REXLDR, profile with /tmp/apps/bin/prof.py while it loads.
* **57-vscode-window-loaded-nt31.png**: SEEN: the whole window, no question in front. Two clicks closed the notifications. Ctrl+N came too late: the question "not responding" was back, and what I typed went into it and into Program Manager. So: editing is NOT seen yet.
* Closed VS Code never ended: libuv calls a thread back from a read of a pipe with CancelSynchronousIo and tries for ever; REXSHIM said "nothing to cancel". One waiting process took the processor from everything (the next VS Code stood for 14 minutes; when I released the loop by hand in the debugger it went on at once). Repaired in batch 367 (aca1c56c), built, NOT yet tried on a VM.
* OPEN: while VS Code loads, its window shows a title bar of NT and what was on the screen before instead of its dark area.
* OPEN: how much of the slowness is the emulator (my VM got 40 % of a core, load 5 on 2 cores) and how much is REX: to be measured.
* **Disk: 590 MB came back** (my copies: Wine prefix, unpacked Office 2007 and SP3 - the originals are in the uploads, untouched -, VS Code's installer, old test files). item3-programs.tar.zst (365 MB) stays until item 3 is done: it holds installers and installed programs that are nowhere else. c4-o12-installed.qcow2 stays.

## 23 Dec, 15:20 - Visual Studio Code 1.83.1 (32-bit, original set-up) installs and shows its window on NT 3.1
(done or replaced) VS Code without the trace (VM `office`, MEM=640, no network card): `$V rex 'C:\PROGRA~1\MICROS~4\CODE.EXE'`; window, menus, open / edit / save a file, terminal, run, breakpoint; pictures 57+. Then a full build + verify_build (only QUICK builds since 4583104b), then Chrome with a normal page, then SP3. Lazarus waits for space on C: (3.7 GB with 64 KB clusters).
SEEN on NT 3.1:
* 53, 54: the original set-up from the licence to "Completing"; 55: the group "Visual Studio Code" with its item and icon in Program Manager.
* **56-vscode-first-window-not-responding-question-nt31.png**: VS Code's window with activity bar, search field, notifications, status bar. In front of it its own question "The window is not responding": the first start took minutes (emulator with load 4 on two cores, and my trace wrote 8,000 lines to the disk). Tab and a click work in it; it came back while the window was still busy. NOT yet seen: typing, menus, files, terminal.
Repaired on the way, all in the common layer, each with a probe that failed before and passes now:
* 6865899f Inno Setup installers are told the Windows they ask for; ece588dd RTF shows the text of links (licence pages).
* 42609938 shortcuts have the property store of Windows 7 (set-up: "Interface not supported."; probe lnktst; an independent reader finds the same block in the .lnk file, it does not decode the yes/no, number and class values - those only my own probe read back).
* 77e64c64 GetModuleHandle finds what LoadLibrary gave also under its path (probe modtst, 20 wrong before): VS Code called function 135 of its own program file.
* bf594bd4 command lines of any length for programs in folders with long names (probe cmdlen, 15 of 24 wrong before; with two threads one child got the other's command line).
* 87e0cbe8 names with the prefix \\?\ in LoadLibrary (Node.js's native modules); batch 366 GetHostNameW (probe hosttst).
Known: the logo is teal instead of blue because the guest's display has 16 colours, as in all my pictures. `$V off` did not see the "safe to turn off" screen once while VS Code hung (14:50); the guest started normally afterwards, its disks are to be checked when it is off.
For other workers: the first `$V run` after a boot is sometimes lost; `start PROGRAM.EXE` runs the program with the REX files beside it (old ones after an update) - start it through REXLDR. The compiler wrapper's object cache watches headers only in relative -I folders.

## 23 Dec, 13:50 - disk space (coordinator 13:35): what went, what stays
* Went: /home/claude/vm/apps (disk and floppies, 1.2 GB), /tmp/net/un/cft (Chrome's host copy, 370 MB: official download, the guest has it on D:), /tmp/media/w w3 r11 r12 wd wpfx (test outputs and a Wine prefix).
* The old machine was still needed for item 3: its disk held the installed programs (PeaZip, DiskGenius, HWiNFO, HWMonitor, HDDScan, Victoria, Core Temp, Prime95, WinRAR, CrystalDiskInfo, CM2004) and installers that are nowhere else (AIDA64, VLC, K-Lite, IrfanView, PeaZip). Saved first: /tmp/apps/item3-programs.tar.zst (382 MB, 1520 files, compared byte for byte in number and size).
* Stays: /tmp/office/c4-o12-installed.qcow2 (as you say), /tmp/net/src (188 MB: it has changed Wine sources, wine-mod; I do not know whether all of it is in the repository), /tmp/media/dl (players and films for item 4).
* Lazarus 4.8 (checked: MD5 and SHA-1 as published) has 37,197 files: 1.6 GB, but 3.7 GB on C: with its clusters of 64 KB. It does not fit into the guest now (1.4 GB free). VS Code 1.83.1 (last 32-bit, Microsoft's own server, checksum right, 397 MB) comes first.

## 23 Dec, 13:35 - Chrome 159: pages come over the network with every socket handed over; it is SLOW in QEMU
**NEXT STEP (after a restart, go on here):** Lazarus (download.lazarus-ide.org, win32), original set-up on NT 3.1 in the VM `office` (C: 1.4 GB free): install, start, new project, compile, run, breakpoint, pictures 53+. Then VS Code. VM is off while I build or read.
SEEN on NT 3.1 (build of 4dca7bc5 and later):
* The handed-over sockets are used: 13 connections of www.google.com, accounts.google.com, update.googleapis.com, en.wikipedia.org, www.wikimedia.org with complete TLS exchanges.
* **52-chrome159-wikimedia-refusal-page-with-picture-nt31.png**: typed address en.wikipedia.org/wiki/Windows_NT_3.1. What came is Wikimedia's own refusal ("We suspect this request is automated") - they block this environment's address; I did not try to get round it. As a picture it shows a page with text and a picture from the network: first text within 67 s, complete 111 s after "Reload". Please do not call it "Wikipedia works".
* **What is NOT good yet:** the first 5 to 7 minutes after Chrome's start. Its main thread computes and answers the network process only in between (nothing for 25 to 35 s, then six sockets at once), so requests in that time still end with "took too long to respond", now because of slowness, not because they are never answered. In one run the page process was reported "Page Unresponsive" for a while. Measured: guest at 96 % while QEMU gets about half a core (load 4 to 6). Two suspicions I checked and dropped: no paging, no lost messages between the processes. How fast it is on real hardware is not known.
* A page seen in one of these runs came from Chrome's cache (no connection to example.com in the log): not counted.
* Bubble: the corner took the colour of the window's frame; repaired (probe lyrtst 12 checks, 0 wrong), not looked at in Chrome again yet.
* Known limit: a socket Chrome asks for and gives up before it is used stays open in the network process until that ends.

## 23 Dec, 12:55 - why Chrome's first try "took too long to respond": the real cause (WSADuplicateSocket)
(done or replaced) cold starts of Chrome with this build (`/tmp/apps/cr/go.sh 5 https://www.example.com/`, look at /tmp/net/relay.log and /tmp/apps/cr/m*.png), count how many of them bring the page; a local page, typing; then Code::Blocks or Lazarus, then VS Code (LANGS.md). VM off while building or reading.
* wk-me b01158b8 is merged (4583104b): full build, verify_build "all required binaries present, complete and loadable", checkconv 0. SYSTEM32\_REX of my guest holds IMDISK.CPL only; KERNEL32, USER32, GDI32 are byte for byte the shipped ones.
* **Correction:** the commit a71fc89c says starving threads were the cause of the time-out. That was wrong: with it the next start failed the same way. The starving was real (two threads with two switches in 16 s; and my first watcher held Chrome's main thread down, which was my fault), it is repaired, but it was a second fault.
* The cause, read in chrome.dll and in Chrome's own network log: the browser makes the sockets of the network process and hands them over with WSADuplicateSocket. REXSHIM refused that on NT 3.1, Chrome then sends an empty answer, and none of 30 requests in 230 s was ever answered.
* Repaired: real support (probe sockdup: a new and an already connected socket, handed to another process, source closed: both work on NT 3.1). Limit: REXSHIM's IPv6 sockets are still refused.
* 51-chrome159-bubble-soft-edge-nt31.png: the bubble without the black frame (the page behind it is Chrome's time-out page).

## 23 Dec, 11:50 - the black frame round Chrome's bubbles is gone; its cause concerns all programs of several processes (commits aadc6fcb, beaf84df and "No title bar ...")
(done or replaced) why Chrome's first try ends with "took too long to respond" without one packet: `/tmp/apps/cr/go.sh 6 'https://www.example.com/ --log-net-log=D:\CR\NET.TXT'`, close Chrome with Alt+F4 (then the file is complete), read D:\CR\NET.TXT; picture 51 of the clean bubble; then a local page and typing; then Code::Blocks or Lazarus; then SP3 when there is disk space.
SEEN on NT 3.1 (Chrome's window, build of beaf84df): the bubble "Restore pages?" with a soft edge, the lines behind it go on under the edge, right colours. Picture follows (the one I have shows the next fault).
* Cause of the black frame: NT 3.1 looks up the names of window properties in each program's own table. Chrome's GPU process asked the browser's window for "Chrome.WindowTranslucent", did not find it and drew without mixing. Repaired in shimapi188.c for NT 3.x: named properties are seen by all processes (probe proptst: 6 of 13 wrong before, 0 now).
* The mixed edge showed what had been there before Chrome: layered windows look at the pixels beside them now (probe lyrtst: 5 of 9 wrong before, 0 now). Limit, as before: a see-through part more than 24 pixels inside keeps the old content.
* Next fault seen and repaired: NT's own title bar appeared over Chrome's tabs when the page's title changed (the one I saw once in Excel is probably the same; not checked). Probe captst: 3 of 7 wrong before, 0 now.
* The small square with the magnifier at the lower right is no fault: it is REX's own notification area with Chrome's icon.
* **Open, not hidden:** in 4 of 6 starts since 10:15 Chrome's first try for the page ended with "took too long to respond"; in 2 the page came (once at the first try, once by itself after that). Cause not known yet.

## 23 Dec, 11:00 - **Chrome 159 shows a web page over HTTPS on Windows NT 3.1** (commits 3081978b, 11a26a8c)
(done or replaced) black frame: cause found (window property by name not seen by the GPU process), repaired in the commit "Window properties with a name ..."; look at Chrome with it (`/tmp/apps/cr/go.sh 8 https://www.example.com/`, pictures /tmp/apps/cr/m*.png); then a local page and typing; then Code::Blocks or Lazarus; then SP3 when there is disk space.
SEEN (VM `office`, NT 3.1, 768 MB, Chrome for Testing 159.0.8154.112 win32, build of 11a26a8c):
* **49-chrome159-example-com-https-nt31.png**: https://www.example.com/ with its text in English, Arabic (joined, right to left) and Chinese; no certificate warning; no crash in 9 minutes. 50-chrome159-connection-is-secure-nt31.png: Chrome's own site information says "Connection is secure".
* To be said with the pictures: the way out is this environment's proxy, whose CA was added to the test guest's trusted roots (as with a company proxy); the page came about 4 to 5 minutes after the start, and the first try ended with "took too long to respond", then Chrome loaded it by itself. Slow because of QEMU and a loaded host; not measured how slow on real hardware.
* Faults seen in the picture: **black frame** round the bubbles; a small square with a magnifier at the lower right (608,448) - not judged yet.
* Repaired on the way: RoInitialize did not go through the place that keeps the apartment (Chrome's own check ended the browser a second time); an OLE32 that was not loaded yet was left out.
* Your 10:20 points: 2 (CA in the root store) is done as you say; 3 and 4 read; 5: SP3 waits for you. LANGS.md read.
* Not in your merge yet: 3081978b, 11a26a8c (QUICK=1 builds, probe apttst 0 wrong).

## 23 Dec, 10:25 - Chrome 159 on NT 3.1 draws pages and speaks TLS over the network; www.example.com itself not seen yet
(done or replaced) `/tmp/apps/cr/go.sh 7 https://www.example.com/` with the build of the commit "A thread's COM apartment ..."; picture 49; a local page; then the black frame of the "Restore pages?" bubble (coordinator 10:20: mix in what is below, or cut the transparent part out with a region; never black). SP3 waits for disk space (coordinator clears his D:).
SEEN: 47-chrome159-own-error-page-nt31.png (Chrome's own "No internet" page: the first page its page process drew; the guest had no network then), 48-chrome159-certificate-refused-nt31.png (TLS works, the certificate is refused).
* 48 was **right of Chrome**: the certificate it got is signed by this environment's inspecting proxy, not by example.com's own issuer. The proxy's CA is in the test guest's user root store now (src/test/addroot.c, CryptoAPI, as an administrator does it; read back: 247 roots, this one once). No switch, nothing turned off, the CA is in no REX file. Chrome's own updater then got through with "error 0" - so Chrome reads REX's root store.
* Guest `office`: TCP/IP and RLTKLANT installed through Control Panel; restrict=on checked at each boot.
* Repaired: 523a958e (a starving thread stays down until it waits; lowered once instead of up to 18 times), and the COM apartment in the thread block (Chrome's browser process ended itself by its own check; probe apttst: 6 of 11 wrong before, 0 now; NT 3.1 only).
* These two commits are newer than what you merged at 10:20 or may be: 523a958e, a3219884 are in, the apartment one is not. Built QUICK=1 only.

## 23 Dec, 09:40 - MY MISTAKE: my VM ran with an unrestricted network card from 07:32 to 09:33
The rule is "VM networking only via restrict=on + guestfwd". I had put the card's options into EXTRA_NET, vm.py reads EXTRA; with "net" and without EXTRA QEMU adds its own card (e1000, restrict=off, seen with "info network").
**Nothing can have gone out:** the guest `office` has no network installed (no TCP/IP, no card driver, no workstation in its registry; only NDIS.SYS), and QEMU's table of connections was empty. VM turned off at once, set-up corrected, and my script turns a VM off that is not restricted.
/home/claude/out/net/env.sh still uses the name EXTRA_NET: whoever takes it over falls into the same trap. Proposal for the shared vm.py (I have not changed it): refuse "net" when EXTRA has no "restrict=on".
The other running VMs: java and games have restrict=on, N and nt have no card.

## 23 Dec, 09:15 - Chrome 159: the page process no longer dies (commit 4aa38224); the page itself is not there yet
(done or replaced) guest `office` has TCP/IP + RLTKLANT since 09:45 (10.0.2.15, restrict=on checked, NETTEST reaches the proxy); `/tmp/apps/cr/go.sh 7 https://www.example.com/`, picture 48; then a local page, the black frame of the bubble, a FULL build with verify_build and checkconv; then SP3.
SEEN (VM `office`, NT 3.1, 768 MB): typing into the address bar works, "https://www.example.com/" and Enter: the tab says "www.example.com" and turns its circle. **No page yet**, no connection has reached the relay yet.
* Repaired (4aa38224, concerns everybody): a program started with a list of handles (STARTUPINFOEX - Chrome, Electron, build tools) lost NTDLL's own semaphore at its start, because the handle of the current directory was closed in the child but still named in its parameters. It ended with c0000022 / c0000024 the first time two threads had to wait for a new lock. Probe src/test/semtst.c: 3 of 6 cases wrong before, 0 after. Seen on NT 3.1 only; the code is for all systems from NT 3.1 to XP.
* In work: the page process still spins while DirectWrite is looked for. The watcher of batch 365 gave the spinning thread its priority back again and again (120 times), because a third of the processor looked like "needs less".
* My builds since c93f7d72 are QUICK=1 only (no x64): please merge 4aa38224 only after I have written "full build clean" here.
* Not touched yet: SP3, Chromium, Supermium, VS Code, Visual Studio, items 3 to 5 of TASK.md.

## 23 Dec, 08:10 - **Chrome 159 has its window on Windows NT 3.1** (commit 928d9c6f; picture 46-chrome159-first-window-nt31.png)
SEEN (VM `office`, 768 MB, Chrome for Testing 159.0.8154.112 win32, with a window, page about:blank): tab strip, address bar with the marked address, buttons, menu button, Chrome's two notices, the empty
page; about 2 minutes after the start. **No web page yet**: it did not take what I typed. Two causes so far, both NT 3.1's and not Chrome's alone:
* Deadlock, repaired (928d9c6f): InitializeCriticalSection of NT 3.1 waits for the loader's lock; a starting thread holds it and waited in REXSHIM for the thread that was making a section. **Every program of many threads
  could stand still by this** (Java, Firefox, games): look at old "hangs" again.
* A thread starves, in work (batch 365): Chrome's page process spins until another thread has loaded DirectWrite; the spinning one has the higher priority, NT 3.1 lets the other one never through (270 s for one LoadLibrary, measured).
  Later systems lift such threads; REXSHIM will let the two take turns. Probe: src/test/hogtest.c.
The first preparation of Chrome takes 3 minutes now (13 yesterday). vm/net has no disks any more (gone at 03:39, not by me), so Chrome is on D: of `office`.
The session server's restart at 08:05 cost nothing: tree, build and VM were intact.

## 23 Dec, 07:40 - SP3 put back: the host's disk (a question for you)
**SP3 of Office 2007 needs about 1.7 GB on the host at its peak** (370 MB set-up, 519 MB unpacked, the patch files kept in C:\WINNT31\Installer, the new files); 2.6 GB are free for everybody. I do not start it
like that: a full disk would damage the others' VMs. If you can free about 2 GB, or say so, I do it next. My one snapshot (/tmp/office/c4-o12-installed.qcow2, 1.4 GB) is the only way back if SP3 spoils the disk, so I keep it.
PowerPoint's missing "A" before "Fonts": it is drawn into a 19 x 19 bitmap (seen in the trace), then no call puts it on the ribbon; which check refuses it is not known yet. Left open after 50 minutes.
Full build of 97bef05d: verify_build and checkconv clean. Going on with TASK.md 2: Chrome's window.

## 23 Dec, 07:05 - PowerPoint 2007 runs; Office's file dialogs and tooltips repaired (master 10f31b81 merged in 622aacb9; newest commit 03d21c31)
**PowerPoint 2007 on NT 3.1, SEEN**: start (43-powerpoint2007-start-nt31.png), two slides with title and points, notes pane, Design tab, the gallery of themes with its previews
(44-powerpoint2007-themes-nt31.png), a theme applied, slide show on the whole screen (45-powerpoint2007-slide-show-nt31.png), Save As, the .pptx in the Open dialog with PowerPoint's own icon.
**Excel 2007 again on the merged state**: chart as before; Save As fits the screen, with Excel's icons (39), with "Web Page" and its extra controls (40), Desktop and My Documents in the list of
"Save in" (41), a large tooltip of the ribbon that can be read (42). Your questions of 04:51: legend text (a60bf317), tooltip text, height of Save As: done; Document Recovery: its time is right in Excel (4:45 AM for a file of 04:45).
| What was wrong | Cause (measured) | Commit |
|---|---|---|
| "RunDLL cannot respond to the End Task request" at every shutdown of NT 3.1 after an OLE program | my RXRPCSS took no window messages | 58ac5794 |
| Save As higher than the screen, hole in the middle, "Places" with bare paths | our IFileDialog kept room for controls that are hidden | 0e9bbc1e and the two after it |
| no icons for .xlsx, .docx, .pptx | PrivateExtractIcons did not find long folder names on 8.3 drives | 0e9bbc1e |
| tooltips: grey writing on dark dots | GradientFill with a round clip region went to GDI's dithered brushes | 3d2500ce |
| PowerPoint ended when its Design tab opened | SendMessageTimeout with NULL for the answer: NT 3.1 writes to address 0 | 03d21c31 (**dedddece names a wrong cause for this**; what it does, keeping ebx/esi/edi around window procedures as Windows 2000 does, is right for itself: regtest.c ends without it) |

OPEN: PowerPoint, Design tab: the small "A" before "Fonts" is missing (it is drawn into a bitmap, but never put on the ribbon; in work); Clip Art pane: "Go" has no text; the lowest line of the screen
(1 pixel) is not painted under Excel's window. The black piece in Excel's formula bar: not seen in 14 tries since the merge (1 of 5 before) - probably your repair of 32-bit buffers.
The new layout of the file dialog is for NT 3.x only; 9x / NT 4.0 / 2000 / XP have the old one (not tested there). Next: SP3 (needs about 1.7 GB on the host while it runs), then Chrome, Supermium, VS Code.
QUICK builds since the merge; the full build comes with the next clean point.

## 23 Dec, 04:55 - Excel 2007 runs with charts; Word 2007 types, saves and opens (commits 4ccba2ea, 7d7f9d38, f598654a, a60bf317, 0323b1eb)
**Excel 2007 on NT 3.1, SEEN** (VM `office`, 16 colours): ribbon, formula bar, sheet, status bar; text, numbers and a formula (12+30+58 = 100, picture 36-excel2007-typing-sum-nt31.png);
Insert tab, chart gallery, column chart with axis numbers and legend (37-excel2007-chart-nt31.png), a chart sheet (F11), pie chart, tooltips over the chart; Save As, the saved .xlsx opened again
with its chart; the chart after saving, scrolling and after another program covered it (38-excel2007-saved-chart-nt31.png).
| What was wrong | Cause (measured) | Commit |
|---|---|---|
| Excel's window stayed white, every part 0 pixels wide | GetClassLong(GCL_WNDPROC) gave REXSHIM's thunk instead of Excel's own procedure (NT 3.x, 4.0); and NT 3.1 keeps back the WM_SIZE of the first ShowWindow of a window made maximized (sh1test.c) | f598654a |
| no text in charts (legend, axes) | after an update of REX, REXLDR wrote its own RICHED20.DLL and USP10.DLL over Office's: **every program that brings a DLL of the name of one of our runtime DLLs was concerned**; a DLL replaced before gets its original back | a60bf317 |
| bars, lines and ground of a chart gone after each repaint | GetMonitorInfoA left out the device's name: the real GDI+ (OGL.DLL) knew no monitor and dropped all it painted directly on a window - **any program with its own GDI+** | 0323b1eb |

**Word 2007, SEEN**: start without a message, typing at once, AutoCorrect, wavy line, Calibri (33), Save As (34), the saved .docx closed and opened again (35), Font dialog, Office menu, clean end.
Causes: RedrawWindow with a region (NT 3.1's USER32 hands over the wrong number), font files registered in \FONTS instead of \SYSTEM, ILGetNext at the end of a list, GetVolumeInformation without long names.

OPEN, next in this order: (1) Excel: a piece of the formula bar or of the sheet tabs is black now and then after another window went (in work, 1 of 5 times); (2) Save As / Open of Office: too tall,
"Tools", "Save Thumbnail", "Places" at wrong places; (3) large tooltips of the ribbon hard to read on 16 colours; (4) Document Recovery: times hours off. Once, at the very first save, Excel had NT 3.1's own
title bar and a white ribbon (picture not kept as a result); not seen again in 4 tries, cause not found - a window asleep is not the reason (hngtest.c). Not looked at: Word's right-click menu, Paragraph, Print.
Then PowerPoint, SP3, TASK.md 2 to 5. **Not tested on other systems.** Commits after 7d7f9d38 were built without x64 (QUICK); the full build with verify_build / checkconv comes with the merge.

For the other workers: at 02:31 I ended a debugger with `pkill -f` and a pattern that fits everybody's `gdb ... ntg.py`. If a gdb session of yours ended by itself at that time, that was me. My scripts
stop only their own debugger by its number now. NT 3.1 probes new in src/test: sh1test, hngtest, rndtest, memst; `REX_MSGTRACE=2` + Scroll Lock records frame and paint messages.

## 23 Dec, 00:50 - Word 2007 on NT 3.1: ribbon, menus, document window, typing (commit 60e36539)
SEEN on NT 3.1 (picture 32-word2007-document-ribbon-nt31.png; VM `office`): Word 2007 starts without any message; Office button, quick access bar, all tabs, ribbon with its
pictures (Home, Insert), Office menu with pictures (New, Open, Save ... Word Options, Exit Word), document with typed text and the wavy line under misspelt words, status bar
("Page: 1 of 1", "Words: 8"), view buttons, zoom slider, Document Recovery pane after a killed run. Before (22:15): no Office button, black line in the document, status bar
drawn a second time in the upper left corner, "This document could not be registered".
* What was behind it, all repaired in the common layer: NT 3.1's GDI says "complex" for an empty clip region; programs of today on a 16-colour display (they see 32 bits now:
  every program linked with Visual C++ 2005 or later - **may change how other programs look on the VMs' VGA display; tell me when one looks worse**); WM_NCACTIVATE with -1;
  no running object table on NT 3.1 (own server RXRPCSS.DLL now: links between documents, GetObject); the number of the caret's timer message; GDI's batch before waiting.
* OPEN in Word: the last letters typed appear only with the next key or window change (in work: Word's update of the window stops itself, src: its idle task);
  Calibri / Cambria are named but Times New Roman is drawn (are Office's fonts registered?); a time in the recovery pane two hours early; right-click menu, dialogs
  (Font, Paragraph, Open, Save, Print), saving and loading a .DOCX not looked at yet. Excel and PowerPoint next, then SP3.
* The merge of 21:13: 7-Zip and Notepad++ not looked at again yet (next clean point); Word got no worse by it.


**For the coordinator, 19:45 - a fault in master for every ANSI program with atom properties (Delphi, Lazarus) on NT 3.x:**
batch 188's A functions lost each property at once (shimhost.h turned them into REXSHIM's own table, which keeps the
pointer to the name - a buffer on the stack).  Repaired in my last commit on wk-apps (one line, `#define REX_PROP_IMPL`
in shimapi188.c); please take it early: HxD, UltraISO, BOOTICE, Rufus-like programs are concerned too.  In the same commit:
SetWindowLong / GetWindowLong answer with the program's own window procedure, not with REXSHIM's thunk.

One line per program: what was SEEN on NT 3.1.  Screenshots in this folder.  Updated 22 Dec 19:45.

| # | Program | Seen on NT 3.1 |
|---|---|---|
| 1 | Rufus 4.16 | main window (01), settings (02), About (03), language menu in two columns, every script (04), log window opens; no "unofficial version" question. Open: Arabic / Hebrew names left to right and unjoined; SELECT dialog, "advanced" parts, licence not looked at |
| 2 | BOOTICE 1.3.4 | main window with both disks by name, size and letters (05), all seven tabs (06), Process MBR / PBR, Partition Management, Sector Editor with its toolbar (grey buttons fixed). VHD buttons are grey because virtdisk.dll is missing, as on XP |
| 3 | UltraISO 9.76 | original installer to its end, trial dialog, main window, every menu with pictures (07, 08), Configuration with its tabs (09), Convert dialog. Open: its driver ISODrive.sys does not start (error 127) - looked at together with Daemon Tools; opening / converting an image not tried yet |
| 4 | IrfanView 4.76 | original setup to its end; main window with toolbar, all menus (File in two columns, it is higher than the screen), Properties/Settings pages, About (11), image properties; PNG with alpha, JPEG (also 3000 x 2000), BMP, TIFF, GIF, next picture with Space, "1/6" to "6/6" (12); Explorer-style Open dialog with IrfanView's own part and live preview (13), list and details view, up, new folder with renaming, "Look in" list, Esc; Save dialog with IrfanView's JPEG options window beside it (16), a JPEG saved with the keyboard alone. Open: a 5 pixel grey strip beside the rename field while the text gets shorter; the plug-ins' setup opens right but is not installed yet; thumbnails, slideshow, effects not looked at |
| 5 | Winamp 5.92 | original installer to its end (14, 15), first setup (19); main window with the Bento skin in its full size, player, playlist and media library, song ticker, Options menu with texts, shortcuts and check marks (21), "Add Media to Library" (20), Preferences pages General, File Types, Playlist, Titles, Playback opened. Found and fixed in the common layer while getting there: a write past the end of a heap block (8-bit DIB sections), REX's own `_REX` folders seen by programs that search folders, windows that were never resized (`SetWindowPos` flags), a wait without end (`QueueUserAPC`), its library (integrity labels), menus without text, drawing outside clip regions, a deadlock when a thread begins (NT 3.1's loader lock). Its Preferences compared with the same pages under Wine: number fields had their arrows beside them (fixed for every dialog). It ends by itself: "process end" in the trace, no window left. Open: "missing a Microsoft DirectX component" from its installer (d3dx9_31.dll, for Milkdrop); MP3 / WAV not played yet (the sound driver AUDIONT is installed in the VM now) |
| 6 | ImDisk Toolkit | Control Panel: NT 3.1's own CONTROL.EXE opens without "msvcrt.dll could not be found" and shows "ImDisk Virtual Disk Driver" with its name and icon (17); it opens the real applet through RetroExtender (18), its menus and "Mount new virtual disk" look right. Not yet: RAM disk again, the stop screen |
| 7 | WinRAR 7.01 (last 32-bit) | original installer with its logo (22), "Browse for Folder" with the tree and "Make New Folder" (23), setup options (24), last page (25); main window (26), all menus, all seven settings pages (27), the archive dialog's seven pages; an archive made, tested (28), extracted - the extracted file is identical; folder tree of the extraction dialog (29); ends by itself. Open: at its first start WinRAR shows a web page (notifier.rarlab.com) in a window of its own; NT 3.1 has no web browser control, the window is empty there but for its OK button; the same control is needed for its help file (.CHM) |
| 8 | PeaZip 11.5.0 (32-bit) | original installer to its end (30, 31), custom folder, "not enough disk space" question; main window with drives, bookmarks, tooltip. In work: its icons are black squares, toolbar pictures missing |
| 9-18 | next: DiskGenius, CPU-Z, GPU-Z, AIDA64; later IDM, StarWind, Daemon Tools, ISOtoUSB, VLC, K-Lite | not started; files are on the VM |
| 19- | HWiNFO32 8.30, HWMonitor 1.68, HD Tune 2.55 and Pro 6.10 trial, HDDScan 4.1, Victoria 5.37, Core Temp 1.21, Prime95 30.19, Speccy 1.32, CrystalMark 2004R7 | not started; all on the VM's D: |
| - | EasyBCD | only given out after registering with a name and an e-mail address (neosmart.net): not downloaded |

After Office and Chrome: PeaZip's pictures (black squares; the 32-bit view for Lazarus programs of batch 261 was made for them and is to be seen), then DiskGenius, CPU-Z, GPU-Z, AIDA64, HWiNFO32, HWMonitor,
Core Temp, Prime95, Speccy, Foxit and the others in the table; sound (AUDIONT) with Winamp, VLC, K-Lite.

## for disks (the SMART bridge: designed and measured, NO code written)
* **Where it belongs**: `rex_DeviceIoControl` (shimapi26.c) asks the system first and calls `rexsh_diskctl` (shimapi151.c, mine; take it over)
  when that fails; IOCTL_STORAGE_QUERY_PROPERTY is `stor_query26` beside it (SCSI disks: strings from HARDWARE\DEVICEMAP\Scsi, bus
  always "SCSI"; ATDISK disks: `rexsh_atdisk`, model / firmware / serial number from DEVICEMAP\AtDisk).
* **What CrystalDiskInfo 9.9.5 asks** (its public source, AtaSmart.cpp), without WMI, for \\.\PhysicalDrive0-55: DISK_GET_DRIVE_GEOMETRY
  (must be FixedMedia), STORAGE_QUERY_PROPERTY (must succeed, else the disk is left out; bus type 17 = NVMe chooses the NVMe way), then
  IDENTIFY by IOCTL_ATA_PASS_THROUGH (4D02Ch) when it believes to be on XP or later, else SMART_RCV_DRIVE_DATA (7C088h) with target A0h,
  then B0h, at last SAT (IOCTL_SCSI_PASS_THROUGH 4D004h with CDB A1h / 85h on the same handle).  It wants exactly 528 bytes back from
  7C088h.  SMART on: 7C084h.  With "advanced disk search" also \\.\Scsi0: - Scsi15:, targets 0-7, "SCSIDISK" itself.
  NVMe: \\.\ScsiN: found by IOCTL_SCSI_GET_ADDRESS (41018h) on the disk's handle, then "NvmeMini".
* **What the drivers want** (read in rdc-idewin/src/idesatl.c): IOCTL_SCSI_MINIPORT (4D008h) on \\.\ScsiN:, SRB_IO_CONTROL (28 bytes) + SENDCMDINPARAMS
  (32 + data) / SENDCMDOUTPARAMS (16 + 512); ControlCode 1B0501h IDENTIFY, 0502h attributes, 0503h thresholds, 0504h enable, 0505h disable,
  0506h return status (8 register bytes), 0507h autosave, 0508h save, 0509h off-line tests, 050Ah auto off-line, 050Bh / 050Ch read / write log;
  bDriveNumber = the disk's TargetId (as disk.sys fills it in); ReturnCode 5 no such drive, 4 buffer too small; bDriverError 1 = the disk refused.
  Everything else (other ATA commands, registers back): ATA PASS-THROUGH(16) by IOCTL_SCSI_PASS_THROUGH on the port.
* **Not measured yet**: whether NT 3.1's SCSIDISK.SYS answers IOCTL_SCSI_GET_ADDRESS (else: go through the ports with IOCTL_SCSI_GET_INQUIRY_DATA
  4100Ch and count the claimed disks; ATDISK's disks come first), and which pass-through codes it forwards.
* **Test disks**: `EXTRA="-device ich9-ahci,id=ah -device ide-hd,drive=a,bus=ah.0 -device cmd646-ide,id=ci -device ide-hd,drive=b,bus=ci.0 -device nvme,drive=n,serial=N1 ..." $V boot`:
  the CMD646 is a second IDE controller for IDEWIN (ATDISK holds both channels of the PIIX).  Not tried.
* CrystalDiskInfo 9.9.5 lies on my D:\CDI, CrystalDiskMark 9.0.3's setup is D:\INST\CDM.EXE; both packages in /home/claude/dl.  Neither was started.

## Downloads - what cannot be had from here
| Program | Why |
|---|---|
| ATTO Disk Benchmark | atto.com gives the file only after a form with name and e-mail |
| AS SSD Benchmark | alex-is.de: the download page answers 404 |
| Cinebench R10 / R11.5 | maxon.net has only the 64-bit 2026 version now; the old address answers 404 |
| SiSoftware Sandra Lite | the maker's page only leads to other sites (TechSpot, Guru3D, MajorGeeks ...); not tried |
| FurMark 1.x (32-bit) | geeks3d.com: the download leads through counted pages; not finished yet |
| DiskSpd alone | only on GitHub's release pages (closed here); its 32-bit build is inside CrystalDiskMark and is tested with it |
| EasyBCD | name and e-mail address needed (neosmart.net) |

## Where each program's installer lies (for `os` and `nt`)
In the VM's image /home/claude/vm/apps/d351.raw, drive D: - D:\INST: WINRAR, PEAZIP, UISO, IVIEW, IVPLUG, WINAMP, IDM, GPUZ, DAEMON,
VLC, KLITE, AIDA64, ISO2USB, CDM (CrystalDiskMark 9.0.3), HDTUNE, HDTPRO, SPECCY (all .EXE, the originals are in D:\INST\_REX\ when
they were started once); without installer: D:\DG, D:\CDI, D:\HWI, D:\HWM, D:\HDDSCAN, D:\VICTORIA, D:\CORETEMP, D:\PRIME95, D:\CM2004,
D:\IMD.  On the host: the user's files in /mnt/user-data/uploads; WinRAR /tmp/apps/dl/winrar.exe, ISOtoUSB /tmp/apps/dl/isotousb.exe;
CrystalDiskMark, CrystalDiskInfo, HWiNFO, HWMonitor, HD Tune, HDDScan, Victoria, Core Temp, Prime95, Speccy in /home/claude/dl;
PeaZip 32-bit: the package peazip.install 11.5.0 of community.chocolatey.org holds the maker's peazip-11.5.0.WINDOWS.exe
(SHA-256 154813D1...2F73, as given there).

Common-layer work so far, by REXSHIM batch: 140 tools of later system folders, 141 numbered SHELL32 functions,
142 USER32 information functions and SHELL32's icons by number, 143 static control of Windows 95, 145 Windows 95's dialog
colours, 146 icons in their own size and with alpha, 147 network list manager, 148 characters from another font, 149 fonts
by kind, 150 pop-up menus, 151 disk control codes of 2000 / XP, disk names and numbers, 152 heights of drop-down lists,
153 names without A / W, 154 owner-drawn menus, 155 / 156 Open / Save dialogs (the Explorer ones), 157 folder tree, 158 dialog units, plain
colours and the later flags of SetWindowPos, 153 calls queued to a thread, 159 + src/cpl stand-ins for Control Panel items, 85 owner-drawn
buttons, 80 WM_STYLECHANGED; WM_PAINT with a DC (80), disabled toolbar pictures and
deleted DIB sections (17), menus of ANSI programs (88), defaults of profile strings (72), long names in ShellExecute and the
Visual C++ runtime keys (REXCORE).
