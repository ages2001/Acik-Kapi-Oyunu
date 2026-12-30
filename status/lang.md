# lang - state (newest on top; tree wt/lang, branch wk-lang, VM vm/T35 = NT 3.51)

- 30 Dec 07:45 **STOPPED on the coordinator's order. Everything is committed on wk-lang-wip, newest 841317f5.** Guest off, disk image checked. This entry replaces the one of 02:10.

  **Office 2007 Enterprise on NT 4.0 SP6a (640 x 480, 16 colours): seen**
  - Set-up to "successfully installed" twice; the second time in the merged state fe114a11 (with wk-me 7fea59bf), in one go.
  - Word, Excel, PowerPoint from the Start menu; .docx, .xlsx (formula), .pptx saved and read on the host; slide show; W1.docx opened by its name (pictures 39-44).
    That was before the merge; after it no Office program was started again.
  - Group in the menu of all users; one entry in Add/Remove Programs instead of 19 (46); no box of GrooveMonitor at the start; nothing left in TEMP/_REX/INUSE.
  - Removal "successfully uninstalled" twice (45, 47). After the first one a restart and a comparison of the disk; after the second one NOT.
  - Left behind: 208 fonts, OLE DB and FM20 DLLs, .olb, 24 files of Microsoft Help, MSVCR71.DLL, two Proof.XML, empty folders. Not judged one by one whether Windows XP would keep them too.
  **Repaired for it:** RPCRT4 per program and its thread data, strdup(NULL), CRYPT_SILENT, GetTempFileName at names of folders, painting after dialogs (aa6f0ef3, in wk-me as 8efc011a),
  programs under Run, DLLs of COM classes, folders of all users, part packages not listed, copies in INUSE.
  **Open faults**
  - After the removal NT 4.0's own Inbox stands on the desktop without name and icon: Outlook overwrites the system's class {00020D75-...}, the removal deletes the values. Idea: msi keeps a value it overwrites.
  - Excel: horizontal grid lines are not visible in 16 colours, vertical ones are. Not looked into.
  - After a FAILED package the set-up hung at "Installation Progress" (29 Dec). Cause not found.
  - The box "C:/Program" at the start of this test disk is the left-over Run entry of Java, whose files I took out of the base image. No fault of REX.
  **NOT tested:** any system but NT 4.0 SP6a with today's changes (they are in the common layer: REXCORE, REXSHIM, REXLDR, msi); Firefox 153 on 2000 after aa6f0ef3; more than 100 taken names in
  GetTempFileName in one call; REX's own RPCRT4 under load (COMSRV /L uses the system's on NT 4.0).
  **Next steps**
  1. 2000 SP4 with this build: Office set-up, Word's dialogs, removal; Firefox 153's title bar.
  2. The same on 98 (own overlay on vm/os98/w98b.qcow2, folder vm/l98/w98 is ready and empty) and XP; NT 3.51 and 3.1 once more.
  3. wk-lang-later (UTF-8 console input, 9x clean-up): prove, then hand over. 4. Other Wine modules with the NULL-safe strdup. 5. Office 2010 (user's own file), newest Office, then TASK5.md.
  **To go on:** scripts and probes are in /home/claude/out/lang/keep; copy keep/w to /tmp/lang/w and keep/mb, dr, rp, pm, pr, *.py to /tmp/lang (en.sh, ew.sh and mkmsip.py use those paths).
  zipnbd.py (Office's ISO out of the user's upload) and the FUSE export are stopped: start zipnbd.py again, then `source en.sh; ex.sh` (without "new" the present overlay is kept).
  In vm/lnt4/nt4/nt4.qcow2: NT 4.0 after the second removal, not restarted since. A full build is needed before the next deploy.
- 29 Dec 22:00 **Office 2007 Enterprise on 2000 SP4: done and merged** (6aeaa895): set-up to its end, Word, Excel, PowerPoint from their icons, .docx/.xlsx saved, removal, disk compared (pictures 35-38).
  Left behind there: 208 fonts, data access DLLs, .olb (permanent by the package), the Setup Controller folder, five Groove DLLs open in Explorer, REX's runtime files in two Office12 folders
  (repair for the last two built on wk-lang-wip, not tried). Notepad++ 8.9.9.1: install, shortcut, removal clean.
- wk-lang-later: UTF-8 console input for NT 3.51 and the Windows 9x part of the clean-up: built, unproven, not to be merged.
- 29 Dec 10:05 **Node.js 22.24.0 (own .msi) and PHP 8.6.1 done on NT 3.51** (87afbed5): set-up into a changed folder, all pages, 31-node22-setup-nt351.png; the test script (sha256, gzip, files,
  worker, child process, http + fetch, Intl), npm --version 10.9.9; removal: no file left (disk read with the guest off). PHP: 21 test lines right (sqlite, gd, intl, openssl, sodium, zip, ffi, curl, the built-in web
  server); text output read, no picture yet. Not tested: npm install from the internet (no TCP/IP), Node's native tools page's script.
  Repaired: msi (folder changed in a dialog: npm went to the OLD folder while the set-up said "successfully installed"), internet shortcuts of WiX, sockets' keep-alive, sections with PAGE_EXECUTE_x, vcruntime140.dll by name.
  Open: TCP_KEEPIDLE and the like on real TCP/IP with Winsock 1.1 are refused (error 10042): Node's fetch would fail there with UNKNOWN. Not tested.
- 29 Dec: **Go 1.27.5** (own .msi, build and run), **Rust 1.99.0** (component archives, not its .msi: 30-rust-cargo-nt351.png), **Digital**, **Logisim-evolution 4.0.0** (29; a wired circuit not completed): SEEN on NT 3.51.
- msi: fe4bb446 (a removal that was interrupted is finished by the next one).
- 29 Dec 05:55 **Free Pascal 3.2.2 on NT 3.51**: own set-up, compiler, program with thread/file/exception/window, text IDE with editor and debugger (go to cursor, step), removal: SEEN (24, 25).
  Repaired: icons with names over 40 characters stayed after an uninstall (probe PMLONG 0 wrong).
- **Internet Explorer 3 - 6**: Microsoft does not offer the set-ups any more (404), none on the material here: NOT done; the user could attach them. IE 8 for XP is still there (not tried: it replaces parts of XP).
- **Rust 1.99**: needs about 1.5 GB in the guest (measured from the package): waits for space on the host.
- REX's uninstaller repaired (CONSOLE.CPL, GECKO, HH, fonts): ad57a681. HTML Help tree right on NT 3.51 and NT 3.1 (21, 23).
- NT 3.1: vm/T31 = copy of vm/base (made when needed, e31.sh); the NT 3.1 account on T35's own disk has a password I do not know.
- 29 Dec 04:10 **Test package on a fresh NT 3.51 (vm/T35C, copy of images/ntx/nt351big.raw)**: set-up, restart, 7-Zip installed/run/removed, update over itself: SEEN (18, 19).
  Repaired: contents tree of HTML Help (21), image lists of 16 bits (probe ILGROW 36 -> 0 wrong), scroll bar on "Ready to Install", REX's uninstaller left 84 MB in GECKO\ and HH\ (repair being tested).
  Open: 7-Zip's uninstaller through REX leaves about 5 MB of REX's DLLs in C:\TEMP\7Z...
- 29 Dec 03:00 **Java on NT 3.51 done**: 21 (JRE, JDK with javac: 13), 17 (15), 11 (16), 7 (OpenJDK's GPL build, javac: 17); JCON2 20/20 on 17, 11, 7. Java 5 and 6: only behind Oracle's sign-in, not done.
- REX\CMD tools are prepared by REXLDR /SETUP; REG, TASKLIST, WHERE, RXCMD start directly (seen on NT 3.51).
- os worker's REXCORE on NT 3.51: DLGPB, UINITST, SPTHTST 0 wrong, Java window (14).
- RULE broken once by me (29 Dec 02:05): mdel on D: of the running guest; disks checked clean afterwards, told to main; e35.sh's dk() refuses it now.
- Rust: package again at /home/claude/dl/lang/rust199.msi (SHA-256 as published before); next item.
- 29 Dec 01:50 **Java 21.0.13.1 JRE (item 2) done on NT 3.51**: Swing (Metal, Windows look), AWT, network interfaces, removal through its own set-up SEEN (07-11 *.png).
  JCON2 as a whole not run again after the last repair (19/20 before; the 20th seen in a small test of its own). Drive lists of .msi pages: built, not seen.
  Haze round translucent pictures: mixing in 16x16 blocks takes in a strip of the gradient behind (host test with fewpic.h); no fault of colours, left.
  Host disk at 1.5 GB: Rust (package is on D: of T35, UP\RUST199.MSI, host copy deleted, SHA-256 the same) waits for space; asked main about rex.iso.
  Java 5, 6: only behind Oracle's sign-in, not done. Next: JDK (javac), 17, 11, 7.
- 29 Dec 00:25 **Java 21.0.13.1 (Liberica JRE, last 32-bit line), item 2**: its own .msi runs to "Completed" on NT 3.51, all pages looked at
  (04-java21-setup-nt351.png, 05-...-features..., 06-...-done...). `java -version` SEEN. JCON1 SEEN ok up to the child process; JCON2, JCON3, Swing next.
  Repaired on the way: pictures with long headers, STM_SETIMAGE, white/grey blocks behind texts, texts and size of the features, script actions (VBScript), a silent end when the disk is full.
  Not seen yet: the property the package's script sets (msi.dll repaired after that run) - needs one more run of the set-up.
- 28 Dec 23:50 Wine 11's MSVCRT on NT 3.51: CRTTST runs to its end (71 lines, UTF-8/UTF-16 right); normally programs get this system's own 6.10.
- A fault of mine (GetModuleHandle(NULL) in REXSHIM) was in wk-me from 23:2x; repaired in wk-lang, told to main at 23:40.
- 28 Dec 21:55 **Python 3.15.3 (item 1)**: set-up closed without a crash (Cancel, exit code 0x642): repaired one seen.
  IDLE SEEN on NT 3.51 without TCP/IP: shell, editor, call tips, F5 (runs, with threads), Save/Open dialog, debugger (breakpoint, Go, Over, variables)
  (01-idle-nt351-open.png, 02-idle-nt351-debugger.png). Module Docs: its server runs; "Manuals" is an .html: Program Manager says "cannot open", no browser on this system (right).
  asyncio (both loops), http.server + urllib, multiprocessing.Pool, subprocess, pip list, pip install of a local wheel: SEEN right.
  pip from the internet: not tested (no TCP/IP in this VM). Uninstall from the set-up: running now.
- Sockets without TCP/IP: shimapi510.c. WS2TEST 62/62, V6TEST 34/34, AFDTEST 26/27 (the 27th hidden on purpose) on NT 3.51. Not yet run on NT 3.1.
- 28 Dec 22:18 TCP/IP for this VM: `apps` has it ready (/tmp/apps/sp5/flp, NET.REG with the NEW reg.exe of wk-apps, /tmp/apps/cr/net35.env, log35.py): for pip over the internet, later.
- 28 Dec 22:18 **Java 21.0.13.1 (Liberica JRE, item 2)**: own set-up D:\UP\JRE21.MSI (J1.BAT) comes up on NT 3.51; repairing its pages: pictures (long bitmap headers, OleLoadPicture), white/grey blocks behind texts.
- 28 Dec 22:00 Python set-up run again from nothing to its end: pip is installed by it too (missing before: lost standard handles), Enter works on Close, no crash (03-python-setup-nt351.png); uninstall "was successful".
