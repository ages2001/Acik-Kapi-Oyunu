# Changelog

All notable changes to RetroExtender are recorded here.
Format loosely follows Keep a Changelog; versions follow SemVer.

## [1.0-prerelease2] - 2026-12-30

Everything since 1.0-prerelease1. The project now belongs to the Retro Driver
Consortium; its initial development was done by ages2001.

In short:

- 64-bit (x64) programs run on 32-bit Windows, on 2000 for example Firefox 162.
- Google Chrome 159 installs itself and shows pages on Windows NT 3.1 and 3.51.
- Firefox 115 ESR shows pages and Settings on 2000 and XP; Office 2007 on 2000 SP4.
- Store programs of Windows 11 (Notepad, Calculator, Clock) on Windows NT 3.1.
- OpenGL 4.5 and today's Internet connections (TLS 1.3) on systems without them.
- Setup and the uninstaller have pages, drivers of programs run after a question.
- Many reports of the first testers are repaired. What is still wrong: STATUS.TXT.

### Fixed

- **The picture of a closed dialog stayed on the window behind it** (Office 2007 on NT 4.0; in the prerelease2 of 30 December, 01:50):
  hiding the system's title bar threw away what was waiting to be painted.
- **Firefox 153.10 (e3k's 32-bit build) on Windows 2000 SP4** starts with its own MOZGLUE.DLL: a program that reads Windows' version from
  the process block is told the same version as by GetVersion.
- **64-bit Firefox 164** shows pages on 2000 SP4 and XP with its sandbox on, and on NT 3.1 with it off.
- **Chrome's "About" page** looks for updates (0x800401F0 before).
- **Firefox 10 on NT 3.51** shows its pictures: NT 3.5x does blits later than the call returns; they are finished at once now.
- **Program Manager of NT 3.51** ended while a set-up made its icons (Internet Download Manager): RetroExtender no longer asks it for the
  whole group with every icon.
- **Free Download Manager 3.9.7** starts on NT 3.51; lists drawn by the program itself have no boxes behind the selected line.
- **e3k's Firefox 164 (32-bit)** opens its window on 2000 SP4; it is not usable yet.
- **A full drive**: REXSETUP checks the room before a package is installed, says so when it runs out, and takes away what was half done.
- **A DLL taken away beside a program** (by a cleaner or a virus scanner) is put back at the next start.
- **Jobs and tokens**: "end with the last handle" works on Windows 2000, NT 3.1 and 98; limits that nobody would keep to are refused; the
  SID of the logon session is answered before Vista. "One process at most" is kept to at any moment, for x64 programs too.
- NT 3.1: type libraries can be written (CreateTypeLib); programs register themselves per user completely.
- Texts of check boxes and radio buttons in other scripts than the system's (Russian on an English NT).
- **For fun: the Explorer of Windows 2000 on NT 3.1**, as a folder window and as the shell with taskbar and Start menu (your own files,
  see MANUAL.md). At its first start it registers itself.
- REX_CALLS=MODULE,MODULE with REX_TRACE writes down the functions a module calls, for programs that end without a word.
- **Google's newest Chrome set-up on NT 3.51** said "your version of Windows is not supported" when an older Windows was set for all
  programs: a program that asks for a newer one in its own file is told of that one.
- **A full drive**: a program was prepared although RetroExtender's DLLs did not fit beside it ("REXSHIM.DLL could not be found"), or
  was started unprepared ("not a valid Windows NT application"). Everything is taken back now, and a message names the drive, the room
  needed and the room there is.
- The proxy a program sets on its own request is used (WinHTTP), and cookies stay with the site they came from behind a proxy.
- **Chrome 0.2 crashed on NT 3.51** while it took over saved passwords from Internet Explorer: the system has no protected storage
  (PSTOREC.DLL), which Chrome does not check. It gets an answer now; the import ends and the browser opens.
- **Firefox 10 ESR and other programs that need SSE** showed only their crash reporter on NT 3.x and 4.0: RetroExtender says why and
  offers to install and start WINSIMD at once.
- **Windows 98: programs started from their icons after an update of RetroExtender** ended with "illegal operation" from then on, until
  their folder was renamed or they were started through RetroExtender (Firefox 13). They get the new runtime at the next start now.
- **An update of RetroExtender on NT 3.1** could leave its RPCRT4 unprepared: no 64-bit program started any more. A foreign
  IMAGEHLP.DLL in SYSTEM32 did the same.
- **Classes of one user (HKEY_CURRENT_USER\Software\Classes)** as on Windows 2000, on every system before it: programs that register
  themselves without being administrator (2GIS), CoCreateInstance, type libraries, RegOverridePredefKey.
- System DLLs that are used as a copy look for their own files in the system's folder (ODBC in set-ups).
- COM calls between processes were lost when the server was busy or just starting (Chrome on NT 3.1).
- Windows that draw their own title bar had the system's drawn over it before Windows Vista.
- Clock of Windows 11 on NT 3.1: the timers' buttons take the mouse, and a timer runs to its end.
- **Firefox 115: "Your tab just crashed", no pages, no Settings.** Firefox gives each new process ten seconds to open the pipe to the
  main one; on a slow machine it needed longer, because it loads its large library first. The main process gives it the pipe now.
- **Windows stood still for seconds or minutes on NT 3.1** in programs with many threads (Chrome): RetroExtender compared names of
  modules with a function that takes memory from the common heap, at every message.
- **Office 2007 on Windows 2000 SP4**: set-up, start and removal; several faults of the installer engine.
- **Names of NTDLL** that programs for Windows 7 import directly (65, NtSetEventBoostPriority for example: Firefox 153).
- **Disk tools on NT 3.1**: opening a volume only to ask something emptied its cache each time and could stop the disk for ever.
- Uninstalling, and updating on a drive with too little room, on Windows NT 3.1 (Setup says so before the first file).
- **A question before an old NTFS volume (1.x) is written** by a tool that locks it: some lose all files and report success.
- **Direct2D**: 57 effects, command lists, image brushes, targets on DXGI surfaces; pictures a Store program draws itself
  (SurfaceImageSource).
- Kinds of characters (GetStringTypeW) by Unicode's own table before Windows Vista; Windows NT 3.1 knows only 4700 of them.
- Clock of Windows 11 on NT 3.1: digits, stopwatch, World clock.
- With REX_TRACE set, the start of each DLL is written down, also when it hangs.
- **Notepad of Windows 11**: the question whether to save had no "Save" button and a grey "Don't save"; it stands over the whole
  window now, with the page behind it.
- **NT 3.51 on NTFS: "The file or directory \REXAPPS\REX is corrupt and unreadable"** during
  Setup, and the same for folders of programs. A file moved from another folder over one whose
  name differs in the case of its letters breaks the NTFS driver of NT 3.51, which then marks
  the drive for a check. RetroExtender keeps the spelling on the disk now, for itself and for
  the programs it runs (MoveFileEx).
- **NT 3.1: STOP 0x0000007F (0xD) at the start** on processors with AVX. The driver loader of
  NT 3.1 does not clear uninitialised data; WINSIMD 1.4 does not rely on it.
- **Help files of today (.chm)** open on systems without HTML Help: HH.EXE, HHCTRL.OCX and ITSS.DLL (from Wine), with the program's
  own "Help" and by a double click on the file. A system that has HTML Help keeps its own.
- **Pale Moon on Windows 95 and 98**: texts on transparent grounds were missing (the middle of the About box, parts of pages) and
  coloured dots stood round the close button of a tab. Windows 98 refuses a matrix or rectangle that lies in read-only memory
  (GetGlyphOutline, DrawEdge, DrawFrameControl, DrawText).
- **COM between two programs on NT 3.5x** did not work with RetroExtender's OLE32 (error 80040155): services such as Chrome's
  updater, and set-ups that start one.
- Windows Installer: "Remove" in a package's own maintenance page said "Completed" and removed nothing.
- **NT 3.1: STOP 0x1E or 0x0A caused by REXK.SYS.** It wrote 28 entries into the driver object's table of functions, which has 22 there,
  and so six addresses into the kernel's memory behind it. Whether, when and where Windows stopped depended on what lay there; it looked
  like the fault of another driver, WINVBE for example. Found by ages2001. The size the system gives is used now.
- **FATWIN (NT 3.1): a changed floppy disk is noticed.** Setup renews an older FATWIN.
- **Store programs**: title bars inside a program's own window ("glass": Notepad of Windows 11), the DLLs of a package's frameworks for
  programs in a folder of it, descriptions of properties (PSGetPropertyDescription..., "Save as" of Notepad opens).
- Store programs: light and dark theme, links and letters of several kinds inside a text, radio buttons, shades of the accent colour;
  Calculator of Windows 11 (11.2607) and Notepad of Windows 11 on NT 3.1.
- Office 2007's set-up on plain Windows 2000 SP4: MSXML got no CreateUri ("a required file is either corrupted or not available").
- **.NET 5 and later on NT 3.1**: DLLs with their import table on a read-only page load (.NET 11 "Failed to initialize assembly").
- **Uninstalling RetroExtender** (NT 3.x): its drivers REXK.SYS and WINSIMD.SYS go as well, and on NT 3.1 it asks whether the FAT
  driver of Windows comes back in the place of FATWIN. A new installation right after it, without a restart, stays complete.
- NT 3.1: programs that were installed before FATWIN are found under their long names after it too.
- COM between two programs on Windows 95 and 98.
- **The menus of the right mouse button on NT 3.x**: NT 3.1 does not know WM_CONTEXTMENU (3.51 sends it for the mouse only), and programs that wait for it showed
  no menu at all. Windows, dialogs, controls and MDI windows get it now (Shift+F10 too), edit fields have their menu (Undo, Cut,
  Copy, Paste, Delete, Select All), the title bar its system menu.
- **Pop-up menus on NT 3.1** follow the pointer without a button held down, open their submenus by themselves and take arrows,
  letters, Enter and Escape as on later systems.
- GetDIBits of a bitmap of few colours into 8 bits gives 0 for black and 255 for white on NT 3.1 (black squares for icons in Total
  Commander).
- Menu bars made of a toolbar (WTL) were seven pixels high on NT 3.1 and lay under the rest of the window (Q-Dir).
- DefSubclassProc taken by its name went round in a circle until the stack was full (programs with Visual C++'s "isolation aware"
  headers: Explorer++).
- The icon number of SHGetFileInfo belongs to all system image lists (16, 32, 48 and 256 points), comes with SHGFI_ICON too, and a
  file type is in the lists once. SHGetImageList, Shell_GetImageLists, SHFreeNameMappings.
- Menus on NT 3.x keep the data of items that share an identifier, and of separators; an owner-drawn menu opens above its button.
- GDI+: path gradients with focus, blend, preset colours, gamma and transform; these settings were accepted and left out.
- PROGRAM.EXE.local (PROGRAM.LOC where names are 8.3): the DLLs in the program's folder come before the system's, as in Windows 2000.
- Standard toolbar pictures are Microsoft's where the machine has a COMCTL32.DLL of Microsoft's with them, or one is put into
  RetroExtender's folder ORIG (see the manual); Wine's otherwise.
- MSVCRT.DLL for systems without one is Wine 11's now, no longer ReactOS's: text files in UTF-8 and UTF-16 were written and read
  wrongly, %g gave 1.00000e+005 for 100000, and numbers lost their last digits (compared question by question, probe CRTTST).
- GDI+: a font taken from a window that is no TrueType font is replaced by one of the same size (SumatraPDF's tabs had no names), and
  thin lines in "source copy" no longer blacken the points beside them. SumatraPDF 3.6.1 shows PDF files on NT 3.1.
- NT 3.1: several large transfers past the cache at once on a completion port (DiskSpd, CrystalDiskMark's first line) failed with error
  1784; they go on in pieces. CrystalDiskMark 9.0.3: its buttons, lists with frame and arrow, all four measurements.
- WINSIMD 1.4: an SSE exception in a program can no longer stop NT 3.1 (found by reading its
  code; not reproduced).
- **Programs did nothing after Setup until Windows was restarted** (0xC000001D): WINSIMD is
  started at once, by Setup and by each start of a program. If that fails, a message says so.
- **NT 3.51: Firefox 115 ended at its start** (0xC06D007E): RtlCaptureStackBackTrace without a
  place for the hash.
- **NT 3.5 and 3.51: 80 functions of the system's DLLs that exist in name only** (USER32, GDI32, KERNEL32, ADVAPI32, IMM32,
  WINMM, SETUPAPI: EnumFontFamiliesEx, FindWindowEx, DrawTextEx, DrawState, TrackPopupMenuEx, ShowWindowAsync, midiStreamOut ...)
  were left to the system, which only answers "not implemented". They are RetroExtender's own now. Programs found no fonts, for example.
- **NT 3.5 and 3.51: programs could not create COM objects with CLSCTX_ALL**, the usual way of today (0x80070057).
- NT 3.5 to 4.0, 95, 98, ME: compound files with sectors of 4096 bytes - many .MSI packages - are opened (RXSTG.DLL, from Wine's
  OLE32). Java 8u513's own set-up installs on NT 3.51.
- Windows Installer: a package that is being installed can be read by its helper programs.
- After an update of RetroExtender, two DLLs that import each other were prepared twice, and one of them was lost.
- The package lacked the type libraries (STDOLE2.TLB, STDOLE32.TLB): calls between programs that need them failed (80029C4A).
- An update of RetroExtender renews the COM servers prepared before; the prepared copy of a system DLL that was removed goes too.
- **NT 3.5 and 3.51: COM objects made in a second thread** (RPC_E_CANTCALLOUT_ININPUTSYNCCALL): made in the thread that asks.
- Systems without Internet Explorer: programs' own HTML pages may use scripts and objects (rules of the security zones).
- NT 3.51: the threads of programs written in Rust (Firefox 115 and later) ended the program (0x80000003).
- **Error 193 for a program that was just copied or prepared**, until Windows was restarted (NT 3.1 with FATNT or FATWIN):
  files are read back past the cache before they are started, and a refused one is replaced by a fresh copy.
- **NT 3.51: STOP c0000034 after a set-up** (VMware 1.0): it had put Windows NT 4.0's CDAUDIO.SYS over the system's own, and
  that one needs a driver NT 3.51 does not have. Windows' own drivers are kept (DRIVERS\_REX\*.WIN) and come back in such a
  case; a new driver waits in DRIVERS\_REX until what it needs is there.
- **NT 3.51: a set-up stopped at "Copying help files", 100 %** (HHCTRL.OCX 4.73, VMware 1.0): a class that is not registered is
  no longer asked of the COM service.
- **NT 3.x: buttons of wizards and other controls were missing** (Back and Next), and Java's windows were never shown: what a
  program - the common controls themselves - keeps with a window under a name is found under the name's global atom.
- NT 3.51: the current display mode (EnumDisplaySettings).
- InstallShield programs of the time before 2001 are told the truth about Windows (Windows NT 4.0 on NT 3.x), not Windows 7.
- InstallShield 5 set-ups with a 16-bit SETUP.EXE start on NT 3.1 and 3.5, and 16-bit programs whose name is quoted on NT 3.1.
- NT 3.1: programs ended with 0xC0000005 in NTDLL when an import of theirs leads to another DLL.
- Windows 2000, XP: programs that start others as a user without a token (Windows Installer 5 waited for ever).
- NT 3.x: new windows show their own colour and not what was on the screen before.
- NT 4.0 to XP: a program that reads its own files or a folder gets them as they were before RetroExtender prepared them.
- Java 8's set-up has no more errors on NT 3.51 (seen: installed to the end, Java Control Panel, Swing windows).
- Windows 95, 98: Firefox 4 and later had no text (SetGraphicsMode), and other faults of Firefox 13.
- Setup says what is missing when REXSETUP.EXE was copied alone, and finds the SETUP folder from bin\x86.
- REXLDR says "not enough free space" instead of "write failed".
- Program Manager showed the MS-DOS icon for "RetroExtender Compatibility" on displays with
  many colours.

- **NT 3.51: set-ups made with Inno Setup 6.7 crashed, or came up without texts and buttons** (FurMark 1.39.4): the system
  answered "with masks" for every picture of 16 and 32 bits (Delphi drew the same place for ever), its edit field cannot be
  told "the whole field" (EM_SETRECT), its NTDLL has no 64-bit shifts, and its older RichEdit was taken for the newer one.
- NT 3.x: push buttons with a text of several lines (BS_MULTILINE).
- NT 3.5 to 4.0 on 16 colours: photographs a program loads are mixed from the colours there are.
- NT 4.0: the list of displays (EnumDisplayDevices) and folder links. Java 8u513's own set-up, Swing and the Java Control Panel.
- Windows 95, 98, ME: MoveFileEx, by name and without losing the target when the move fails.
- NT 3.1: programs larger than 256 MB; InstallShield 6's uninstaller; links in programs open with the registered browser.
- A drive that is too full to prepare a program is named in a message.

- **Windows NT 3.51: Python 3.15.3's own set-up** (a WiX 5/6 bundle), and behind it, for every program:
  - NT 3.x: text can be changed to capital or small letters in its own place (LCMapString; Burn compares the names of its
    dependencies with it: 0x80070057).
  - Before Windows 2000: SetNamedSecurityInfo gives a file, folder or registry key what its parent hands down
    (UNPROTECTED_DACL_SECURITY_INFORMATION: 0x80070538).
  - Buttons of Windows Vista (command links with a note, split buttons) and links in texts (SysLink) where the system has none.
  - The version of a C runtime that RetroExtender supplies is told to programs that ask for it by name: the set-up no longer
    fetches another one from the internet.
  - Lists of files and folders under edit fields (SHAutoComplete) where the system has none.
  - Classes registered for the user alone are found when a program opens them below HKEY_CLASSES_ROOT.
  - A runtime DLL that a running program holds is no longer deleted when another program is prepared.
  - WiX bundles made for Windows 10 are told that system.
- NT 3.1: a program that uses common controls 6 showed nothing at its very first start (7-Zip's set-up): COMCTL32 of NT 3.1 can be
  loaded only once in a process, and the second question for it was answered with "not there".
- **Windows NT 4.0: "requires a processor with SSE2 support"** (a tester's report, Firefox 115's set-up, with WINSIMD running): the system's own
  IsProcessorFeaturePresent does not know SSE2 and says no on every processor. What a system denies is looked up in the processor
  now, together with the question whether its registers are kept (WINSIMD or the system); SSE3 to AVX2 on 98 to XP as well.
- Before Windows 2000: a program that catches its exceptions without the processor's SSE state being switched on is no longer ended.
- Windows 95, 98, ME: a listening pipe no longer holds up the thread (NtFsControlFile with an
  event). COM's calls between threads and processes never became ready on Windows 95; Firefox 13
  stood still at its start.
- Windows 95, 98, NT 4.0: SHGetSpecialFolderLocation knows the folders of later systems
  (Application Data on Windows 95; Firefox said that its profile is missing).
- Windows 95: masks made from pictures of many colours (toolbars of Notepad++, icons of programs
  with common controls 6) are right; 32-bit bitmaps on a display of 16 colours.
- **GoldWave 5.70** installs and runs on NT 3.1, NT 4.0 and 2000 (a tester's report: its installer ended with 0xC0000005).
  Behind it were faults that other programs can meet as well:
  - Windows NT: programs whose import table has no data directory of its own (Borland's linker) failed to initialize.
  - Windows NT 3.1: an event made with TRUE as -1 was not set, a mutex not owned (Delphi and C++Builder programs stood still).
  - Windows NT 3.x: multimedia timers that set an event ended the program.
  - Windows NT 4.0, 95, 98: the Open and Save dialogs did not come for programs that take themselves for running on Windows 2000
    or later.
  - Window classes with a shadow (CS_DROPSHADOW) are registered before Windows XP.
  - DirectSound's GetDeviceID and DirectSoundFullDuplexCreate.
  - Shortcuts whose path stands in quotation marks: Program Manager's group stayed empty.
  - On displays of 16 colours, programs made with C++Builder from 2006 on are shown a true-colour one, and pictures of 32 bits are no
    longer black on Windows NT 3.5 to XP either.
- Windows before 2000: drop shadows that a program draws around its windows itself (JUCE: Pianoteq and others) left black strips,
  dark corners and pieces of the old background. Those systems have no blending of windows: such pure shadows are left away there now.
- **Internet functions**: programs of today get WININET, WINHTTP, CRYPT32 and SChannel from REXNET.DLL (TLS 1.2 and 1.3, today's
  certificates) on 98, NT 4.0, 2000 and XP too, as one group; programs of the system's own time keep the system's. `Network=` in a
  profile and "Internet and TLS functions" on the Compatibility page decide it by hand (docs/NETWORK.md).
- **Certificates before Windows Vista**: what the old CRYPT32 cannot check (elliptic curves, roots of today) is checked a second time.
- **Steam's client on XP** connects, loads and installs its update and starts (its login page is not there yet). Behind it, for every program:
  - Flags of Windows 7 that XP refuses: sockets that are not inherited, faster folder searches.
  - A program that checks its own files sees them as they were before RetroExtender prepared them (NT 4.0, 2000, XP).
  - Access lists with an integrity level (2000, XP); completion ports without the ways of Windows Vista.
  - 64-bit programs beside a 32-bit one are left alone.
  - Two programs with similar names (GLDRIV~1, GLDRIV~2) could get each other's original.
- Setup that was cut off and repeated: programs that were started in between are prepared again.
- Java 8 (8u513): Oracle's installer runs to the end on Windows 2000, Java's windows work, and Add/Remove Programs removes it again.
- Programs of today get RetroExtender's Windows Installer (5.0) where the system's is older than 3.0; what it installed can be removed in the Control Panel of Windows 2000 / XP.
- Programs of today get RetroExtender's web browser control where the system's Internet Explorer is older than 6 (needs SSE2 and the Gecko folder).
- Windows Installer: cabinets inside a package work with the CABINET.DLL of Windows; a full disk is an error message, not a crash.
- Programs with Chromium built in (CEF: Steam and others) get the same treatment as Chrome; named pipes with an empty audit list; no question to CRYPT32 before it has started.
- Windows NT 4.0: Oracle's Java 8 set-up, Java's windows and the Java Control Panel; junctions; the list of screens (EnumDisplayDevices) works there.
- Windows 95 / 98 / ME: programs whose DLLs catch exceptions the old way (Pale Moon: "exception 406D1388H in module MOZJS.DLL") no longer end at the first one.
- Windows 95 / 98 / ME: stat() of the Universal C Runtime works for files; web pages in windows repaint what another window had covered; the list of processes no longer ends in a stack fault.
- Windows Installer: removal and installation in one go; helper programs no longer copy the whole package first.
- REXLDR says which program could not be started and why, with Windows' own words and the error number.
- OpenGL on Windows NT 3.5 and 3.51: the pixel format functions of GDI32 (ChoosePixelFormat, SetPixelFormat, SwapBuffers ...) went to the system's own while the program had RetroExtender's OPENGL32.DLL, and no context could be made. They go to the same DLL now (Falcon 1.4.5: OpenGL 3.3 on NT 3.51).
- A program on a disk that two Windows versions share: runtime DLLs the other system needed are taken away when the program is prepared for this one ("CoInitializeEx could not be located in ole32.dll" on NT 3.51 after NT 3.1).
- SHADOW copies follow the product's file, also while the earlier copy runs; the DLLs beside them too.
- CreateProcess on NT 3.1 keeps a first argument that is no program (InstallShield 6 uninstaller).
- REXLDR fetches messages while it waits (DDE broadcasts hung on NT 4.0); 16-bit programs are not prepared; files held for deletion get a prepared copy.
- OLEAUT32: arrays made by NT 4.0's own OLEAUT32 are freed right (CPU-Z's first start).
- GetMenuItemInfo without a buffer on NT 4.0; FORMAT /Y on NT 4.0; batch files in a prepared CMD.EXE; drivers from the system's own INF installation made ready.
- Edit fields too low for a line (NT 3.x); long names through CRTDLL.DLL (NT 3.1).
- REXK loads with the first load order group (NT 3.1: no \\.\RexK when UsbHid brought it in first).
- Google Chrome's own set-up (ChromeStandaloneSetup.exe, offline, 159) on Windows NT 3.1: the updater, its services
  and setup.exe run. For it, and for every other program:
  - Files: a file marked for deletion can still be used by whoever has it open; unbuffered transfers of 16 MB and more;
    files opened for appending only are written at their end.
  - COM: classes in services with long names and start parameters; administrators may talk to them; strings (LPWSTR,
    LPSTR) in interfaces that only a type library describes; classes registered by the file's name alone in programs
    that call SetDefaultDllDirectories.
  - A program that needs a newer Windows than the program that starts it is told of the newer one.
  - More memory than the computer has set aside: REXCORE adds a paging file while Windows runs (\REXPAGE1.SYS, removed at
    the next start; REX_PAGEFILE=0 turns it off). Chrome's installer needs one block of 512 MB.
  - DLLs in a program's private side-by-side assemblies (chrome_elf.dll in the folder of Chrome's version).
  - Program Manager icons: no more waiting for good when another window of the computer does not answer.
  - Services that do their work at start-up and end are no longer reported by NT 3.x as failed.
  - A deadlock between the random number generator and starting threads.
  - Google Chrome's offline set-up (ChromeStandaloneSetup.exe) runs to "Installation complete" on Windows NT 3.1, with
    Chrome's icon in Program Manager.
  - A second start of Chrome, or a link opened by another program, reaches the Chrome that is running: FindWindowEx finds
    message-only windows on Windows NT 3.1 to 4.0, 95, 98 and ME.
  - Signs and scripts that a font does not have (arrows, check marks, Cyrillic, Hebrew, Arabic, Chinese, Japanese, Korean)
    are taken from another installed font by DirectWrite programs instead of being shown as empty boxes.
  - New windows show their own colour at once, not the windows behind them (NT 3.x).
  - Round buttons and layered windows: no black corners, no remains at the edges (NT 3.x).
  - Shared mutexes and memory between programs with explicit rights; IsOS answers for the Windows a program is told of
    (Chrome no longer says that the computer is managed by an organization); texts of Winsock errors.
  - Threads that hold a lock are no longer starved by busy ones of higher priority; SwitchToThread gives way to threads of
    lower priority too (NT 3.x).
  - Faster: system DLLs that are not there are looked for once, not at every call; the refresh rate is kept.
  - Batch files and their tools: CMD, FINDSTR, REG, TASKLIST, TASKKILL, TIMEOUT and WHERE of today (REX's own, from Wine) run
    the command files of modern programs on NT 3.1 and 3.51.
  - Uninstalling: a folder goes although a program in it still runs or RetroExtender keeps files there, also when a program
    removes it by its handle (NT 3.x).
  - Dialogs, round buttons, progress bars and transparent texts of the later common controls keep the right background (NT 3.x).
  - Network: the automatic proxy setting takes the one of Internet Explorer 3 and 4; answers with very long header lines are read.
  - Programs of more than 256 MB start (NT 3.1 refuses them): large resources stay in the original file.
  - Links in programs open in the installed browser on Windows NT 3.1 (web and mail addresses); programs that name the class
    of what they open are followed.
  - Folders asked for by today's names: Saved Games, Common Files, the user's program files, public pictures, music and videos,
    Quick Launch; Public Downloads was a wrong folder.
- On Windows NT 3.x and 4.0 without WINSIMD, on a processor with SSE, the first exception ended a program, also one that is handled (seen on
  NT 3.51, exit code 80h). The test for the XMM registers caught the exception it was handing on, again and again.
- NT 3.1: a driver file is on the disk before Windows makes its image.
- Seven Uniscribe functions left the caller's stack damaged where Windows has none of them (32-bit programs too).
- **VLC 3** ended on NT 3.1: WaitOnAddress was offered in KERNEL32, where no Windows has it.
- **Visual Basic 6 programs** ("Out of memory") on NT 3.1: texts are compared in languages and with flags the system refuses.
- Dots, dashes and quotation marks on buttons, labels and menus were bars on NT 3.x, 4.0, 95 and 98.
- NT 3.x: list and combo boxes show texts in any script (Russian, Korean, Chinese ...).
- Setup without pages (/Q, /S) takes the drive with room, and ends before the first file when there is none.
- GetSystemMetricsForDpi on NT 3.1 gave the system's 800000h for SM_CYEDGE and others: it asks REXSHIM's GetSystemMetrics.
- REXUNINS removes RetroExtender's own folders RT, RUND and ROSRT\_REX.

### Added

- **The Explorer of Windows XP** on Windows NT 3.1 (first version; Microsoft's own files, not part of RetroExtender): folder windows, and as
  the shell with desktop, Start button and Start menu. Faults: STATUS.TXT.
- **Visual styles** before Windows XP: where the user has a style file (`*.MSSTYLES`, for example Luna of Windows XP), programs that ask
  for the common controls 6 are drawn in it (Wine's UXTHEME.DLL, LGPL). It is the program's alone: the system's colours stay as they are.
- **Set-ups that bring an x64 program** are told of a 64-bit Windows after a question (profile key X64; `REXCFG setup.exe /X64=yes|no|ask`). Seen
  with the set-up of e3k's Firefox 164 x64 on 2000 SP4.
- **Programs that cannot update themselves** (Chrome 0.2) say so once, with where to get a newer one.
- **Direct2D 1.1**: devices and device contexts that draw into Direct3D 11 textures, geometries combined, outlined, widened and cut into
  triangles; Win2D (Microsoft.Graphics.Canvas) loads. Not there: effects, command lists, printing.
- **Store programs**: SVG pictures, visual states that hold their values above bindings, dialogs of XAML islands; only what has changed
  is laid out again. Clock of Windows 11 opens (its digits are still missing).
- **RXSHVIEW.DLL**: the view of a folder (IShellView, IFolderView2), the menus of files and folders with their Properties page, the
  data object, and the controls ExplorerBrowser and NamespaceTreeControl for systems that lack them (from Wine 11, LGPL), over the
  folders of the system or of RetroExtender. File managers that use the shell's own views show their lists (Q-Dir).
- **OpenGL 4.5** (Mesa 24.3.3, llvmpipe) on every system before Vista whose display driver has none of its own, for programs
  that ask for an old version, too, when the processor has SSE2. docs/RUNTIME-PACKS.md. For x64 programs as well.
- **Drivers of x64 programs** run in a host of their own on 32-bit Windows (HWMonitor x64 with its driver, Windows XP);
  docs/REX64.md says what cannot work that way.
- REX64: `REX64.EXE /L program` lists the functions an x64 program needs and which are missing. The idea, the lists of functions and
  several tests come from a contributor's REX64-M3 package; its driver was not taken.
- x64 programs: DirectX up to 9 (Direct3D 7 to 9, DirectDraw, DirectSound, DirectInput) as x64 code. Seen: VLC 3.0.24 x64 plays a
  film through Direct3D 9 on NT 3.1, 2000 and XP; no sound was heard, the test machines have no sound card.
- **x64 programs on 32-bit Windows (REX64)**: directly on the processor when it has x64, by an interpreter when it has not. No HAL
  or kernel is changed. docs/REX64.md says what was seen on which system, HAL and number of processors, and what is missing.
  On Windows 98 the interpreter; a trial driver there (REX64.VXD) with REX64_VXD=1. Seen on Windows 2000 SP4: Firefox 162 x64
  with its sandbox on, pages over HTTPS, Settings; it needs about 640 MB of memory.
- **Sandboxes of x64 programs**: job limits (also those for windows and the clipboard), restricted tokens, integrity levels, desktops
  and process mitigations, as far as the system or REX64 can enforce them; the rest is refused and said (docs/REX64.md, with its
  limits). The sandbox of 32-bit Firefox and Chrome is still switched off.
- NTFS2FAT.EXE (bin\x86, TEST): NTFS to FAT with a verified copy on another disk first, also for volumes made by Windows NT 3.1. Not
  part of Setup; use it on test disks only until its tests are finished.
- **RetroExtender's Windows Installer on Windows 2000 and XP** for packages newer than the system's own can open.
- **A command interpreter for scripts of today** on NT 3.x, 95, 98 and ME, with WHERE, FINDSTR, TASKLIST, TASKKILL, REG and
  TIMEOUT (from Wine).
- **REXNET.DLL**: today's Internet functions (TLS 1.2 and 1.3) for programs that need them; Compatibility says who gets which.
- Drivers on Windows NT 3.1 (REXK.SYS): PCI cards, Plug and Play and power requests, a SCSI port for USB disks. Drivers on NT 3.x:
  NdisFreePacket and NdisFreePacketPool.
- The values of the processor in the registry that a system does not write (~MHz, ProcessorNameString, VendorIdentifier).
- A description for VMware 1.0.
- **HTML pages in programs** (the browser control of Internet Explorer: set-ups, help, Delphi's TWebBrowser) on systems without
  Internet Explorer: Wine 11's MSHTML, JScript and VBScript with Wine Gecko 2.47.4.
- **Setup and the uninstaller have pages**: welcome, licence, folder (with free space), summary, progress, end. /Q installs
  without questions, /S without any window.
- **Junctions on Windows NT 3.x** (FSCTL_SET_REPARSE_POINT): kept in the registry, followed by every program that runs with
  RetroExtender. Java 8's graphical set-up needs them.
- **Windows NT 3.1 on FAT drives: Setup offers FATWIN 1.4** (long file names) when neither FATNT nor FATWIN is there.
- Version information in every file; releases can be signed (tools/signrel.sh).
- tools/drvscan.py and catalog/KERNEXP.TXT: which functions of the kernel a driver needs and a system lacks.
- Icons that RetroExtender makes in Program Manager show the program's own picture.

### Removed

- The optional packs one-core-api, Windows 2000 Extended Kernel, KernelEx and .NET 4.8 for
  Windows 98 (which is built on KernelEx), with every mention of them as something to use. They
  were only entries for downloads: no code or file of theirs has been part of RetroExtender.

### Changed

- Company, copyright and publisher in the files, Setup and Add/Remove Programs: Retro Driver
  Consortium.
- README written anew.

## [1.0-prerelease1] - 2026-12-24

IrfanView 4.76 and UltraISO 9.7 run on Windows NT 3.1; the Windows 95 text,
list view and system-parameter behaviour the common controls expect; the
Windows 95 loader's rules for patched images. **by ages2001**

### Added

- Direct3D's helper DLLs for programs that bring none ("install DirectX"): D3DX9_24.DLL to
  D3DX9_43.DLL, D3DCOMPILER_33.DLL to D3DCOMPILER_47.DLL and D3DXOF.DLL (from Wine 11 and
  VKD3D). Not used by a tested game to the end yet.
- Windows NT 3.1: VerInstallFile, VerFindFile, LZOpenFile, RegLoadKey and RegSaveKey take long
  file names.

- ImageList_ReadEx, ImageList_WriteEx and HIMAGELIST_QueryInterface (batch 347). HxD said
  "Failed to write ImageList data to stream." several times at its start.
- RexUI, a free font with the widths of Segoe UI (made from Microsoft's Selawik, SIL Open Font
  License): programs that ask for Segoe UI, Segoe UI Light / Semibold / Semilight get it from 14
  pixels on; own SEG*.TTF files go before it when they lie in REXFONTS.
- **UWP / XAML:** texts are drawn in Segoe UI when it is installed (or its files are in
  `REXFONTS\`), else in RexUI, with Segoe UI's widths, line heights and weights. On displays
  with 32768 colours or more the letters are smooth on every Windows, NT 3.1 included; with 16
  and 256 colours they are drawn as sharp as before.
- **RexSym** (`REXFONTS\REXSYM.TTF`): 598 signs under the numbers of "Segoe Fluent Icons" and
  "Segoe MDL2 Assets", made from Microsoft's fluentui-system-icons (MIT). The real fonts are
  used first when they are there.
- **DirectWrite (REXDW.DLL):** "Segoe UI", "Segoe UI Variable", Calibri, Cambria, Consolas,
  Tahoma, Verdana and other fonts every Windows with DirectWrite has are found by name; where
  they are missing the nearest installed font stands for them (RichEdit 8 could not start
  without Calibri).
- **UWP:** windows that stay on top (CompactOverlay): Calculator's "Keep on top" works. Rows and
  columns that share the rest may be smaller than their contents (Calculator's Programmer page
  was empty at 640 x 480). The headers of date pickers and other controls appear also when they
  are set later. Controls a program makes itself keep the states it gives them (Calculator's
  result is bold again).
- **Packages:** DLLs of a package are found before those of Windows also when the program lies
  in a folder below it.
- **Windows Runtime:** WindowsXamlManager and DesktopWindowXamlSource (XAML inside the windows
  of an ordinary program), Windows.Security.EnterpriseData (nothing is protected).

- .NET Framework 4.0's set-up has its description (`packages/NETFX40`): it is shown Windows XP
  SP3, for which it brings Windows Installer packages.
- Windows 95/98/ME: USB sticks of the WINUSB driver are USB sticks to programs: PhysicalDriveN
  also without a BIOS number, bus, maker, product and serial number
  (IOCTL_STORAGE_QUERY_PROPERTY), USB hub, device and USBSTOR disk in SetupDi's lists, the hub's
  answers (seen on Windows 95 RTM: DSKTEST, Rufus 4.16).
- Windows 95/98/ME: disks can be locked (FSCTL_LOCK_VOLUME), drives are mounted again after
  their disk was written to, QueryDosDevice names the disk and partition of a drive, names of
  volumes ("\\?\Volume{...}") work in GetVolumeInformation, GetDriveType, GetDiskFreeSpace and
  CreateFile. Seen on Windows 95 RTM: Rufus 4.16 writes an image to a USB stick, all sectors
  equal to the image.
- NTDLL's heap functions, RtlImageNtHeader, RtlMultiByteToUnicodeN, RtlUnicodeToMultiByteN and
  NtQueryPerformanceCounter on Windows 95/98/ME (batch 248): the system's own are empty and take
  the wrong number of bytes off the stack.
- Windows 98/ME and NT 4.0: programs get REXSHIM's list of disks, volumes, CD-ROM drives and USB
  devices from SetupDiGetClassDevs beside the system's own list (batch 327; seen on Windows 98
  FE: DSKTEST, Rufus 4.16 lists a USB stick).
- FormatMessage: texts of WININET's errors where the system has none.
- Windows 98/ME, NT 4.0 and 2000: the CryptoAPI provider with AES and SHA-256 (PROV_RSA_AES)
  beside the system's own (batch 328); signatures of today's programs are checked (seen on
  Windows 98 FE).
- Windows 95/98/ME: DuplicateHandle copies registry keys.
- Windows 2000: DeviceIoControl answers DISK_GET_DRIVE_GEOMETRY_EX, DISK_GET_LENGTH_INFO, the
  partition codes with _EX and USB_GET_NODE_CONNECTION_INFORMATION_EX.
- Windows 2000 and XP: CM_Get_Device_ID_List with the filters of Windows 7 (batch 330).
- Low-level keyboard and mouse hooks (WH_KEYBOARD_LL, WH_MOUSE_LL) on Windows NT 3.x, NT 4.0
  before SP3, 95, 98 and ME, made from the messages the program itself gets: 86Box 7.0 heard no
  key at all.
- MSVCRT.DLL's functions with times of 32 bits (_mkgmtime32 ...) and _putenv_s for programs
  built with MSYS2.
- CLSID_TaskbarList on systems without it; what the system's taskbar cannot do is answered with
  "not implemented" (Eclipse: "No more handles").
- Direct3D 9: vertex and pixel shaders 2.0 and 3.0 (branches, loops, predicates, gradients,
  vertex textures), four render targets, floating point targets and textures, volume and depth
  textures, sRGB, occlusion queries, instancing. Drawn with SSE2 where the system lets programs
  use it, else shader level 1.4 is offered.
- DirectSound: all effects (chorus, compressor, distortion, echo, flanger, gargle, parametric
  equaliser, Waves' reverb, I3DL2 reverb) with SetFX and GetObjectInPath. GameMaker games
  (Undertale) said "No sound device detected" without them.
- OpenGL 3: a context takes 50 MB instead of 200.
- RICHED32.DLL and OLEPRO32.DLL (Wine 11.0) where the system has none: Delphi and GameMaker 8
  programs.
- OPENGL32: WGL_EXT_swap_control; the fast whole-number triangles of REXDX in it too.
- The web browser control (IEFRAME.DLL of Wine 11.0: Internet Explorer's window inside a
  program, without the pages themselves), registered where a system has none. Undertale's demo
  stopped without the class.
- XAudio 2.7 and 2.8, X3DAudio 1.7, XAPOFX 1.5 and XACT 3.7 (Wine 11.0 with FAudio, over
  RetroExtender's WASAPI): Snes9x has sound.
- DirectMusic with its synthesizer (nine DLLs of Wine 11.0), registered where a system has none.
- A program that imports Direct3D 8 or later is shown a true-colour screen on a display of 16
  colours, and a program that set a mode through DirectDraw reads that mode from GetDeviceCaps.
- DXDIAGN.DLL (what DxDiag knows; Wine 11.0) where a system has none, and the DirectX version in
  the registry: PopCap's installers said "requires at least DirectX 3.0".
- Chrome 159 (win32) on Windows NT 3.1: window, address bar and web pages over HTTPS
- Windows NT 3.1: a running object table for OLE programs (RXRPCSS.DLL, Wine 11's server as an
  ordinary process of the user, started when it is asked for): Word no longer says "This
  document could not be registered"; links between documents and GetObject have what they need
  (not tested with a second program yet)
- Displays of fewer than 256 colours: programs linked with Visual C++ 2005 or later are shown a
  display of 32 bits, the colours are mixed by RetroExtender; Office 2007's ribbon has its
  Office button, frames and pictures on a 16-colour VGA display
- Packages of today's Windows: REXLDR opens `.appx`, `.msix`, `.appxbundle` and `.msixbundle`
  files (x86), asks, unpacks them with the frameworks lying beside them to `REXAPPS\<name>`,
  makes a Program Manager group or shortcuts with the package's own logo as the icon, an
  Add/Remove entry, and starts the program. A folder that is unpacked already is taken over with
  `REXLDR DIR\AppxManifest.xml`; `REXLDR /UNPKG DIR` removes one. Encrypted packages and
  packages for other processors are refused with a message that says so.
- REXWRT.DLL: the Windows Runtime's classes for systems without it (Windows before 8). Every
  class of Microsoft's metadata can be made and asked for its interfaces; what is done so far:
  CoreApplication, CoreWindow, CoreDispatcher, pointer and key events, ApplicationView,
  DisplayInformation, UISettings, Package, ApplicationData with its settings and folders,
  StorageFolder, StorageFile, FileIO, streams, buffers, DataReader / DataWriter,
  CryptographicBuffer, Uri, PropertyValue, collections, asynchronous operations, Launcher,
  ApiInformation. What is not done answers E_NOTIMPL and is named in the trace.
- GetCurrentPackageFullName, -FamilyName, -Id, -Info, -Path, GetCurrentApplicationUserModelId
  and LoadPackagedLibrary answer for a packaged program from its manifest.
- `tools/mkwinrt.py`, `tools/mkappx.py`, `tools/mkuwpt.sh`: the tables of classes, packages and
  test programs.
- Direct3D 11 and DXGI 1.3 at feature level 9_3 in REXDX.DLL, drawn by the Direct3D 9
  rasteriser: swap chains for windows, for the CoreWindow of a packaged program and for
  composition; textures (also cubes and volumes), constant buffers, blending, depth, stencil,
  instancing, queries. Packaged programs get it; others when `REX_D3D11=1` is set.
- Packaged programs that draw with OpenGL ES through Microsoft's ANGLE for UWP (libEGL /
  libGLESv2 on Direct3D 11): seen on Windows NT 3.1 with REX's own test program.
- A VC++ runtime (or D3DCompiler_47) that REXLDR places beside a program under a short name is
  now used also when its DLL is on the list of DLLs only later systems have.
- Packaged programs with XAML pages: Application, Window, Frame, Page, the usual panels, texts,
  buttons, check boxes, text boxes, resources and styles, from compiled pages (.xbf) and
  resources.pri. Seen on Windows NT 3.1 with REX's own test program. Control templates, visual
  states, animations and bindings are not there.
- REXLDR takes the name of a packaged program from its resources (resources.pri), in the user's
  language.
- SwapChainPanel: a packaged program's Direct3D 11 or OpenGL ES picture inside a XAML page, with
  other elements on it; ThreadPool, ThreadPoolTimer, DispatcherTimer,
  CoreIndependentInputSource. Seen on Windows NT 3.1 with REX's own test program.
- REXDX: pixel shaders 2.0 and later that only multiply textures, colours and constants are
  drawn by the faster whole-number path.
- Functions for programs and runtimes made for Windows 8 and later: ResolveDelayLoadedAPI,
  ResolveDelayLoadsFromDll, QueryOptionalDelayLoadedAPI, RoGetParameterizedTypeInstanceIID,
  RoParameterizedTypeExtraGetTypeSignature, RoFreeParameterizedTypeExtra
  (api-ms-win-core-winrt-roparameterizediid-l1-1-0).
- Packaged programs (UWP): Windows.Web.Http (HttpClient with its headers, contents, filters and
  cookies), seen on Windows NT 3.1 over HTTP and HTTPS; framework packages of others
  (Microsoft.Advertising.Xaml) are found beside the program and used.
- Classes of services that are not there (Microsoft Store, Microsoft account, advertising
  number) answer "no" or end with an error; nothing is ever said to be licensed.
- Code pages: one-byte pages a Windows NT 3.1, 3.5x or 95 does not have (1250 - 1258, ISO 8859,
  DOS, Macintosh, KOI8) are converted by RetroExtender; IsValidCodePage and GetCPInfo know them.
- Media Foundation: MFCreateSourceReaderFromURL / FromByteStream, MFCreateFile,
  MFCreateMFByteStreamOnStream(Ex) for systems without it (before Windows 7), on REXMEDIA.DLL's
  decoders: sound as PCM or float, pictures as RGB32, NV12, I420, YV12, YUY2, UYVY; also with a
  callback. Seen on Windows NT 3.1.
- XAUDIO2_9.DLL (Windows 10's XAudio2) is RetroExtender's XAudio 2.8 under its later name. Heard
  on Windows NT 3.1.
- Packaged programs: Hill Climb Racing (Microsoft Store, x86) installs and plays on Windows NT
  3.1.
- Windows Runtime: XML documents with XPath 1.0 (Windows.Data.Xml.Dom), the templates of tiles,
  toasts and badges, Compressor and Decompressor, MessageDialog, the clipboard, hashes, HMAC and
  AES, game controllers, resource maps, settings with arrays of values.
- .NET Native programs and components start (mrt100_app.dll, SharedLibrary.dll).
- Packaged programs whose EXE has a long name start on a FAT disk of Windows NT 3.1.
- FLS callbacks run before the DLLs hear of a thread's end and find their value; a failed delay
  load raises the error Windows gives.
- XAudio2: a computer without a sound card is an error of CreateMasteringVoice, as in Windows;
  programs go on in silence. A lock that stayed taken after a failed CreateSourceVoice is given
  back.
- Windows 10's Calculator (2016, 32 bit, from the Microsoft Store) works on Windows NT 3.1:
  Standard, Scientific, Programmer, converters, history.
- XAML: control templates, visual states and their triggers, {Binding}, {TemplateBinding},
  {x:Bind}, converters, lists (ListView, GridView, ListBox, ComboBox, FlipView, Pivot) with
  templates, groups and selection, SplitView, Popup, Flyout, MenuFlyout, ContentDialog,
  CommandBar, x:Load, XamlReader, looks for all of these.
- The signs of Windows 10's symbol font (Segoe MDL2 Assets) are drawn by REX; the size of a
  program's window is remembered as Windows does it.
- Windows.Globalization.NumberFormatting, CollectionViewSource with groups, x:Uid with every
  property resources.pri holds.

- **GUI on NT 3.x, in the common layer** (no program gets its own fix):
  ReactOS's flat toolbars draw their buttons (WM_ERASEBKGND sent with a DC
  keeps the sender's DC state); 32-bit BI_BITFIELDS and V4/V5 bitmap
  resources load; the DIB section stand-in keeps a program's alpha and true
  colours on a 16-colour display (GDI drawing told apart against the
  bitmap's own last form; SRCCOPY between DIB sections, StretchDIBits into
  one and GetDIBits of one move the program's pixels; GetDIBits/SetDIBits
  of a selected one; AlphaBlend from a DIB section's own pixels);
  ImageList_ReplaceIcon past the end grows the list as Windows does; the
  common controls' small screen-compatible bitmaps are 32-bit, so disabled
  toolbar buttons are drawn greyed; ComboBoxEx edit icons, SS_SUNKEN
  frames, small icons from ExtractIconEx, SHGetFileInfo of NT object paths
  and a window-shaped default program icon.  Verified on NT 3.1: 7-Zip
  (parent folder button), Process Explorer (process icons), Notepad++
  (disabled buttons), probes TBTEST, IMGTEST, GPTEST.
- **Firmware tables before Vista**: GetSystemFirmwareTable /
  EnumSystemFirmwareTables ('RSMB' SMBIOS, 'FIRM' BIOS memory) through
  \\Device\\PhysicalMemory - CPU-Z shows the board model and BIOS on NT 3.1.
- **Everything 1.4 on NT 3.1**: SHGetSettings writes the 4 bytes of a
  SHELLFLAGSTATE (8 cleared Everything's return address).
- Driver services left by an earlier run take the image prepared now; a
  copied driver keeps its original in `drivers\_REX` and is prepared again
  when REXK.SYS is newer.  ImDisk RAM disk, GPU-Z 2.72 (SetupDi from PCI,
  WinINet HTTP client, device driver enumeration, process notifications in
  REXK) on NT 3.1.
- `tools/verify_build.py` checks that REXSHIM, REXCORE and REXLDR import
  nothing NT 3.1 lacks.
- GdiAlphaBlend / TransparentBlt no longer loop through ReactOS's MSIMG32
  beside a program.
- FormatMessage gives the text of Win32 errors carried as HRESULTs on NT 3.x / 4.0.
- **Kernel driver layer, REXK.SYS** (`src/kernel/`, `tools/mkrexk.py`,
  `src/loader/rexsys.c`, `src/shim/shimapi95.c`): a program's own kernel
  driver built for Windows XP or later is bound to REXK.SYS on NT 3.x - 2000
  (`REXLDR /PREPSYS`, run when the program creates or starts the service).
  REXK exports the 1606 NTOSKRNL / HAL names of NT 3.1, 3.51 and XP: the
  system's own function where it exists, otherwise REXK's (C run-time,
  64-bit helpers, Kf/Kef/in-stack spin locks, Interlocked*, fast mutexes,
  ERESOURCE lite, lookaside / SList, work items, timers with a period,
  ExIsProcessorFeaturePresent, Ps*Id, RtlGetVersion and version checks,
  _except_handler3, ...), and system services the kernel does not export
  by the number in the system's NTDLL.DLL.  On NT 3.x the driver is laid
  out again for that loader (file alignment 512), gets a
  DriverObject->DriverExtension before its DriverEntry, OBJ_KERNEL_HANDLE
  and the other Windows 2000 object flags are removed, SeExports has the
  XP layout and KeQueryPerformanceCounter counts with the time stamp
  counter.  REXK starts with Windows and also when it is first called as
  an import.  Verified on NT 3.1: CPU-Z 3.02 with its cpuz170 driver.
- Kernel object names with "Global\\" / "Local\\" work before Windows 2000.
- **Drivers loaded with NtLoadDriver** (Process Explorer writes its service
  key itself): REXSHIM prepares the image like a service's, gives NT 3.x an
  image path its kernel opens (`\\SystemRoot\\...` / `\\DosDevices\\X:\\...`, 8.3),
  and where the caller's token has no SeLoadDriverPrivilege (an NT 3.1
  administrator's has none) lets the service controller load it.
  NtUnloadDriver likewise.  REXLDR prepares a program again from its
  original when an older RetroExtender prepared it.
- REXK: PsLookupProcessByProcessId, IoThreadToProcess, KeStackAttachProcess /
  KeUnstackDetachProcess (on KeAttachProcess), SePrivilegeCheck, ObCloseHandle,
  strncpy_s on NT 3.1; ObOpenObjectByName answers STATUS_NOT_IMPLEMENTED there
  (NT 3.1 exports no lookup by name).  Verified with DRVPROBE on NT 3.1.
- **Process Explorer 17.22 on NT 3.1**: TrySubmitThreadpoolCallback calls the
  simple callback with its two arguments (a third one left the stack off and
  the work thread returned into the heap); owner-drawn menu bar items stay
  text items on NT 3.x; the System process (no name on NT 3.1) is "System";
  the handle list (NtQuerySystemInformation class 16: 24-byte entries on
  NT 3.1) is given in the 16-byte form - the Handles pane fills.  NT 3.1
  records no parent process ids, so the process tree stays flat there.
- **7-Zip File Manager on NT 3.1**: Enter in the address box opens the folder
  (WM_NOTIFY from a toolbar's child window goes on to the toolbar's parent,
  as Windows' toolbar does; ReactOS's kept it).
- Known limit: Process Explorer's own driver refuses every Windows before XP
  (it checks for build 2600 and reads XP's KTHREAD layout: KernelStack at
  +0x28 on XP, +0x17C on NT 3.1, from NT 3.1's context switch).  Process
  Explorer runs on NT 3.1 without it, as it does on XP for a user who may not
  load drivers.
- GetLogicalProcessorInformation(Ex), processor groups and NUMA functions
  answer for one group and one node from CPUID.
- **Known programs** (`rexldr.c`, `tools/mkapps.py`, `APPS\`): a program
  that was installed by its own installer gets the settings its REXSETUP
  package would give it.  RetroExtender's folder holds the package
  descriptions as `APPS\<id>\` (REXPKG.INI, and the package's settings files
  as `F<n>.DAT` + `FILES.INI`, 8.3 names only); REXLDR applies the one whose
  AppExe is in the folder of the file it prepares: CompatMode, ChildArgs,
  Env / Env.<tier> into the new profile, Neuter= / NeuterMaxTier=, PebFix=,
  and the settings files into the program's folder where it has none of that
  name.  With several descriptions of one name (Firefox 52 / 115) the newest
  one not newer than the program's version resource is taken.
- **DirectWrite and fonts for programs started through REXLDR**: `REXDW.DLL`
  and `REXFONTS\` of RetroExtender's own folder are used when the program's
  folder has none (REXCORE's stand-in for `dwrite.dll`, REXSHIM's and REXDW's
  font folder); REXDW.DLL is bound for the system on first use.
- REXLDR started without a program asks for one (the system's Open dialog)
  and offers an icon for it; a program without a profile gets one with the
  Windows 7 compatibility mode (installers refuse older systems by number).
- REXSHIM batch 72 (`shimapi72.c`): **profile (INI) files in UTF-16** on
  NT 3.x - NT 3.1's profile functions cannot read them and a write turned
  the file into 24 bytes (measured with INITEST); NSIS installers keep their
  page descriptions in such files.
- REXSHIM batch 73 (`shimapi73.c`): **comparing without case on NT 3.1**
  calls a space, tab, CR and LF equal (`lstrcmpiW(" ", "\r") == 0`, measured
  with SCTEST); REXSHIM checks the system's "equal" again with case.
- REXSHIM batch 74 (`shimapi74.c`): **bitmaps in static controls on NT 3.x**
  (SS_BITMAP / STM_SETIMAGE, which its STATIC class ignores).
- **RetroExtender's own setup** (`tools/mksetup.sh`, `packages/REX`): the
  `SETUP` folder of a release - REXLDR with the runtime, DirectWrite, fonts,
  the ReactOS runtime DLLs, the known-program descriptions, WINSIMD, manual
  and licence; 8.3 names only.  `REXCFG` without an argument asks for the
  program (the "RetroExtender Compatibility" icon).
- Probes: `INITEST`, `SCTEST`, `DPTEST`, `ILTEST`, `ENVTEST`.
- `MANUAL.md`: how to install and use RetroExtender, for users.
- Licence: GPL-2.0 (was MIT).

- REXSHIM batch 49 (`shimapi49.c`): **in-process COM activation where there
  is no OLE32** (Windows NT 3.1): CoGetClassObject (classes registered by the
  process, then HKCR\CLSID\{...}\TreatAs / InprocServer32 and the server's
  DllGetClassObject), CoCreateInstance(Ex) through it, CoRegisterClassObject /
  CoRevokeClassObject / Co(Suspend|Resume)ClassObjects, CoAdd/ReleaseServerProcess,
  CoLoadLibrary / CoFreeLibrary / CoFree(All|Unused)Libraries(Ex), CoGetTreatAsClass,
  Co(DosDateTime|FileTime) conversions; StrToInt64ExA/W, PathIsUNCA/W,
  SHGetFileInfoA, CertNameToStrA/W (DER names, X.500 / OID / simple forms,
  quoting, reverse order), GetTraceEnableFlags/Level, _TrackMouseEvent.
  REXUNI: EnumResourceTypesW, DefDlgProcW, GetPrivateProfileIntW.
- REXSHIM batch 50 (`shimapi50.c`): **the shell's item identifier lists on
  NT 3.x** (file-system PIDLs in the shell's own SHITEMID layout): the IL*
  functions (also imported by ordinal: rexordmap.h, and NT 3.x SHELL32's own
  ordinals 1-80 are no longer bound in their place), SHGetSpecialFolderLocation,
  SHGetFolderLocation, SHGetPathFromIDListA/W/Ex, SHParseDisplayName,
  SHSimpleIDListFromPath, SHILCreateFromPath, SHCloneSpecialIDList, SHAlloc /
  SHFree; a real **SHGetFileInfoW** (attributes, display and type names from the
  registry, icons, SHGFI_EXETYPE, a process-wide system image list) and
  **SHBrowseForFolderW/A** (a folder dialog with drives, folders, edit box,
  status text, "Make New Folder" and the BFFM_* callback protocol);
  SHGetFolderPathA, SHGetFolderPathAndSubDirA/W, ShellExecuteExA.  These were
  empty stubs; installers' "Browse..." and destination pages use them.
- REXSHIM batch 51 (`shimapi51.c`): **CLSID_ShellLink on NT 3.x**
  (IShellLinkW/A, IPersistFile): real .lnk files (MS-SHLLINK with LinkInfo),
  loaded back too; a link saved under the start menu's Programs / Startup
  folders also becomes a **Program Manager group and item** (DDE).
  ShellExecuteExW with SEE_MASK_NOCLOSEPROCESS now returns the started
  program's process handle.
- REXSHIM batch 52 (`shimapi52.c`): AssocQueryStringA/W and AssocQueryKeyA/W
  read the file associations from the registry (command, executable, friendly
  names, DDE, content type, default icon, ProgID) instead of always answering
  ERROR_NO_ASSOCIATION.
- REXSHIM batch 53 (`shimapi53.c`): **a WinHTTP transport over the system's
  WinINet** for Windows 98 / ME, NT 4.0 and 2000 before SP3: sessions,
  connections and requests, headers (all levels and modifiers), streamed
  request bodies, credentials and authentication schemes, options and
  timeouts, WINHTTP_FLAG_ASYNC with the status callback, WinHttpCreateUrl and
  the time helpers.  Without WinINet (NT 3.x, Windows 95 without IE) a session
  is made but a connection still cannot be.
- REXSHIM batch 54 (`shimapi54.c`): **the Audio Compression Manager for NT
  3.1** with its PCM converter (8/16/24/32-bit integer and 32-bit float,
  WAVE_FORMAT_EXTENSIBLE, 1-8 channels, any sample rate by interpolation that
  keeps its place across buffers), the format and driver functions and
  acmFormatChoose; AVIFileInit/Exit; WMVCORE entry points that fail cleanly, so
  plug-ins importing the Windows Media Format runtime load.  MSACM32,
  AVIFIL32 and WMVCORE are repointed at REXSHIM where the system lacks them.
- REXSHIM batch 55 (`shimapi55.c`): WLDAP32 where the system has no LDAP
  client (libcurl programs import it by ordinal: Notepad++'s updater): the
  program starts; LDAP connections are refused with LDAP_UNAVAILABLE.
- Package recipes `NPP` (Notepad++ 8.9.9.1), `WINAMP` (5.9.2), `PYTHON`
  (3.15.2 embeddable), `STARV2V` (StarWind V2V Image Converter);
  `tools/mkpkg.py --ucrt` and the app-local Universal CRT in
  `tools/fetchpacks.sh` (from the official Firefox ESR installer).
- Probes `SHTEST` (shell PIDLs, file information, folder browser, shell links,
  COM activation), `WHTEST` (WinHTTP), `ACTEST` (ACM conversion).
- REXSHIM batch 47 (`shimapi47.c`): SHLWAPI's ANSI helpers (`PathCombineA`,
  `PathRemoveFileSpecA`, `StrStrA/IA/W`, `StrToIntA/W`, `SHDeleteKeyA`,
  `SHCopyKeyA`) and `BuildExplicitAccessWithNameA/W`, which Windows 95 (no
  SHLWAPI) and Windows 98 FE (older SHLWAPI) lack; BOOTICE asks for them.
- REXSHIM batch 60 (`shimapi60.c`): access tokens on Windows 9x - the token
  functions answer as for an administrator instead of "only valid in Win32
  mode"; `CheckTokenMembership` compares the token's real groups on NT 3.x /
  4.0 and counts everyone as an administrator on 9x.
- `BOOTICE` package recipe (UPX-packed program, WINSIMD pack for its SSE2 code).
- Probes `DKTEST` (raw disk access) and `LDTEST` (does the loader take an image);
  `REXTDRV` reads `SetupWait=` and reports the setup time.
- **User-mode fibers on Windows NT 3.1** (`src/shim/shimapi13.c`):
  ConvertThreadToFiber(Ex), CreateFiber(Ex), SwitchToFiber, DeleteFiber,
  ConvertFiberToThread and IsThreadAFiber where KERNEL32 has none.  The switch
  saves and loads the callee-saved registers, the stack pointer, the TIB's
  exception list and stack limits and the x87 control word; a new fiber starts
  under an exception frame that hands an unhandled exception to
  UnhandledExceptionFilter.  Electron runs its whole main function on a fiber
  and CHECKs IsThreadAFiber (measured with gdb on NT 3.1: int3 at
  electron.exe+0x1843CC and exit code 80h before).
- **GetLocaleInfo answers the later LCTYPEs** (`src/shim/shimapi33.c`, rule
  `rexh_nls`): NT 3.1 refuses LOCALE_SISO639LANGNAME, LOCALE_SISO3166CTRYNAME,
  LOCALE_SNAME and LOCALE_RETURN_NUMBER (measured with LCTEST: error 87); REXSHIM
  answers them from its locale name table, the host keeps every query it
  answers itself.  Only a host that refuses the query is routed there.
  Chromium's UI language CHECK (GetUserDefaultUILanguage + GetLocaleInfoW)
  stopped Electron here.
- **Preferred UI language lists** (`src/shim/shimapi33.c`):
  Get{Thread,Process,User,System}PreferredUILanguages,
  Set{Thread,Process}PreferredUILanguages, Get/SetThreadUILanguage, as
  MUI_LANGUAGE_NAME or MUI_LANGUAGE_ID multi-strings with the user and system
  fallbacks merged as asked; these were "not implemented" stubs before.
- **Task Scheduler 2.0 stand-in** (`src/shim/shimapi16.c`,
  CLSID_TaskScheduler): connect, the root folder, empty task and folder lists,
  "not found" for GetTask / DeleteTask; registering a task answers
  SCHED_E_SERVICE_NOT_RUNNING, as Windows does with the service stopped.
  Firefox's background-update task code asks for this class.
- **Task dialog** (`src/shim/shimapi34.c`, comctl32 ordinals 344 / 345):
  TaskDialog and TaskDialogIndirect built from an empty dialog template and
  ordinary controls - main instruction, content, icons, expanded information,
  progress bar (normal, marquee, states), radio buttons, custom buttons and
  command links, common buttons, verification check box, footer, hyperlinks
  (laid out word by word, a click sends TDN_HYPERLINK_CLICKED), the callback
  notifications and the TDM_* messages including TDM_NAVIGATE_PAGE.  Before,
  these were "not implemented" stubs and Electron's delay-load helper ended
  the program when COMCTL32 ordinal 345 could not be found.  Checked on NT 3.1
  with the new `TDTEST` probe (notifications, timer, TDM_CLICK_BUTTON,
  results).
- **GetProcAddress by ordinal** (`src/core/rexcore.c`, `include/rexordmap.h`):
  a program asking a DLL for an ordinal the system's copy lacks (COMCTL32 345
  through Electron's delay-load helper) gets REXSHIM's function of that name;
  the ordinal table is now shared by REXCORE and the install-time binder.
- **USERENV profile folders without USERENV.DLL** (`src/shim/shimapi10.c`):
  GetUserProfileDirectoryA/W and GetProfilesDirectoryA/W answer with the
  root of REXSHIM's special folders (%USERPROFILE% where set); they were
  "not implemented" stubs, and Node's os.homedir() (libuv) failed with
  "uv_os_homedir returned UNKNOWN" in Electron's main process on NT 3.1.
- **POWRPROF and the WinHTTP proxy functions** (`src/shim/shimapi35.c`;
  powrprof.dll and winhttp.dll served by REXSHIM where absent):
  CallNtPowerInformation (battery state, power capabilities, processor clock
  from the registry or measured with the time-stamp counter, execution
  state, wake / sleep times), PowerDeterminePlatformRole(Ex),
  GetPwrCapabilities, the suspend / resume and power-setting registrations;
  WinHttpGetIEProxyConfigForCurrentUser from the user's Internet Settings,
  WinHttpGetDefaultProxyConfiguration, WinHttpOpen / CloseHandle /
  SetTimeouts / Set- and QueryOption on sessions, WinHttpCrackUrl,
  WinHttpGetProxyForUrl (no PAC engine: the documented errors), and the
  request functions failing as on a handle that cannot exist.  Chromium's
  power monitor delay-loads POWRPROF: its absence ended Electron with
  C000001Dh on NT 3.1.
- **SHLWAPI path helpers, QISearch and memory streams**
  (`src/shim/shimapi36.c`, SHLWAPI ordinals 12 / 219): PathFindExtension,
  PathRemove / Add / RenameExtension, PathMatchSpec(Ex) with several
  patterns, PathFileExists, PathIsDirectory, PathAdd / RemoveBackslash,
  PathIsRoot, PathSkipRoot, PathFindNextComponent (ANSI and wide); QISearch;
  SHCreateMemStream, CreateStreamOnHGlobal and GetHGlobalFromStream on one
  IStream implementation (CreateStreamOnHGlobal was a "not implemented"
  stub).  Chromium's file enumerator crashed on NT 3.1 when PathMatchSpecW
  could not be found.
- **The rest of Electron's delay-loaded DLLs** (`src/shim/shimapi37.c`):
  UIAutomationCore (no clients: the Raise functions succeed, the reserved
  values are sentinel objects), WTSQuerySessionInformation for the console
  session and WTSFreeMemory, UnDecorateSymbolName, PDH processor-time
  counters from the processor performance information,
  InitPropVariantFromCLSID and VariantCompare, CryptUIDlgViewCertificateW as
  a task dialog, and the documented failures of SSPI credentials, the DHCP
  client API, RoGetAgileReference, Media Foundation (MFGetSystemTime and
  MFFrameRateToAverageTimePerFrame computed) and the WinTrust catalog
  functions.  Each was a function whose absence the delay-load helper turns
  into a crash.
- **SDDL** (`src/shim/shimapi38.c`): ConvertStringSidToSid,
  ConvertSidToStringSid, ConvertStringSecurityDescriptorToSecurityDescriptor
  and ConvertSecurityDescriptorToStringSecurityDescriptor (ANSI and wide)
  where ADVAPI32 lacks them - SID strings and the SDDL aliases, owner,
  group, DACL and SACL with their flags, ACE types A / D / AU / AL / ML,
  rights as numbers or codes; descriptors built in NT's self-relative
  layout, LocalAlloc'd.  They were "not implemented" stubs; Chromium's
  CHECK on the "WD" (Everyone) SID ended Electron's child-process launch on
  NT 3.1.  Byte-compared with the new `SDTEST` probe.
- **Job objects without Windows 2000** (`src/shim/shimapi40.c`):
  CreateJobObject, OpenJobObject, AssignProcessToJobObject,
  TerminateJobObject, IsProcessInJob, Set/QueryInformationJobObject on an
  event object of REXSHIM's own; kill-on-close (on CloseHandle - REXSHIM's
  on NT 3.x, 4.0 and 9x - and when the maker ends), the active-process
  limit, accounting, the process id list and the completion-port messages.
  Memory, time and priority limits are recorded, not enforced.  These were
  "not implemented" stubs: Chromium could not start its network service
  (a utility process put into a kill-on-close job) and restarted it without
  end on NT 3.1.
- **Data protection** (`src/shim/shimapi39.c`): CryptProtectData /
  CryptUnprotectData with a per-user (or machine) key file and
  HMAC-SHA256 counter-mode encryption plus an HMAC-SHA256 tag;
  CryptProtectMemory / CryptUnprotectMemory.  Chromium's os_crypt reported
  "This function is only valid in Windows NT mode" on NT 3.1.  The key file
  is as private as the user's folder (see the file's comment).
- **DiscardVirtualMemory / OfferVirtualMemory / ReclaimVirtualMemory**
  (Windows 8.1, shimapi37.c) and **MEM_RESET** in VirtualAlloc
  (`src/core/rexcore.c`) where the system refuses it: decommit and commit
  again with the same protection.  PartitionAlloc's CHECK on the discard
  ended Electron's browser process on NT 3.1 after a minute.
- **REX_TRACE** also lists every child process REXCORE starts (and every
  refused CreateProcess) with its command line.
- **MMDevAPI** ActivateAudioInterfaceAsync (ordinal 17): E_NOTIMPL.
- **LoadImageA/W** (`src/shim/shimapi41.c`): LR_LOADFROMFILE for .ico,
  .cur and .bmp files and icon / cursor groups from resources, with the best
  image of the group for the size asked (LookupIconIdFromDirectoryEx), 1-32
  bit DIBs scaled to the size asked; NT 3.1's LoadImage did not exist and
  Electron reported "Failed to load image from path ...icon.ico" (gone on NT
  3.1, checked in Electron's log).
- **ReadDirectoryChangesW where the system has none** (NT 3.x, 9x;
  `src/shim/shimapi42.c`): a listing of the directory (and its subdirectories
  when asked) compared after each FindFirstChangeNotification signal, reported
  as FILE_NOTIFY_INFORMATION records (added, removed, renamed old/new,
  modified); synchronous, overlapped with an event, on REXSHIM's completion
  ports or with a completion routine; CancelIo / CancelIoEx / CloseHandle end a
  pending call with ERROR_OPERATION_ABORTED.  Checked on NT 3.1 with the new
  `RDTEST` probe; Chromium's "DNS hosts watch failed to start" is gone.
- **IP Helper and NLA** (`src/shim/shimapi43.c`, rule `rexh_net`): one
  picture of the IP configuration from the system's GetAdaptersAddresses
  (XP), its GetAdaptersInfo (98, NT 4.0 SP4, 2000) or the TCP/IP settings in
  the registry (NT 3.x, NT 4.0, 95; the adapter's hardware address from
  NetBIOS), with the loopback interface; from it GetAdaptersAddresses in the
  Vista layout (also over XP's, which lacks OnLinkPrefixLength, gateways and
  LUIDs), GetAdaptersInfo, GetPerAdapterInfo, GetNetworkParams,
  GetIpAddrTable, GetIfTable / GetIfEntry, GetIpForwardTable, GetBestRoute(2),
  GetBestInterface(Ex), GetInterfaceInfo, GetAdapterIndex,
  GetUnicastIpAddressTable, GetIpInterfaceEntry, the ConvertInterface*
  functions, if_indextoname / if_nametoindex and GetComputerNameEx's DNS
  names.  NotifyAddrChange / NotifyRouteChange / CancelIPChangeNotify and
  NotifyIpInterfaceChange / NotifyUnicastIpAddressChange / NotifyRouteChange2 /
  CancelMibChangeNotify2 work from a watcher that compares the picture every
  two seconds.  WSALookupServiceBegin/Next/End answer NS_NLA (one network per
  connected interface, NLA_INTERFACE and NLA_CONNECTIVITY records).  All were
  "not supported" stubs: Chromium logged "WSALookupServiceBegin failed with:
  120" and "Failed to read DnsConfig" on NT 3.1.  Structure layouts checked
  against the SDK headers for x86 and x64; the new `IPTEST` probe shows what a
  system answers.
- **Core Audio over waveOut / waveIn** (`src/shim/shimapi44.c`,
  CLSID_MMDeviceEnumerator through CoCreateInstance): IMMDeviceEnumerator,
  IMMDeviceCollection, IMMDevice, IMMEndpoint, IPropertyStore (friendly
  names, device format, form factor), IAudioClient / 2 / 3 in shared mode
  (32-bit float mix format at the device's rate, 16/24/32-bit PCM and float
  client formats, 10 ms engine period, event-driven or polled),
  IAudioRenderClient, IAudioCaptureClient, IAudioClock / 2,
  ISimpleAudioVolume, IAudioStreamVolume, IAudioSessionControl / 2 and
  IAudioEndpointVolume, one endpoint per waveOut / waveIn device.  Chromium
  plays and records only through WASAPI ("CoCreateInstance(MMDeviceEnumerator)
  failed: 80040154" on NT 3.1, no low-latency audio on any system before
  Vista).  Checked on NT 3.1 without a sound device (no endpoints,
  E_NOTFOUND for the default one) with the new `AUTEST` probe, and with a
  sound card (QEMU AC'97 driven by AUDIONT 1.2, output written to a WAV
  file): two endpoints named after the codec ("Speakers (SigmaTel
  STAC9700/9783/9784)"), a 4 s 440 Hz tone recorded without a gap (one lost
  half-wave), the clock at 48 kHz.  Client buffers are 100 ms at least and
  ten 10 ms blocks are queued at the device: with 20 ms the thread, woken by
  NT 3.1's coarse timer, kept the card fed a quarter of the time.  Recording
  checked on NT 3.1 with QEMU's silent input (48 640 frames a second).
  Windows 95 RTM with WINAUDIO 1.2 on the same AC'97: "Speakers (WIN AC'97
  Intel ICH compatible)", a 4 s 440 Hz tone without a gap.
- **Media Foundation platform** (`src/shim/shimapi45.c`) where the system
  has no Media Foundation: MFStartup / MFShutdown, the whole IMFAttributes
  store (every value type, compare, copy, lock, by index), IMFMediaType,
  IMFSample with IMFMediaBuffer (MFCreateMemoryBuffer,
  MFCreateAlignedMemoryBuffer, contiguous copies), the WAVEFORMATEX(TENSIBLE)
  conversions, and MFTEnumEx / MFEnumDeviceSources answering what a Windows
  without codecs or capture devices answers (S_OK, none).  Chromium logged
  "Failed to start Media Foundation" on NT 3.1.  GUIDs checked against the
  SDK headers; the objects checked under Wine with a functional test.
- **Notification area under Program Manager** (`src/shim/shimapi46.c`):
  Shell_NotifyIconW / A and Shell_NotifyIconGetRect where SHELL32 has none -
  a small always-on-top "Notification Area" window in the bottom right
  corner shared by every program of the session (icons, tooltips, balloons
  with NIN_BALLOON* notifications, NIS_HIDDEN, GUID items, the mouse
  messages of NOTIFYICON_VERSION 0-4).  When the program holding the window
  ends, "TaskbarCreated" is broadcast and the programs add their icons again.
  Electron logged "Unable to create status tray icon" on NT 3.1.
- **MMCSS** (`src/shim/shimapi9.c`): AvSetMmThreadCharacteristics gives the
  thread the priority of its task class (time-critical for "Audio", "Pro
  Audio" and "Capture", highest otherwise) and returns a handle;
  AvRevertMmThreadCharacteristics restores it, AvSetMmThreadPriority maps the
  AVRT priorities.  They were "not supported" before.
- **`ChildArgs`** profile key (`src/core/rexcore.c`, REXSETUP): switches
  REXCORE inserts into the command line of every child process that runs the
  same executable.  The Electron package sets `--ipc-connection-timeout=120`:
  Chromium's helper processes end themselves when the browser's first IPC
  reply takes longer than 15 seconds, which happened on the emulated NT 3.1
  machine while the browser loaded the application ("Terminating current
  process after 15 seconds with no connection", then "Network service crashed
  or was terminated").
- **`tools/checkconv.py`**: every REXSHIM export checked against the
  system's calling convention and argument size (MinGW and Open Watcom
  objects; 5657 exports, two mismatches found and fixed - see below).
- **Hang report** (`src/core/rexcore.c`, `REX_HANGDUMP=seconds` with
  `REX_TRACE`): three times at that interval every other thread of the
  process is suspended for a moment and its registers and EBP frame chain are
  written as module+offset (Windows NT, x86).
- **Probes** `IPTEST` (IP Helper and NLA answers, the registry values they
  come from), `RDTEST` (ReadDirectoryChangesW records while a file is created,
  written, renamed and deleted), `SDTEST` (SDDL conversions, as bytes), `FPTEST` (path functions with guard characters behind every
  buffer), `TDTEST` (a task dialog with every element, closed by its own
  callback timer), `LCTEST` (GetLocaleInfoW LCTYPEs and the UI language family,
  from KERNEL32 and any DLL named) and `RUNWAIT` (runs a program, writes its
  exit code and run time).
- **Every DLL its own load address** (`src/setup/rexsetup.c` rebase pass,
  `src/core/rexpe.c` `rexpe_rebase` / `rexpe_unbind` / `rexpe_span`): the
  last step of an installation moves each 32-bit DLL of the program to an
  address of its own (from 3C000000h down, largest first) and writes the
  addresses to `REXBASE.INI`; `/PATCH=<file>` puts a replaced DLL back in its
  place; `Rebase=0` turns it off.  Before Vista a DLL loaded away from its
  preferred address costs private memory in every process; measured on NT 3.1
  with Firefox 115 (XUL.DLL 113 MB) about 135 MB per process, and four
  processes filled 1 GB of RAM plus paging file.  After the change Google Docs
  and WhatsApp Web open in a content process with at least 113 MB of commit
  left.  The relocation code was checked byte for byte against an
  independent implementation on XUL.DLL (1.83 million fixups), NSS3.DLL and
  REXSHIM.DLL.
- **Local named pipes on Windows 9x** (`src/shim/shimapi30.c`): sections and
  events in place of the pipes Windows 9x cannot offer - byte and message
  pipes, overlapped I/O through REXSHIM's completion ports, CancelIo /
  CancelIoEx, Peek / Transact / Call / WaitNamedPipe, handle state and info,
  client and server process ids, inheritance and DuplicateHandle (the
  handle is a section handle), broken-pipe detection when the other process
  dies.  REXUNI's wide forms call them.  Verified on Windows 95 RTM with
  `PITEST`.
- **Directory handles on Windows 9x** (`src/shim/shimapi32.c`): CreateFile
  with FILE_FLAG_BACKUP_SEMANTICS on a directory gives a handle REXSHIM
  answers GetFileInformationByHandle, GetFileTime, GetFileType, GetFileSize,
  GetFinalPathNameByHandle and NtQueryInformationFile for (Rust std::fs,
  LMDB, Glean, Gecko's path resolution).
- **GetFinalPathNameByHandle as Vista answers it** before Vista: from the
  kernel's object name (NtQueryObject) through QueryDosDevice, with the
  `\\?\` prefix and the VOLUME_NAME_* forms; directories too.
- **`\\.\X:` and the device descriptor on Windows 9x** (`shimapi26.c`): a
  VWIN32 handle that IOCTL_STORAGE_QUERY_PROPERTY answers (removable,
  CD-ROM, vendor / product / revision from the registry's device entry).
- **Crash report** (`src/core/rexcore.c`): with `REX_TRACE=file`, an
  unhandled exception writes its code, module+offset, registers and every
  stack value that points into a module to the trace file; the program's
  own filter still runs.  It found the Windows 95 start-up crash below.
- **Process times on Windows 9x**: GetProcessTimes answers the creation time
  for any process REXSHIM is in (a small named section per process),
  GetThreadTimes for the calling thread through a real handle; CPU times are
  zero, not invented.  Firefox's process list on Windows 95 fills.
- **Electron** (`packages/ELECTRON/`, `src/shim/shimapi31.c`): the
  electron-legacy build (v44.10.2 win32-ia32, Chromium 152) with its sample
  application; the functions it imports that REX lacked: GetAddrInfoW /
  FreeAddrInfoW / GetNameInfoW, RtlGetLastNtStatus,
  RtlImageDirectoryEntryToData, CertVerifyTimeValidity, and on Windows 9x
  NtQueryInformationFile, NtSetInformationFile, NtWriteFile, NtDeleteKey;
  REXUNI: FillConsoleOutputCharacterW, SetConsoleTitleW, WriteConsoleInputW.
- **CryptoAPI hash provider** for hosts without CryptoAPI (NT 3.x, 95 RTM):
  MD5, SHA-1, SHA-256/384/512; verified on NT 3.1 with `CRTEST`.
- **Windows 9x: an empty service database** (REXUNI): OpenSCManager for
  reading gives a handle, OpenService answers ERROR_SERVICE_DOES_NOT_EXIST;
  and `HKLM\SOFTWARE\Microsoft\Windows NT\CurrentVersion` opens its 9x
  counterpart (`...\Windows\CurrentVersion`), with InstallDate in the NT form
  from FirstInstallDateTime (Firefox's `sysinfo.osInfo`).
- Probes `PITEST` (named pipes as multi-process programs use them), `CLTEST`
  (CommandLineToArgvW / GetCommandLineW), `CRTEST` (hashes);
  `REX_TRACE_FILES=1` adds every failing REXUNI file call to the trace.
- Windows 95: Firefox crashed at start-up in UCRTBASE (CommandLine::Init):
  SHELL32's CommandLineToArgvW there is a stub and REXSHIM handed the call
  to it; REXSHIM's own parser now answers when the system's is a stub.
- **DirectWrite: `REXDW.DLL`** (`src/dwrite/`, `tools/mkdwrite.sh`,
  `docs/DIRECTWRITE.md`). No target of RetroExtender has `dwrite.dll`
  (Windows 7+), and Firefox 115's SVG text and other "blob image" content
  has no path without it - the program ended on such pages. REXDW.DLL is a
  real implementation: Wine 11.0's dwrite with FreeType 2.14.3 linked in,
  built from source for x86 (Pentium code) and x64. It needs no C runtime
  DLL (own ~45 C functions; imports only KERNEL32, GDI32, USER32, ADVAPI32),
  finds the system fonts of NT 3.x (`.FOT` stubs in `<windows>\SYSTEM`), of
  Windows 9x (its own registry key) and the package's `REXFONTS`, and
  implements the three undocumented gdi32 functions behind
  `CreateFontFaceFromHdc` with `GetFontData`. `mkpkg.py --dwrite` adds it to
  a package; `dwrite.dll` imports and `LoadLibrary("dwrite.dll")` reach it
  through `REX_ALT_DLLS`. LGPL; licence texts and `SOURCES.TXT` are
  installed with it.
- **Firefox 115 runs in Windows 7 mode** (`packages/FF115/REXPKG.INI`:
  `CompatMode=WIN7`). With the real version of NT 3.1 or Windows 95 it took
  its GDI font list (it wants 6.1.7600 or later for the DirectWrite one),
  and those systems' GDI cannot serve current fonts: emoji were `.notdef`
  boxes on NT 3.1, CJK text had no width and DejaVu Sans no character map
  on Windows 95. In Windows 7 mode all text goes through REXDW.DLL; the
  font test page is right and anti-aliased on both (docs/EXAMPLE-FF115.md).
- **Firefox 115 runs with content processes on Windows NT** (the package
  no longer sets `MOZ_FORCE_DISABLE_E10S` there). Firefox 115 has no
  Firefox Home / new tab page in a single process (its
  `aboutHomeChannel` is "not implemented for this process" in the parent),
  no service workers and no page thumbnails. With the process start fixed
  (quoted program path, below) the multi-process browser runs on NT 3.1:
  Firefox Home with search box and top sites, example.org in a content
  process (`docs/img/ff115-nt31-home.png`). Windows 9x stays single-process
  until it has named pipes (`Env.WIN9X`, `OnlyOn.WIN9X`).
- **`Env.<tier>` and `OnlyOn.<tier>` in REXPKG.INI**: environment variables
  and payload files for one kind of Windows only (NT31, NT35, WIN9X, NT4,
  NT5, NT51, NT52X64).
- **`RexHostVersion`** (REXCORE export): the real `GetVersion` value,
  whatever compatibility mode is active. REXDW.DLL is bound like a
  program's file and saw the mode's version, so in Windows 7 mode it left
  the package's `REXFONTS` out of the system font collection.
- **REXDW trace** (`REXDW_TRACE`, `REXDW_TRACE_API`, `REXDW_TRACE_MAX`;
  docs/DIRECTWRITE.md): failed FreeType calls, exceptions in the font
  back-end and Wine's WARN/FIXME/ERR lines; at level 2 every DirectWrite
  call with its arguments and every glyph load. Wine's debug macros are
  routed to it; the formatter is part of REXDW's own C library.
- **`REXSETUP ... /PATCH=<file>`**: binds one replaced EXE or DLL of an
  installed package (also `REXSHIM.DLL`, `REXDW.DLL`) to the host as Setup
  did at install time - no reinstall for one rebuilt file.
- **`REXCFG <program> /MODE=<key>`, `REXCFG /G /MODE=<key>`**: the
  compatibility mode without a dialog, for scripts (exit code 0 / 1 / 2).
- **Toolhelp on Windows NT 3.1, 3.5x and 4.0** (`src/shim/shimapi29.c`).
  Those systems have no `CreateToolhelp32Snapshot`; REXSHIM's was a function
  that failed. It now builds real snapshots: processes and threads from
  ntdll's `NtQuerySystemInformation` (class 5; the record layout was read on
  NT 3.1 with `TLTEST.EXE` and is checked against the calling process before
  every use), modules from the process's image mappings with names from the
  loader's module list, heaps of the calling process. `Process32First/Next`
  (A and W), `Thread32First/Next`, `Module32First/Next` (A and W),
  `Heap32ListFirst/Next`, `Heap32First/Next`, `Toolhelp32ReadProcessMemory`.
  A snapshot is a section object, closed with `CloseHandle` as on Windows
  2000. NT 3.1 records no parent process: `th32ParentProcessID` is 0 there.
  On Windows 9x the *W forms are converted from the system's ANSI ones.
- **PSAPI where there is no PSAPI.DLL** (NT 3.x, NT 4.0 without the
  redistributable, Windows 9x): `EnumProcesses`, `EnumProcessModules(Ex)`,
  `GetModuleFileNameEx`, `GetModuleBaseName`, `GetModuleInformation`,
  `GetProcessMemoryInfo` (NT: the VM counters; 9x: the committed pages of the
  address space, counted), `GetMappedFileName`, `GetProcessImageFileName`,
  `EmptyWorkingSet`, and the K32* names of Windows 7's KERNEL32. Before,
  the K32* functions only forwarded to PSAPI.DLL and failed without it -
  Firefox's `about:support` stayed empty on NT 3.1 (`requestProcInfo`
  rejected: `K32GetProcessMemoryInfo` failed for Firefox's own process).
  `GetPerformanceInfo` counts processes and threads instead of saying 1.
- **`NtQuerySystemInformation` class 5 in the Windows 2000 layout** on NT
  3.1 ... 4.0 (converted from the system's shorter records) and on Windows
  9x (built from Toolhelp), so programs for Windows 7 find the thread
  records where they look.
- **`GetProcessId` on Windows 9x**: the process whose kernel object the
  handle refers to (handle table, as for `SetHandleInformation`); it
  returned 0 for every handle but the calling process's.
- **`DeviceIoControl(IOCTL_STORAGE_QUERY_PROPERTY)` on NT 3.x / 4.0**
  (`src/shim/shimapi26.c`): the device descriptor from the drive geometry,
  the SCSI address and the inquiry string in the registry; "bus unknown, no
  vendor / product" for a drive that is not on a SCSI port. Firefox asks
  this for three drives at every start (`Services.sysinfo.diskInfo`).
- **The access-control helpers of NT 4.0 on NT 3.x and Windows 9x**
  (`src/shim/shimapi24.c`): `SetEntriesInAclA/W`,
  `GetExplicitEntriesFromAclA/W`, `GetNamedSecurityInfoA/W`,
  `SetNamedSecurityInfoA/W`, `GetSecurityInfo`, `SetSecurityInfo` - built
  from NT 3.1's own `Get/SetFileSecurity`, `RegGet/SetKeySecurity`,
  `Get/SetKernelObjectSecurity`, `Get/SetUserObjectSecurity`, the ACL edited
  as data. They were functions that failed; Firefox could not work out its
  update directory (`SetEntriesInAclW`), which broke
  `nsIWindowsShellService.createShortcut`, the update settings file and
  `FileUtils.getDir("UpdRootD")` with errors in the console at every start.
- **`CreateProcess` with a quoted program path on NT 3.x** (REXCORE, A and
  W). Measured with `CPTEST.EXE` on NT 3.1: with no application name, a
  quoted path in the command line fails with error 2 (unquoted, or given as
  the application name, it starts); every newer creation and STARTUPINFO
  flag is accepted and ignored. REXCORE locates the quoted program and
  passes it as the application name. Firefox's helper processes start now
  ("Failed to launch tab subprocess" is gone).
- **`OpenThread` on Windows NT 3.1 ... 4.0** through `NtOpenThread` (it
  could only open the calling thread): Firefox's process list has its
  threads.
- **Process ids of the Windows NT kind on Windows 9x**
  (`src/common/rexpid.h`). 9x ids are 0xFFFxxxxx; Firefox keeps ids in
  signed 32-bit variables and stops with `MOZ_RELEASE_ASSERT(IsInBounds)`
  in `ContentParent::LaunchSubprocessResolve` once it sees one. A program
  now gets the complement of the system's id from `GetCurrentProcessId`,
  `GetProcessId`, `CreateProcess`, `GetWindowThreadProcessId`, the Toolhelp
  lists, `EnumProcesses` and `NtQuerySystemInformation`, and `OpenProcess`
  and the other id-taking calls turn it back. `REX_REALPIDS=1` switches
  this off.
- **`CPTEST.EXE`** (`src/test/cptest.c`): starts itself as a child with a
  quoted / plain / explicit program name, each newer creation flag and
  STARTUPINFO flag, and reports the exit code or the error.
- **`TLTEST.EXE`** (`src/test/tltest.c`): the raw `NtQuerySystemInformation`
  process records (this process, a child, the values to look for), Toolhelp
  and PSAPI from the system or from a given REXSHIM.DLL.
- **The empty `Policies` registry keys** (`src/setup/rexsetup.c`,
  `rexunins.c`). `HKLM\SOFTWARE\Policies` and `HKCU\Software\Policies`
  exist on every Windows since 2000 and programs open them without
  expecting a failure - Firefox logged "Enterprise Policies: Unable to
  access registry" at every start on NT 3.1 and Windows 95. REXSETUP
  creates a missing one (`STDKEY` in UNINST.LOG); REXUNINS removes it again
  if it is still empty.
- **`HITEST.EXE`** (`src/test/hitest.c`): makes one of two sections
  inheritable with `SetHandleInformation`, starts a child with the handle
  values on its command line and reports what the child could map.
- **`DWTEST.EXE`** (`src/test/dwtest.c`): DirectWrite probe - families of
  the system font collection, glyph metrics, rasterised text as character
  art; works through vtable slots, so it builds with Open Watcom.
- **`tools/vmtest.py --memsave SEC:ADDR:SIZE:FILE`**: saves guest virtual
  memory (QMP `memsave`), retried every second until the address is mapped -
  for the stack and module headers of a program that sits in a Windows 9x
  crash dialog.
- **`DrawText` with the Windows 95 format bits** (`src/shim/shimapi22.c`).
  NT 3.1's `DrawText` fails the whole call (`ERROR_INVALID_FLAGS`) when a bit
  above 0xFFFF is set - `DT_MODIFYSTRING`, `DT_WORD_ELLIPSIS`,
  `DT_RTLREADING`, ... - and ignores `DT_END_ELLIPSIS`, `DT_PATH_ELLIPSIS`
  and `DT_EDITCONTROL`. A report-mode list view therefore drew **no labels at
  all** (UltraISO's file lists were icons without names). REXSHIM now lays
  such text out itself - line breaks, word wrap, the three kinds of
  ellipsis, the last-visible-line rule, hidden / underline-only prefixes,
  the modified string, `DrawTextEx`'s `uiLengthDrawn` - and gives each
  finished line to the system as plain single-line text. `DrawTextA/W` and
  `DrawTextExA/W` are bound to REXSHIM where the host refuses the new bits
  (probed, not taken from a version number). The rules are NT 4.0's:
  `TXTEST.EXE` draws 7711 cases (11 texts x 9 rectangles x 61 formats,
  W / A / Ex) through the host and through REXSHIM and compares pixels,
  return value, calculated rectangle, modified string and drawn length -
  on NT 4.0 all agree except 13, every one right-aligned wrapped text with
  `DT_END_ELLIPSIS`.
- **`WM_NOTIFYFORMAT`** (`shimapi22.c`): `DefWindowProc` of NT 3.x answers 0
  where Windows 95 / NT 4.0 say "ANSI" or "Unicode". A control that asks
  again (`NF_REQUERY`) then sent its notifications in the wrong character
  set. `SendMessageA/W` are bound to REXSHIM on NT 3.x and supply the answer
  for windows that leave the message unanswered.
- **`SystemParametersInfo`** (`src/shim/shimapi23.c`). Measured on NT 3.1
  (`SPITEST.EXE`): every query after 0x24 fails with
  `ERROR_INVALID_SPI_VALUE` - `SPI_GETNONCLIENTMETRICS`, `SPI_GETWORKAREA`,
  `SPI_GETICONMETRICS`, wheel / hover / menu timings, the 0x1000 and 0x2000
  ranges - and `SPI_GETICONTITLELOGFONT` with a size of 0 (the way the
  ReactOS common controls ask) "succeeds" after four bytes, which gave every
  list view a font of random width. REXSHIM asks the system first and
  answers a failed query from what the system has: fonts from the system
  font and the icon title font, sizes from `GetSystemMetrics`, the screen as
  work area, absent features reported as off, documented defaults for
  timings; a Vista-size `NONCLIENTMETRICS` is retried in the older size.
  Bound on every system before Vista (those that do not know
  `SPI_GETCLIENTAREAANIMATION`). Unknown *settings* still fail.
- **Icons in any size without `DrawIconEx`** (`shimapi12.c`): on NT 3.1 /
  3.5 `DrawIconEx` drew the icon unscaled and `CopyImage` could not resize,
  so a 16 x 16 image list showed the top left quarter of each 32 x 32 icon.
  Both now work from the icon's mask and colour bitmaps (`DI_MASK`,
  `DI_IMAGE`, `DI_DEFAULTSIZE`, flicker-free brush, monochrome icons).
- **OLE Automation types without OLEAUT32** (`src/shim/shimapi21.c`):
  `SafeArray*` (create, vectors, lock, access, element get / put, redim,
  copy), `SysReAllocString(Len)`, `VariantCopyInd`,
  `VariantTimeToSystemTime`, `VariantChangeType(Ex)` for numbers, booleans
  and strings; **`SHFileOperationA/W` without Explorer** (copy, move,
  rename, delete, wildcards, name lists, confirmations); `ExtractIconExA`;
  the `OleUI*` dialogs answer "dialog failed".
- **Imports by ordinal from DLLs the host lacks** (`tools/mkords.py` ->
  `include/rexords.h`): Delphi and C++Builder programs import OLEAUT32 by
  ordinal. 365 ordinals of oleaut32, oledlg, shlwapi and olepro32, read from
  the real export tables, are turned into imports by name when the DLL is
  repointed at REXSHIM; an unknown ordinal becomes an unresolvable name
  instead of binding to whatever REXSHIM has at that number.
- **`LoadLibrary` stand-ins** (REXCORE, `include/rexdlls.h`):
  `LoadLibrary(Ex)A/W` of a DLL the host lacks loads its stand-in -
  `api-ms-win-crt-*` -> the app-local ucrtbase (also with a full path, as
  Firefox's XPCOM glue asks), other API sets -> KERNEL32, the DLLs of the
  missing / alternative lists -> REXSHIM. ReactOS's comctl32 delay-loads
  uxtheme this way. Failed loads appear in the `REX_TRACE` log.
- **Windows 9x kernel stubs are not functions** (`src/shim/shimhost.h`,
  `rexhost.h`, REXCORE): KERNEL32 of 95 / 98 / ME exports many NT functions
  as "xor eax,eax / mov cl,n / jmp" stubs that only set
  `ERROR_CALL_NOT_IMPLEMENTED`. An import or a `GetProcAddress` that lands on
  one goes to REXSHIM where REXSHIM implements the name, and inside REXSHIM
  such an export counts as absent. `CreateIoCompletionPort`,
  `GetQueuedCompletionStatus` and `PostQueuedCompletionStatus` go to
  REXSHIM's user-mode ports together (Firefox: "Couldn't initialize the
  broker services" on Windows 95).
- **Packages**: `packages/IRFANV` (IrfanView 4.76), `packages/ULTRAISO`
  (UltraISO 9.7, trial). A program without an icon gets a plain window
  pictogram (`tools/mkappico.py`).
- **Guest probes** (`build/build.sh test`): `LVTEST.EXE` (list view labels
  through `LVN_GETDISPINFO`, virtual lists, `WM_NOTIFYFORMAT`, a `DrawText`
  flag probe), `TXTEST.EXE` (text layout, host vs. REXSHIM), `SPITEST.EXE`
  (which `SystemParametersInfo` queries the host answers, directly or
  through REXSHIM).
- **Tools**: `tools/vmctl.py click X Y W H` (absolute pointer),
  `tools/vmtest.py --gdb PORT`, `tools/stdrelay.py` (one relay process per
  guest connection for QEMU's `guestfwd=...-cmd:`), `tools/simrex.py` honours
  imports by ordinal.

- **Compatibility mode, per program and system-wide** (`src/common/rexosver.h`,
  REXCORE, REXSHIM `shimapi10.c`, REXCFG, REXSETUP). The
  Windows version a program is told it runs on can be chosen for one program
  (profile key `CompatMode=<key>`) and as a default for all of them
  (`REXCFG /G`, stored in `HKLM\SOFTWARE\RetroExtender`). One table lists
  every DOS-based Windows from 95 on (95, 95 OSR2, 98, 98 SE, ME) and every
  NT-based Windows from NT 3.1 to Windows 11 with the server editions
  (NT 3.1, 3.5, 3.51, 4.0, 2000, XP, XP x64, Server 2003, Vista, 2008, 7,
  2008 R2, 8, 2012, 8.1, 2012 R2, 10, Server 2016 / 2019 / 2022, 11,
  Server 2025). `GetVersion`, `GetVersionExA/W` (plain and extended
  structure: service pack, suite, product type, the DOS-based build word),
  `RtlGetVersion`, `VerifyVersionInfoA/W` and `GetProductInfo` all answer
  from the selected entry, whether imported or looked up with
  `GetProcAddress`; `VerifyVersionInfo`, `RtlGetVersion` and
  `GetProductInfo` joined the names REXCORE always takes over, so a mode can
  be changed after installation. `ForceCore` now defaults to 1.
  `SpoofVersion=maj.min[.build]` of older profiles is still read.
- **REXCFG**: `REXCFG <profile | program.exe>` edits one program, `REXCFG`
  or `REXCFG /G` the system-wide mode. REXSETUP adds a
  "<name> Compatibility" item to the Program Manager group (NT 3.x) and
  makes it the *Change* button of Add/Remove Programs (NT 4.0 / 9x and
  later). The dialogs are classic `DIALOG` templates (NT 3.x cannot read
  `DIALOGEX`), and saving keeps every profile line the dialog does not own.
- **Device-syntax paths `\\?\C:\...`** (`src/shim/shimapi26.c`,
  `src/uni/unidev.h`). Measured on NT 3.1: such a path fails with error 53
  after 3.5 seconds - the system looks for a server named "?". Firefox uses
  the prefix for everything under its profile's `storage` directory, so
  IndexedDB, the Cache API and localStorage did not work there (YouTube
  stopped at its placeholder page). On NT 3.x 27 path-taking file functions
  are bound to REXSHIM and get the prefix removed (`\\?\X:\` -> `X:\`,
  `\\?\UNC\server\share` -> `\\server\share`, anything else ->
  `\\.\`); `GetFullPathNameW` puts it back in front of its result.
  REXSHIM's own file calls go through the same wrappers. On Windows 9x
  REXUNI removes the prefix when it converts a path for the ANSI call.
- **`GetDiskFreeSpaceExA/W` for any directory** (`shimapi11.c`): the
  emulation passed the directory to `GetDiskFreeSpace`, which on NT 3.x and
  Windows 95 RTM takes a root only (`ERROR_INVALID_NAME`). The path is cut
  down to its root (`X:\`, `\\server\share\`); `GetDiskFreeSpaceExA` and
  `SHGetDiskFreeSpaceExA/W` are real functions now instead of "not
  available" stubs.
- **The screen as `\\\\.\\DISPLAY1`** (`shimapi12.c`, REXUNI). A program
  opens the device `GetMonitorInfo` names with `CreateDC(NULL, name, ...)`.
  Systems without multiple-monitor support (NT 3.x, NT 4.0, Windows 95 -
  where the name comes from REXSHIM's own `GetMonitorInfo`) know the screen
  as the driver "DISPLAY" only and fail the call. Firefox then registered no
  screen: `screen.width` 0, and every dialog or secondary window clamped to
  102 x 26 at (-102,-26) - created, "visible", and off the screen (found
  with `WINLIST.EXE`). A page whose script ran long enough for the
  "unresponsive script" dialog then waited for a dialog nobody could see
  (YouTube stopped at its placeholder page). `CreateDCA/W` and
  `CreateICA/W` are bound to REXSHIM on hosts without `GetMonitorInfo` and
  open the screen for these names.
- **A monitor's work area on NT 3.x** (`shimapi.c`): `GetMonitorInfoA` left
  `rcWork` unset where `SPI_GETWORKAREA` does not exist. REXSHIM's own
  `SystemParametersInfo` and path-taking file calls now go through its
  emulation layers (`shimhost.h`) like a program's.
- **`GetModuleHandleExW` takes its reference on Windows 9x**
  (`shimapi2.c`): it counted on `GetModuleFileNameW` / `LoadLibraryW`,
  stubs there. NSPR ends every thread with
  `FreeLibraryAndExitThread(nss3.dll)`; without the matching reference the
  second finished thread unloaded nss3.dll under the running ones (Firefox on
  Windows 95: "invalid page fault in module <unknown>", page tables showed
  the module's range unmapped). On Windows 9x REXSETUP also binds REXSHIM's
  own *W imports (about eighty) to REXUNI.
- **Windows 95's real Unicode text functions** (`src/uni/unidev.h`, REXUNI).
  The export tables of Windows 95 RTM show which *W functions are not
  stubs: `ExtTextOutW`, `TextOutW`, `GetTextExtentPointW`,
  `GetTextExtentPoint32W`, `GetCharWidthW`; `MessageBoxW`, `MessageBoxExW`,
  `wsprintfW`; the `FindResource` / `EnumResource` family,
  `GetCommandLineW`, `lstrlenW`. REXUNI converted text for the ANSI calls
  anyway - and with it the glyph-index strings (`ETO_GLYPH_INDEX`) Firefox
  draws all text with, which came out as nothing. The text functions now go
  to the system's own where they are real.
- **Layered windows before Windows 2000** (`src/shim/shimapi28.c`).
  `UpdateLayeredWindow` was answered "not implemented" on NT 3.x / 4.0 and
  Windows 9x, and every see-through popup of Firefox - menus, panels,
  permission doorhangers, tooltips - stayed an unpainted rectangle. REXSHIM
  now does the system's part: it keeps the picture the program hands over,
  takes the screen content behind the window while the window is not there
  (just before it is shown; for newly covered parts just before a move or
  resize - the window is subclassed for that), blends picture over backdrop
  (per-pixel premultiplied alpha, constant alpha, colour key, opaque) and
  draws the result, again after every `WM_PAINT`. The backdrop is a
  snapshot: what changes behind an open popup shows through its transparent
  parts only when it is next shown. `SetLayeredWindowAttributes` is not
  emulated.
- **`FillRect` with a system colour as brush** (`shimapi17.c`,
  `rexh_sysbrush()`): `(HBRUSH)(COLOR_xxx + 1)` is taken for a brush handle
  by NT 3.1's `FillRect` (its code: SelectObject, PatBlt, SelectObject), the
  selection fails and the DC's own brush - white - fills. Firefox paints its
  classic title bar that way: a white bar with the white caption text of the
  menu bar on it. The value is translated for every program now, including
  the colours a host lacks; hosts are probed at install time (NT 3.51 and
  later translate themselves: `cmp eax,19h`).
- **`ReadFile` / `WriteFile` with a NULL byte-count pointer**
  (`shimapi26.c`): allowed together with `OVERLAPPED` since NT 4.0 /
  Windows 2000; the KERNEL32 of NT 3.1, 3.5 and 3.51 stores a zero through
  the pointer first (`mov dword ptr [esi],0`, read from all three) and the
  program dies inside `ReadFile` (Firefox on a Stack Overflow page). Bound
  to REXSHIM on NT 3.x.
- **Byte-range locks and mapped views on Windows 9x** (`shimapi24.c`).
  Measured on 95 RTM (`FSTEST.EXE`): with bytes 120..127 of a file locked,
  reading the first page through a mapped view of that file faults; NT keeps
  locks and mappings apart. SQLite's shared-memory file has its lock bytes in
  the first mapped page, and Firefox died in its database code (exception
  C0000006 in NSS3.DLL) as soon as the positioned I/O above let it get that
  far. The emulated `LockFileEx` / `UnlockFileEx` now take their locks 2 GB
  away from the offsets asked for (offset XOR 0x80000000, one-to-one, so
  programs still exclude each other exactly).
- **"MS Shell Dlg" / "MS Shell Dlg 2"** (REXSETUP, REXUNINS): the two names
  are not fonts but entries of `HKLM\...\Windows NT\CurrentVersion\
  FontSubstitutes`, which programs read themselves (Firefox uses
  "MS Shell Dlg 2" for every button and field); NT 3.x / 4.0 and Windows 9x
  have no such entries. For a package that names `REX_UIFONT`, REXSETUP adds
  the missing ones (logged as `FONTSUB`; REXUNINS removes what is still its
  own).
- **Positioned `ReadFile` / `WriteFile` on Windows 9x** (`shimapi26.c`).
  The DOS-based Windows refuses an `OVERLAPPED` structure for disk files
  (`ERROR_INVALID_PARAMETER`); NT programs use it on ordinary handles to say
  where to read or write - SQLite does every page access that way, and each
  of Firefox's databases failed with "disk I/O error" ("The bookmarks and
  history system will not be functional"). For disk files REXSHIM sets the
  position and makes the call without the structure, both under one lock,
  with NT's results (byte count in `InternalHigh`, `ERROR_HANDLE_EOF` for a
  read at the end of the file).
- **REXUNI: the buffer-size rules of the path functions** (`rexuni.c`).
  `GetFullPathNameW(name, 0, NULL, NULL)` - "how large a buffer?" -
  answered 0, the error value; SQLite asks exactly that before every open.
  `GetFullPathNameW`, `GetCurrentDirectoryW`, `GetTempPathW`,
  `GetEnvironmentVariableW`, `ExpandEnvironmentStringsW` and
  `GetModuleFileNameW` now follow the system's rules for too small a buffer.
  `CreateFileW` drops `FILE_SHARE_DELETE`, which Windows 9x rejects
  (measured on 95 RTM).
- **File handles on the emulated I/O completion ports of NT 3.1**
  (`shimapi11.c`, `shimapi26.c`). The user-mode ports took posted packets
  only; associating a file handle "succeeded" and nothing ever arrived - a
  page that touched Web Audio waited for Firefox's audio pipes for ever
  (Stack Overflow's challenge page). Now `ReadFile`, `WriteFile` and
  `ConnectNamedPipe` on an associated handle run with an event of REXSHIM's
  own, and a watcher thread queues a packet for every finished operation
  (byte count, key, and for a failed one the error - `GetQueuedCompletionStatus`
  then answers FALSE with the OVERLAPPED, as a real port does); operations
  that finish at once queue their packet too; `CloseHandle` ends an
  association and closes a port. On Windows 9x, which has no overlapped file
  I/O, the association now fails with `ERROR_CALL_NOT_IMPLEMENTED` instead
  of pretending.
- **Fonts from memory** (`shimapi27.c`): `AddFontMemResourceEx` /
  `RemoveFontMemResourceEx` on hosts before Windows 2000 - the block goes to
  a file in the temporary directory and through `AddFontResource`; removed
  and deleted again on `RemoveFontMemResourceEx` and at process end. Web
  fonts and icon fonts of pages load with it. TrueType outlines only (those
  systems cannot rasterise "OTTO" fonts; the program falls back as it does
  for any rejected font), and the font is visible to other programs while
  loaded. Files get names of REXSHIM's own (the number `GetTempFileName`
  hands out can belong to a font that is still loaded), and files left by a
  program that ended abnormally are removed at the next use.
- **`REX_UIFONT`** (`shimapi23.c`): the menu / caption / message fonts of
  NT 3.x / 4.0 and Windows 9x are raster fonts, which outline-only text
  engines cannot use (Firefox drew its menus in a bold serif fallback). With
  `Env=REX_UIFONT=Arial` in a profile, raster faces in the answers to
  `SPI_GETNONCLIENTMETRICS`, `SPI_GETICONMETRICS` and
  `SPI_GETICONTITLELOGFONT` are replaced by that face; size and weight stay
  the system's. The FF115 and MYPAL packages set it.
- **FF115 / MYPAL prefs**: `browser.tabs.remote.useCrossOriginOpenerPolicy`
  and `...useCrossOriginEmbedderPolicy` off. In one-process mode a page that
  asks for cross-origin isolation (WhatsApp Web) ended Firefox with
  `MOZ_CRASH("CanSet failed for field(s): OpenerPolicy")`.
- **World transforms on Windows 95 / 98 / ME** (`src/shim/shimapi27.c`).
  `SetWorldTransform`, `GetWorldTransform` and `ModifyWorldTransform` are
  stubs in the DOS-based GDI. Skia's GDI glyph rasteriser moves every glyph
  into its bitmap with a world transform, so of each line of Firefox text
  only the descenders appeared. On those hosts the transform is kept per DC:
  translation and scaling become the window / viewport mapping (so every
  drawing call follows), the previous mapping returns with the identity
  transform; under a rotating or shearing transform glyph-index text is
  drawn from `GetGlyphOutline` bitmaps made with the same matrix
  (`RexXformText`, called by REXUNI's `ExtTextOutW`). Other drawing is not
  rotated.
- **`REXFONTS`: fonts a package brings** (`shimapi27.c`,
  `tools/mkpkg.py --fonts`, `tools/fetchpacks.sh`, `tools/ttcsplit.py`).
  The fonts of NT 3.x / 4.0 and Windows 9x stop at Western text; a browser
  on today's web drew boxes for everything else (and for characters such as
  the ellipsis in Firefox's own pages on NT 3.1). TrueType files in a
  folder `REXFONTS` next to REXSHIM.DLL are added to the session's font
  table while a program of the package runs and removed when it ends -
  nothing is installed into the system. `fetchpacks.sh` builds
  `runtime/fonts/` from the upstream releases: DejaVu Sans / Bold / Mono,
  GNU FreeSerif and WenQuanYi Zen Hei (split out of its collection by
  `ttcsplit.py`), with their licence texts. Not used on Windows 2000 and
  later.
- **Process and thread times, shutdown order on Windows 9x**
  (`shimapi24.c`): `GetProcessTimes` / `GetThreadTimes` for the calling
  process and thread give the start time and zero CPU time (the DOS-based
  kernel keeps no such account; nothing is invented), other handles fail as
  before; `Set/GetProcessShutdownParameters` keep and return the values.
- **psapi under its own names, more shlwapi** (`exports.txt`,
  `shimapi11.c`): `EnumProcessModules`, `EnumProcesses`,
  `GetModuleFileNameExW`, `GetMappedFileNameA/W`,
  `GetProcessImageFileNameA/W`, `QueryWorkingSet(Ex)`, `EmptyWorkingSet`,
  `GetPerformanceInfo` (so far only as `K32...`); `PathGetDriveNumberA/W`,
  `PathIsRelativeA/W`, `PathSearchAndQualifyW`, `SHStrDupA/W`.
- **Package `packages/MYPAL`** (Mypal 78.0.2, Feodor2's Firefox 78 for
  Windows XP).
- **Guest probe `WINLIST.EXE`**: every top-level window with owner, state,
  styles, rectangle, class and title.
- **Networking on the NT 3.1 guest** (`tools/vmctl.py media`,
  `tools/ntdetisa.py`, `NETTEST.EXE`, `docs/NT31-NOTES.md`): TCP/IP and the
  RLTKLANT adapter driver (github.com/ages2001/RLTKLANT) installed from the
  user's Windows NT 3.1 media; Firefox 115 reaches the real internet over
  HTTPS through the build machine's proxy. See *Validated*.
- **Guest probes**: `NETTEST.EXE` (Winsock 1.1: own address, one HTTP request
  through a proxy), `VERTEST.EXE` (every version query a program can make,
  for checking a compatibility mode), `FONTTEST.EXE` (`GetFontData` answers,
  one font from two files, UTF-8 conversion), `FSTEST.EXE` (the file calls a
  database library makes, ANSI and Unicode, each with result and error),
  `SELTEST.EXE` (how many sockets `select` watches).
- `tools/vmtest.py --put` creates the folders of its target (files can be
  placed before the package is installed).

#### .NET, WPF, Windows Installer

- .NET: the CLR 2.0 (2.0.50727.3053) runs console and Windows Forms programs
  on Windows NT 3.1 (menus, tool and status strips, tab control, list and tree
  views with images).
- Microsoft's original .NET Framework 2.0 SP1 setup starts and installs on NT
  3.1 (in work - to be verified to its end).
- Windows Installer version 4.5 (ReactOS's msi.dll) stands where a program
  looks for it: a file of the system folder that is not there, but among
  RetroExtender's runtime DLLs, is read from there (version, attributes,
  contents).
- Runtime DLLs a program asks for at run time (LoadLibrary, delay load) come
  from `RT\` in RetroExtender's folder, prepared once for all programs.
- Program descriptions: `Match=<file>[:<text>]` recognises a setup by a file
  beside it.
- The version values in the registry (CSDVersion, CurrentVersion,
  CurrentBuildNumber, ProductName ...) follow the compatibility mode, as
  GetVersion does.
- SETUPAPI: 27 functions that read INF files (checked against Wine's on 4
  files, 17469 fields: no difference).
- Waitable timers, context help ids, EnumUILanguages; code pages CP_THREAD_ACP
  and CP_SYMBOL; windowscodecs (picture decoders) as a runtime DLL.

#### Office

- Office 2007's original Setup runs on Windows NT 3.1 (in work): its COM
  servers, custom actions in a process of their own, version resources of
  newer files, service rights by name.
- COM servers a system lacks are registered from RetroExtender's own folder
  (MSXML 3); the proxies of OLE32 and OLEAUT32 where there is no OLE32 at all,
  so that calls between processes work.
- OpenGL 2.1 in software (OPENGL32.DLL and GLU32.DLL: Mesa 8.0.5 with
  RetroExtender's own Windows side and REXDX's rasteriser) for programs that
  use it on systems without it, such as Windows NT 3.1.
- HLINK.DLL (ReactOS) for programs that import it on systems without it.
- The Marlett font for NT 3.x: arrows and check marks that programs draw as
  letters.
- ProgramFiles, CommonProgramFiles, APPDATA, ALLUSERSPROFILE, PUBLIC ... in a
  program's environment before Windows 2000.
- Regional formats before Windows NT 3.5: GetNumberFormat, GetCurrencyFormat
  (rounded, grouped, signs), EnumDateFormats, EnumTimeFormats, calendars,
  SetLocaleInfo.
- ReadFileScatter / WriteFileGather, SHBindToParent, GetCharacterPlacement and
  other small functions.
- NT 3.1: long file names also for fonts, metafiles, sounds, MCI, help files,
  file security, change notifications and SearchPath.
- REXLDR.COM: REXLDR for a command prompt - `rexldr program.exe` there keeps
  the console, so that the output of a console program is seen (REXLDR.EXE is
  a windowed program and hands no console on).
- PageSetupDlg (margins, paper, orientation), timer queues
  (CreateTimerQueueTimer ...), GetMenuItemRect, MenuItemFromPoint, private
  data of the LSA and other functions current programs ask for.
- FindNLSString, GetNLSVersion, IsValidLocaleName, GetCalendarInfoEx,
  EnumCalendarInfoExEx, EnumTimeFormatsEx, VerLanguageName from KERNEL32;
  year-and-month dates (DATE_YEARMONTH) before Windows 2000.
- MSVCRT.DLL built from Wine 11.0 for Windows NT 3.1 and later (1296
  functions, `tools/mkwine.sh`).
- The runtimes MFC42, MFC42U, MSVCP60, MSVCIRT, those of Visual C++ 2002 and
  2003 and MSVBVM50, from Microsoft's own packages.
- The API sets of Windows 7 and later (`api-ms-win-...`) by family instead of
  a list of names, and the DLLs Windows 7 split off (kernelbase, sechost,
  cryptsp, cryptbase).
- NT 3.1: the script engines of Internet Explorer 6 to 8 (JScript, VBScript).
- NT 3.1: network components (INetCfg: install, find and remove a driver from
  its INF file), SetupCopyOEMInf, functions of OLEPRO32.
- EnumSystemLocales, also the W and Ex forms, lists every locale the system
  has data for.
- SHCreateFileExtractIcon, SHCreateShellItem, SetDefaultPrinter,
  NetGetJoinInformation, DsGetDcName, DsMakeSpn. T2EMBED, NTDSAPI, ACTIVEDS,
  RASDLG, RTUTILS, SNMPAPI, SFC, RASAPI32 and MPRAPI can be loaded where the
  system has none; what cannot be done there is said with each function's own
  error.
- Displays of 16 and 256 colours on NT 3.1: pictures, DIB sections and
  AlphaBlend no longer go pixel by pixel through CSRSS (about ten times
  faster). What a program draws on a 16, 24 or 32-bit DIB section is exactly
  what later systems give: fills, gradients, pictures, copies, blends.
- The first start of a program in a new folder is much quicker: the ReactOS
  runtime DLLs are patched once and then copied (NT 3.1: 0.2 instead of 17
  seconds).
- NT 3.1: drawing on DIB sections compares sixteen bytes at a time instead of
  one.

#### Windows programs on NT 3.x

- Dialogs of programs made for Windows 4.0 or later are grey on NT 3.x as on
  Windows 95; labels, check boxes, read-only and disabled fields with them.
- Icons keep their own size and their transparency on NT 3.1 (which makes
  every icon 32 x 32); small icons of lists, trees, toolbars and of the shell
  are the file's own small images.
- Characters a font does not have (bullets, dashes, Greek, Cyrillic, Chinese,
  ...) are taken from another font on NT 3.x.
- Pop-up menus higher than the screen are broken into columns; menu text in
  any script; TPM_RETURNCMD works on NT 3.x.
- Consolas, Cambria and other names of later fonts stay fixed-width or serif
  fonts on NT 3.x.
- Known programs are recognised by the program (file and product name), not by
  the folder they are in.
- Static controls: SS_ICON / SS_BITMAP resources, SS_NOTIFY, SS_CENTERIMAGE,
  ellipsis styles on NT 3.x.
- Programs: Rufus 4.16 (main window, settings, About, languages, log).
- Drop-down lists are as high as their entries need (up to 30, as with the
  common controls 6) and never higher than the screen on NT 3.x: a list higher
  than the screen was not shown at all.
- Disks and drives are found through the device interface functions
  (SetupDi...), and answer Windows 2000's / XP's disk control codes (device
  number, geometry and layout "Ex", length, storage properties with model and
  serial number).
- GetDiskFreeSpace takes NULL for the values that are not wanted on NT 3.x (it
  stored through them before).
- Error texts of COM / the shell (0x8000xxxx) are known on NT 3.x.
- Programs: BOOTICE 1.3.4 (disks, all tabs).
- Menus of ANSI programs (InsertMenuItemA, SetMenuItemInfoA) on NT 3.x: they
  were missing altogether.
- Menus with pictures (Delphi, C++Builder and others that draw their items)
  look as they should on NT 3.x: bar, submenus, shortcuts, widths.
- Page controls and tool bars of Delphi / C++Builder programs are painted on
  NT 3.x (WM_PAINT with a DC).
- Disabled toolbar buttons are grey instead of empty on displays of 16 and 256
  colours.
- The shell's icons programs take by number (folders, drives, My Computer,
  printer, ...) exist on NT 3.x.
- Programs that import SHELL32 names without A or W (SHBrowseForFolder ...)
  start on NT 3.x.
- Programs: UltraISO 9.76 (installer, menus, configuration).
- Open and Save dialogs come up for programs made for Windows 2000 and later
  on NT 3.x (they were refused); several chosen files, long names and the
  current folder come back as programs expect.
- Menus of a menu bar that are higher than the screen are broken into columns
  on NT 3.x.
- ShellExecute and CreateProcess take long names on NT 3.1's FAT drives, also
  as arguments of the system's own programs.
- GetPrivateProfileString keeps a default that lies in the output buffer
  (settings of some programs came back empty).
- Installers that look for the Visual C++ runtime (2008 to 2026) in the
  registry find RetroExtender's.
- Programs: IrfanView 4.76 (setup, pictures, settings).
- Open and Save dialogs on NT 3.x are those of Windows 95 and later (long
  names, list and details, "Look in", new folder, renaming) and take the
  program's own part (hook and template), as the preview of IrfanView.
- My Computer, drives and folders have their own pictures in lists and trees
  of the shell on NT 3.x.
- A control told of a new style with SetWindowLong hears of it
  (WM_STYLECHANGED) on NT 3.1 and 3.5: lists change from "List" to "Details".
- Drop-down lists are no longer higher than their items on NT 3.x; Esc closes
  the open list, not the dialog.
- Owner-drawn buttons stand on their window's colour on NT 3.x (links in
  installers stood on a grey strip).
- Dialogs of programs made for Windows 4.0 or later have the size they have on
  Windows 95 on NT 3.x (they were a sixth too wide), MapDialogRect answers to
  match.
- Check boxes, radio buttons, group boxes and read-only fields take the
  colours a program gives its labels on NT 3.x.
- Light greys and other colours close to one of the display's are plain
  instead of dotted on displays of 16 and 256 colours (NT 3.x).
- LoadImage: LR_LOADTRANSPARENT, LR_LOADMAP3DCOLORS, LR_MONOCHROME, a size for
  bitmaps, real DIB sections (NT 3.x).
- Dialogs with an extended menu (MENUEX) or extended styles of Windows 95 come
  up on NT 3.x.
- Control Panel items of later programs (*.CPL in the system folder) work in
  the Control Panel of NT 3.x: it showed "msvcrt.dll could not be found" each
  time.  "rundll32 shell32.dll,Control_RunDLL file.cpl" works there too.
- A setup program stays in front when it makes its Program Manager group.
- Programs: Winamp 5.92 (setup), ImDisk's Control Panel item.
- Windows of later programs move and get their size on NT 3.1 again:
  SetWindowPos refused every call with one of the flags that came after it
  (skinned programs stayed at the size they were created with).
- QueueUserAPC, and waitable timers with a completion routine, on NT 3.1 and
  3.5: threads that wait get the calls other threads send them (Winamp waited
  for ever when it was closed).
- DIB sections of 1, 4 and 8 bits: no write past a short colour table (a
  program's heap was damaged), the program's own colours in GetDIBits /
  SetDIBits; drawing in sections keeps to clip regions of any shape and is
  faster (NT 3.x).
- Menu items keep their text when a program draws them itself (skinned menus
  came up without words on NT 3.x).
- RetroExtender's own folder _REX is not shown to programs that search their
  folders; one of them prepared itself for ever.
- Folders given to SetDllDirectory are searched, and DLLs a plug-in takes from
  there are prepared.
- A search in a folder on NT 3.1's FAT drives gives each file once, also when
  it is written anew meanwhile.
- LoadImage without a size gives an icon's image that suits the display.
- Objects protected with the integrity labels of Windows Vista can be created
  on NT 3.x.
- New tools: THRSTK (where the threads of a running process stand), PALTEST,
  POSTEST, APCTEST.
- Programs: Winamp 5.92 (main window with its skins).
- Number fields and other controls that a program places itself in a dialog
  keep their place, the arrows beside a number field stand inside it (NT 3.x).
- Pictures in dialogs that a program puts there itself are drawn in full, with
  their transparency for programs that use the common controls of Windows XP
  (NT 3.x: they were black or missing).
- Programs with long file names that are started by their bare name
  ("uninstall.exe") are found and prepared on NT 3.1.
- A program started while another one is being loaded no longer waits for ever
  (a lookup in RetroExtender took the system loader's lock).
- Properties of windows (SetProp / GetProp) with names given as text are found
  again on NT 3.x, and programs that replace a window's procedure get their
  own one back when they ask for it (programs made with Lazarus ended with an
  error).
- Progress bars have a frame on NT 3.x.
- Programs: WinRAR 7.01 (setup, all menus, settings, archives), PeaZip 11.5.0
  (setup).

#### Games and DirectX

- **REXDX.DLL: DirectX for systems without it** (NT 3.1 - 4.0, 95 without
  DirectX): Direct3D 9 with a software rasteriser (vertex and index buffers,
  fixed-function transform, lighting and fog, texture stages, mip maps, DXT
  textures, alpha test and blending, z and stencil, viewport and scissor,
  render targets, additional swap chains, state blocks) and DirectSound 1 / 8
  mixed onto waveOut (notifications, duplicates, volume, pan, frequency). What
  it does not have - shaders, volume textures, multisampling, 3D sound,
  effects, recording - it reports as absent.  The picture reaches displays of
  16, 256, 32768, 65536 and 16.7 million colours, 1:1 or scaled to a window
  that covers the screen; on 16 colours it is mixed by light from the colours
  the driver really shows.  Tests: D9TEST (24 scenes, compared with Wine by
  tools/dxcmp.py), DSTEST (recording measured by tools/sndcmp.py), SHWTEST,
  DXBENCH.
- **REXDX.DLL, the rest of DirectX**: DirectDraw 1 to 7 (surfaces, blits with
  scaling, mirroring, colour keys and clip lists, flipping, palettes, display
  modes shown scaled in a window over the screen), Direct3D 2 to 7 and 8 on
  the same rasteriser, palettes of any number, DirectInput 1 to 8 (keyboard,
  mouse, joysticks with hat, sliders, ranges, dead zone; buffered, immediate,
  with events, exclusive), DirectSound 3D buffers and listener (distance,
  side, cone, Doppler), DirectSound's I3DL2 reverb as a media object, the
  DirectX classes for CoCreateInstance.  DirectPlay and DirectMusic objects
  can be made; there is nothing behind them, and they say so.  Not there, and
  reported so: vertex and pixel shaders, volume textures, multisampling, force
  feedback, the other sound effects, recording.
- Textures in space are drawn in one loop (hidden points fetch nothing), films
  and menus without checking every point; on 16-colour screens dark colours
  keep their brightness.
- joyGetPosEx on Windows NT 3.1 / 3.5, and joyGetDevCaps with the structure of
  Windows 95 on every NT 3.x (the system copied its stack into it).
- Buttons with pictures (BS_BITMAP, BS_ICON, BM_SETIMAGE) and BS_PUSHLIKE on
  Windows NT 3.x, which drew nothing for them; DrawState complete.
- Tools: D8TEST, DDWTEST, DITEST (with a made-up joystick), DSTEST 3d and fx,
  BTNTEST, WINLIST -N; tools/dxspy.py names the calls of a DirectX trace
  (REX_DXAPI), tools/dxcheck.py compares REXDX's method tables with the
  headers.
- **MP3 in the Audio Compression Manager** (NT 3.1, and beside an ACM without
  an MP3 driver): WAVE_FORMAT_MPEGLAYER3 to PCM of any rate; the decoder is
  libmad 0.15.1b (Copyright (C) 2000-2004 Underbit Technologies, Inc., GPL 2
  or later, src/shim/mad).  No encoder.  Test: MP3TEST.
- Programs with hundreds of MB of data behind them (self-extracting games) are
  prepared without reading them into memory, with a progress window, and
  renewed in place when REX is newer.
- Mario Forever World CH (Multimedia Fusion 2, Direct3D 9) runs on Windows NT
  3.1 in 16 colours with music and sound.

#### Multimedia

- **DirectShow** for Windows versions that have none (NT 3.x, NT 4.0, 95):
  films and music in MPEG-1/2/4, AVI, WMV/ASF, MP4/MOV, Matroska/WebM, FLV,
  Ogg, MP3, WAV, WMA, AAC, FLAC and more play in programs that use
  quartz.dll's filter graph. QUARTZ, DEVENUM and MSDMO come from Wine 11.0,
  file formats and codecs from FFmpeg 7.1.3 (LGPL parts) in the new
  REXMEDIA.DLL. They are registered the first time a program asks for them; a
  system with its own DirectShow keeps it, and filters a program installs
  itself take part.
- `tools/mkmedia.sh` builds REXMEDIA.DLL, `tools/mkwine.sh` Wine's COM
  modules; test program GRTEST.
- **Windows Media Format** (WMVCORE.DLL: IWMSyncReader, IWMReader) for systems
  without it: programs that read WMA / WMV files themselves, such as a game
  with the player's own music. Protected files are refused.
- **Video for Windows and the ACM**: AVIFIL32, MSVFW32 (with MCIWnd, DrawDib,
  the common codecs from Cinepak to H.264) and MSACM32 (MP3, WMA, AAC, AC-3,
  MS and IMA ADPCM, G.711, GSM 6.10) for Windows NT 3.1, which has only an
  early MSVFW32 and no ACM or AVIFile at all.
- **MCI films and music**: "open film.mpg", MP3, WMA, MPEG-4 and more by the
  device "MPEGVideo" where the system has no driver for them (NT 3.x, NT 4.0),
  and AVI films the system's own AVI driver refuses; MCIWnd with play bar and
  menu.
- **The mixer functions** (mixerOpen, mixerGetLineInfo, mixerSetControlDetails
  ...) on Windows NT 3.1, on the volumes of the sound devices.
- **MIDI streams** (midiStreamOpen, midiStreamOut ...) on Windows NT 3.1 and
  3.5: the usual way of games for their music.
- DirectShow: single pictures (IVideoFrameStep).
- Test programs WMTEST, VFWTEST, MCITEST, MIXTEST and DWPTEST.

#### Network

- **REXNET.DLL**: WinINet, WinHTTP, URLMON, SChannel / SSPI, CRYPT32,
  WINTRUST, BCRYPT and the CryptoAPI for systems without them (Wine 11.0 on
  mbed TLS 3.6.8, TLS 1.2 and 1.3, Mozilla's root certificates;
  `tools/mknet.sh`, docs/NETWORK.md). Seen on NT 3.1: pages over HTTPS through
  WinINet and WinHTTP; expired, wrong-name and self-signed certificates
  refused with Windows' error numbers.
- **Winsock 2 on Winsock 1.1** (`shimapi183.c`): network events, overlapped
  operations with events and completion ports, ConnectEx / AcceptEx, WSAPoll,
  receive time-outs, MSG_WAITALL. WS2TEST: 62 checks right on NT 3.1.
- The patcher's table of DLL renames held 64 entries and dropped later ones
  without a word: 128 now.
- `stdrelay.py`: `REX_RELAY_DUMP` keeps the bytes of each connection.
- REXRUND (the RUNDLL32 / REGSVR32 stand-in) keeps its stack when it calls an
  entry point that takes no parameters (Notepad++'s installer ended in an
  access violation).
- Dialogs on NT 3.x: a page (DS_CONTROL) has no title bar; WM_GETFONT answers
  the template's font in its own weight instead of NT 3.1's bold one, so pages
  that NSIS plug-ins build look right.
- INI files with long names on NT 3.1's FAT drives (NSIS's `ioSpecial.ini`:
  the first and the last page of installers were missing).
- "explorer.exe <file>" on systems without Explorer finds files with long
  names.
- `shimapi184.c`: GetPrivateProfileSectionNames, GetPrivateProfileStruct,
  WritePrivateProfileStruct.
- REXNET: private keys of PFX files, proxy passwords for WinINet and WinHTTP,
  tunnels answered with something else than 200.
- A program started from its own icon after RetroExtender was updated is
  brought up to date first (an old REXSHIM.DLL beside it met newly prepared
  plug-ins: "Entry Point Not Found").
- Common controls: GetWindowSubclass with a NULL reference pointer
  (Notepad++'s Plugins Admin ended in an access violation).
- `shimapi185.c`: wsprintf with %p, %I64d / %I64u / %I64x and NULL strings on
  systems before Windows 2000.
- Runtime DLLs with long names that a program brings along are found on NT
  3.1's FAT drives; API-set DLLs are left out of that rule.
- `shimapi186.c`: GetVolumeInformationByHandleW. `shimapi187.c`: texts of
  buttons, labels and window titles whose characters the system's bitmap fonts
  lack (the one-character ellipsis of "Browse..." was a black bar).
- The user's folders (desktop, start menu, documents ...) are always there
  when a program asks for them.
- `shimapi188.c`: window properties named by a global atom do not collide with
  those named by a string on NT 3.x (Firefox ended without a word).
- Preparing a very large DLL (Firefox's XUL.DLL, 117 MB) is waited for as long
  as it takes.
- Files that need no preparation are remembered on NT 3.x too: a browser
  process starts within 2 s instead of 35.
- REXNET: the WinINet option by which newer programs ask for the proxy
  settings (INTERNET_PER_CONN_FLAGS_UI).
- On NT 3.x a process that a program starts of itself (browser processes)
  comes first until it is connected to its parent.
- `shimapi189.c`: GetClipBox of a window that reaches over the edge of the
  screen (Firefox maximized: the window was drawn 4 rows too high now and
  then).
- API-set DLLs that a program brings along are answered with the DLL they
  stand for on NT 3.1 (Firefox: "Couldn't load XPCOM").
- **Every DLL of a program gets a load address of its own when REXLDR prepares
  it** (until now only for programs of RetroExtender's own packages). Before
  Windows Vista a DLL whose address is taken is rewritten in memory by every
  process: Firefox 115's XUL.DLL took 27 seconds and 100 MB in each. Firefox's
  processes start in 1.5 seconds on NT 3.1 now.
- `shimapi190.c`: ping (IcmpCreateFile, IcmpSendEcho, IcmpSendEcho2,
  IcmpParseReplies) also on NT 3.1's own TCP/IP, TransmitFile.
- Displays of 16 and 256 colours: nearly grey pixels stay grey (smoothed text
  had coloured dots at its edges).
- Displays of 16 and 256 colours: programs that draw their own pictures
  (browsers, Qt, SDL) get the colour that looks most alike; Google's blue was
  light cyan, its green teal.
- Electron programs are recognised when their own installer puts them there,
  and get the start switches old systems need.
- Pings from several threads at once on NT 3.1 (each request to the stream
  driver has an event of its own).
- Imports by number: the table of REXSHIM's stand-in DLLs is made from the
  export tables of the real systems (704 numbers, 367 before; UXTHEME 47,
  OLEAUT32's 64-bit integers, MSI). Pale Moon: "Couldn't load XPCOM".
- A setup program stays in front when its icons go into Program Manager.
- `shimapi191.c`: DsRoleGetPrimaryDomainInformation, NetGetAadJoinInformation.
- Bitmap fonts: glyph numbers are the codes of the font's code page before
  Windows 2000 (Pale Moon ended when its Preferences were opened).
- `shimapi192.c`: HKEY_CLASSES_ROOT with the user's own classes over the
  computer's (Windows 2000's way) on NT 3.x and 4.0; default programs
  (IApplicationAssociationRegistration); an address or a document is opened by
  the program registered for it where the system's shell knows none. Pale Moon
  sets itself as default browser and knows it.
- `shimapi193.c`: GetAddrInfoExW with cancelling, FreeAddrInfoExW, DirectWrite
  bound at load time, honest answers for wevtapi, ndfapi, tbs, d3d12, dcomp,
  winusb, bthprops, esent and power plans.
- `shimapi194.c`: named pipes with an integrity label, for local clients only,
  or the first of their name, before Windows Vista.
- PEB fields that Windows NT 3.1 leaves empty (the loader's lock) are filled
  for programs that read them themselves.
- A program is told at least the Windows version its own file asks for (10.0
  for Chromium 110 and later).
- Programs whose DLL is larger than 256 MB in memory (Chrome 159: 259 MB) load
  on Windows NT before XP: once it has an address of its own its relocation
  table is left out.
- Up to 256 DLL names per program can lead to RetroExtender's own (128
  before).
- `shimapi195.c`: RtlGetUnloadEventTrace(Ex) - Chromium's crash handler ended
  itself without it.
- `shimapi222.c`: a copy of a process or thread handle with rights only
  Windows Vista knows has no rights at all on NT 3.1 and is made with the
  older ones now (Chrome ended itself at its start).
- `shimapi96.c`: shared memory with an access list and no name keeps to it on
  Windows NT before 8 (Chromium's processes try it and end themselves
  otherwise).
- `shimapi196.c`: RegNotifyChangeKeyValue with REG_NOTIFY_THREAD_AGNOSTIC.
- Thread-local storage of DLLs loaded at run time on NT 3.x: their callbacks
  run exactly once (NT 3.1 sometimes called them as well, by what a block of
  memory held before); blocks are aligned as the DLL asks. Browser tabs that
  crashed now and then.
- After an update of RetroExtender a program's big files are renewed in
  seconds: only what changes is written (Chrome's 270 MB DLL: 13 minutes
  before, about half a minute now, on NT 3.1 in QEMU).
- REX_TRACE names who ended a process and its exit code.

#### Windows 95 / 98 / ME

- **A progress window for REXSETUP and REXLDR** (`src/common/rexprog.h`): what
  is done, the file, a bar. Until now nothing was on the screen while Setup
  copied or a program was prepared. Seen on Windows 95.
- **REXLDR /SETUP**, run at the end of RetroExtender's own Setup: the COM
  servers, the type libraries and the patched runtime DLLs are prepared there
  and not before the first window of the first program.
- REXSETUP: files copied from a CD do not stay read-only; a file that is in
  use is named, with Retry and Cancel; only the runtime DLLs that REXDW and
  REXNET need go into RetroExtender's own folder.
- **Import tables in sections without the WRITE flag** lost their bindings on
  Windows 9x when Windows threw the page out (Notepad++ 8.9.9.1 ended in
  KERNEL32). REXLDR makes them writable, as REXSETUP did.
- Windows 95 refuses DLLs with a TLS directory (error 1114): hidden from its
  loader, REXCORE does the storage.
- Critical sections filled in at compile time (every ReactOS and Wine DLL) on
  Windows 9x (`shimapi240.c`).
- The system's own OLE32, OLEAUT32 and RPCRT4 stay unless a file needs more.
- **REXUNI: the window layer anew** (`rexuni8.c`): every window procedure
  keeps its own text form. 7-Zip's address box showed a "?" before.
- REXUNI: the nine common dialogs (`rexuni9.c`; COMDLG32's *W functions are
  stubs on Windows 95).
- REXUNI: upper and lower case, character types and comparisons for all of
  Unicode (`rexuni10.c`, `tools/mkunitab.py`); LoadStringW from the resource
  itself; similar characters in menus and window texts for those the code page
  lacks.
- REX's own DLLs call working *W functions on Windows 9x (`rexwide9.h`).
- Icons with 32-bit or PNG images, bitmaps with V4 and V5 headers, the shell's
  icons in lists of REX's common controls (`shimapi241.c`) on Windows 9x and
  NT 4.0.
- Shell links on Windows 9x (IShellLinkW), and a link's target is prepared.
- Files in the temporary folder, on the desktop and in the Start menu are not
  Windows' own, though they lie in C:\WINDOWS on Windows 9x: they are prepared
  (`src/common/rexwdir.h`).
- `shimapi242.c`: HeapFree of NULL, and the NTDLL functions Windows 95 lacks
  that runtime DLLs import.
- The registry's version key of Windows NT under an NT compatibility mode on
  Windows 9x (Notepad++: "does not support your OS").
- Folders of the user on Windows 9x and NT 4.0: the shell's own, not
  C:\REXDATA.
- REXCORE gives up the 16-bit lock of Windows 9x while it waits for REXLDR.
- `docs/W9X-NOTES.md`: what was measured on Windows 95.
- **The file dialog object of Windows Vista** (IFileOpenDialog,
  IFileSaveDialog; `shimapi243.c`) anew over the classic dialog, for every
  system before Vista: the program's own controls (IFileDialogCustomize:
  buttons, check boxes, lists, radio buttons, edit fields, groups, menus), the
  events of the dialog and of the controls, labels, places, default extension,
  the overwrite question in the system's words, Close from an event,
  FOS_PICKFOLDERS with a folder tree. File > Open of Notepad++ 8.9.9.1 did
  nothing before.
- "Browse for Folder" as a tree on Windows 9x and NT 4.0, too.
- Icons with 32-bit images: alpha before Windows XP (`alpha41`), no black
  squares.
- **UNICOWS.DLL**: programs linked with the Microsoft Layer for Unicode find
  REXUNI under that name on Windows 9x (Everything 1.4 could not register its
  window class).
- **NTDLL.DLL for the systems based on DOS** (`shimapi244.c`, 156 functions):
  files, events, mutexes, semaphores, memory, threads, keys, strings, SIDs,
  access lists, bit maps, time, paths, modules. What such a system has not
  (tokens, security of files, extended attributes) is answered with "not
  supported".
- **Fonts of later systems on Windows 9x** (`src/uni/uniface.h`): "MS Shell
  Dlg 2", Tahoma, Segoe UI and others were drawn in the bold System font and
  made dialogs too wide.
- REXUNI: registry values of any length, REG_MULTI_SZ, size questions without
  a buffer; message boxes and DrawText of any length; EnumFontsW,
  GetEnhMetaFileDescriptionW; control messages write only what their mask
  names.
- REX_TRACE names windows, classes and dialogs that could not be made;
  REX_TRACE_WIN=1 every window with the module of its class.

### Fixed

- PeekMessage with the PM_QS_ flags (which kinds of messages are wanted): Windows NT 3.1 - 4.0
  and 95 refuse such a call, so that programs lost what they waited for. COM, .NET and Chromium
  use them.
- Two COM threads that call each other at the same time no longer sleep over each other's calls
  (stopping the debugger in Visual C# 2008 hung).
- RPCRT4: unions with their switch inside a structure are carried between threads and programs,
  and what a failed call leaves in its [out] parameters is cleared; CoGetCallerTID. Breakpoints
  of Visual C# 2008 were never reached: their place in the source is such a union.
- AlphaBlend of pictures of more than 64 KB on Windows NT 3.1 and displays of more than 256
  colours: the parts of the picture came in the wrong order (header of the lists at the bottom
  in Visual C# 2008).
- TransparentBlt of MSIMG32.DLL painted nothing on systems without GDI32's GdiTransparentBlt
  (edges and pictures with a transparent colour stayed unpainted).
- GradientFill: corners in any order, the last strip ends where it should, and triangles.
- Windows NT 3.1, FAT: GetCurrentDirectory and GetFullPathName answer with the long names of
  folders, so that a program does not know one file under two names.
- **Windows 95, 98, ME at 16 colours**: toolbar pictures and icons of 256 colours or more keep
  their greys (the system took white for light grey: Notepad++'s toolbar was pale, disabled
  buttons could hardly be seen). REXSHIM chooses the colour as on Windows NT.
- Windows 98: Notepad++ fell at its start (the system's own AlphaBlend reads in front of
  pictures stored from the top down; REXSHIM's is used now). 7-Zip's file list had no icons. CD
  Player of Windows 2000 starts (it asks for MCICDA.DLL, which is MCICDA.DRV here). Task Manager
  lists the programs: there is one window station and one desktop, functions that only say "not
  implemented" are recognised in a third form (SHELL32's Unicode functions).
- Windows NT 3.1: set-ups of InstallShield 6 (Java 1.3.1 and many programs of 1999 to 2003) run
  from start to end, and their uninstallers: calls between two threads through COM no longer
  stand still, a DLL that is let go hears of it without the system's loader lock, a program that
  deletes itself after it has run is started.
- Windows NT 3.1: the folder dialog takes a typed path while "My Computer" is selected.
- Windows NT 3.x: the separating line of wizard pages is an etched line, not a thick black one.
- Windows NT 3.x: OpenGL's pixel formats without a back buffer take GDI's drawing too, and the
  first program that asks for a pixel format gets RetroExtender's OpenGL (Java 1.3 had no
  windows).
- Runtime DLLs loaded while a program runs (OpenGL, DBGHELP) also work in programs that bring
  Visual C++ 6's MSVCRT.DLL along.
- Prepared copies of runtime DLLs are renewed when an update of RetroExtender brings a newer
  one.
- GetDIBits on Windows NT 3.1 takes bitmap headers that are longer than 40 bytes (the toolbar of
  DeSmuME was black).
- Visual Studio Code 1.83.1 on Windows NT 3.1: extensions install from a .vsix file and from the
  marketplace (seen with Dracula, Python, Pylance and Code Runner), the settings page works,
  language servers start
- Programs started without RetroExtender's own starter are no longer started twice after an
  update
- Electron programs do not ask "The window is not responding" any more while they load on a slow
  computer
- Windows NT 3.x: an environment variable that is there and empty is no longer reported as
  missing (Node.js worker threads, the debugger of Visual Studio Code)

- A COM call to an apartment whose thread has ended comes back with an error; it was waited for
  without end (Visual C# 2008 stopped answering). Visual C# 2008 builds a project and starts it
  with F5 on Windows NT 3.1.
- A window that RetroExtender shapes or makes see-through (SetWindowRgn, layered windows on
  systems without them) tells the program its own window procedure, and takes a new one behind
  it: Delphi programs free what they are told (HxD ended with an access violation).
- FillRect and FrameRect with the DC brush fill with the DC's colour, not with white; a new DC
  with an old handle begins with white and black.
- What the system's own window procedures draw into a memory DC (WM_ERASEBKGND, WM_PRINT ...) is
  kept (black band beside the tabs of Notepad++ on Windows NT 3.1).
- The set-up package names every runtime DLL in 8.3 form (XAUDIO27.DLL, XACTEN37.DLL).
- **Windows 95, 98, ME: more of Windows XP's own programs.** The colours of image lists are
  right (icons were black in the Registry Editor), pictures of disabled toolbar buttons are
  engraved, Unicode programs have sound, icons in the notification area and About boxes, the
  Character Map's letters are not cut (GetCharWidth32W) and it closes without a fault (REXSHIM's
  window subclassing keeps its own chain), Paint starts (CommandLineToArgvW), Task Manager finds
  the functions of NTDLL and the system's numbers (NtQuerySystemInformation: processor time,
  memory, number of processors).
- Hidden icons (NIF_STATE, NIS_HIDDEN) stay hidden in the notification area of Windows 95, 98
  and NT 4.0: Windows XP's Task Manager had twelve green pictures beside the clock.
- Functions imported by number from SHELL32 and SHLWAPI: on systems before Windows 2000 a number
  that is another function there is not called any more (245: SHTestTokenMembership in Windows
  2000, InternalExtractIconListW in Windows 98; Task Manager fell).
- Windows NT 3.x, 95, 98 and ME: a console program that is started without its console
  (CREATE_NO_WINDOW) shows its own windows (Java programs with a window, run from NetBeans).
- Window programs that write into a file or a pipe get it from REXLDR.COM too, and are waited
  for (the command line of Visual Studio Code)
- Windows NT 3.x, 95: programs built with libuv (Node.js, Electron) no longer wait for ever for
  data that has already come

- GetModuleFileName gives the long name on NT 3.1's FAT again (REXCORE's own answer for programs
  on a CD hid REXSHIM's): .NET's NGEN service took its version from the folder "V20~1.507" and
  found no service of that name, so no native images were made and every .NET program started
  slowly.
- A description's `Match=` finds a file with a long name on NT 3.1's FAT.
- GDI+ shapes drawn into a 32-bit buffer (a memory DC with a DIB section) appear on NT 3.1: they
  are clipped to a region of many rectangles, and pixels went back into the program's own bitmap
  through a single rectangle only (GPTEST's third row).
- GDI+ (Wine 11): text drawn from the glyphs' outlines has its underline and strike-out lines,
  and no grey edges where the system has no smooth fonts or the program asks for none (`.NET`
  LinkLabel).
- The true-colour view of a 16-colour display (batch 261) is not switched on for .NET programs:
  Windows Forms and WPF have their own way of drawing for few colours.
- **Certificates: a chain that ends at an unknown issuer is refused**
  (CertVerifyCertificateChainPolicy: base, Authenticode and SSL policies;
  `src/net/wine-net.patch`). Wine called such a "partial chain" good, so SChannel's own check
  and WinVerifyTrust accepted certificates and signatures of authorities nobody knows.
  CERT_E_CHAINING now, as Windows says.
- REXNET.DLL knows Microsoft's own root certificates and those of the companies that sold
  certificates for signing programs (VeriSign, Thawte, GlobalSign ...: 133, `tools/msroots.py`,
  taken from Microsoft's signed list); the latter count for signed programs and time stamps
  only, never for web servers. The set-up of the .NET Framework 4 stopped with 0x800B010B
  without them.
- Check boxes and radio buttons with BS_TOP / BS_BOTTOM have their box beside the text on NT
  3.x.
- A wizard whose pages have no title keeps the title its program gave it (set-up of the .NET
  Framework 4).
- Signatures: WinVerifyTrust knows Windows Installer packages (.msi, .msp, .mst), and compares
  the hash of cabinets, packages and of files named in a catalog with the file; before, a
  changed cabinet with a good signature passed.
- Windows NT 3.x: a program that shows a picture while it starts gets its next window to the
  front as well (it stayed behind Program Manager).
- Pictures of many colours loaded from a file or a resource (installers, wizards) are mixed
  whole on a display of 16 colours; smooth ones came out as patches.
- Description for the set-ups of .NET Framework 4.5 - 4.8 (packages/NETFX45); AppArgs of a
  description may begin with "/".
- Windows Installer: a failed or cancelled installation puts files, registry values and services
  back that were there before (they were removed with the package's own); error 1603 when a
  custom action's program fails.
- NT 3.1 on FAT: a program can import DLLs other products put into the system folder under long
  names (the C runtime of .NET 4).
- Windows NT 3.x: LoadStringW with a length of 0 gives the string's address (batch 343); the
  Windows Installer's own messages have their text.
- Windows Installer: a log (/l) has every message its mode asks for, also those a set-up program
  shows itself.
- Fixed: _vsnprintf / _vsnwprintf of REX's NTDLL functions: a text that fills the buffer exactly
  fits (n, no closing zero, as Windows'), %I64, %ll, %o, '+', '#', precision for numbers; a
  number that no longer fitted ended in an endless loop.
- Fixed: a DLL with a long name in the system folder (.NET 4's MSVCR100_CLR0400.dll) keeps its
  own functions: those with names REXSHIM has as well (_vsnwprintf, sprintf_s) no longer go to
  REXSHIM. .NET 4.0 could not put mscorlib into the assembly cache (0x8007007A).
- CreateThread / CreateRemoteThread with STACK_SIZE_PARAM_IS_A_RESERVATION before Windows 2000:
  the size is no longer committed at once when the program's header reserves as much anyway (a
  megabyte for each thread), and a larger stack keeps its guard page.
- SetThreadStackGuarantee also for stacks whose memory was given from the start, and for a new
  thread with the number of one that was ended from outside. .NET 4's finalizer thread never ran
  on Windows NT 3.1: NGEN waited for ever.
- Private namespaces before Windows Vista: CreateBoundaryDescriptor, AddSIDToBoundaryDescriptor,
  CreatePrivateNamespace, OpenPrivateNamespace, ClosePrivateNamespace; "alias\name" for mutexes,
  events, semaphores and file mappings. Probe NSTEST: 15 of 15 on NT 3.1.
- WerRegisterRuntimeExceptionModule / WerUnregisterRuntimeExceptionModule keep the registration.
  .NET 4 programs ended with "CLR error: 80070078" / "80004005" on Windows NT 3.1 without these
  two.
- Push buttons with a picture on NT 3.x: their edges are drawn again too (a caption wider than
  the button left points on them: the "Save" button of Microsoft's set-ups).
- A program on a floppy disk or another drive with less than 24 MB free is prepared as a copy in
  RetroExtender's folder, as on a CD ("REXCORE.DLL could not be found" before).
- The Windows Installer is a service (MSIServer) on systems that have none: .NET 4.8's set-up
  asks for it first. Seen on NT 3.1: started, listed, stopped with "net".
- REXLDR no longer crashes after it prepared a program as a copy (CD, floppy disk).
- A program file that another program keeps open is started from a prepared copy ("%1 is not a
  valid Windows NT application" before).
- Windows Installer: a file that cannot be read or written is named in the message and the log
  (errors 1309 and 1310), with "Retry".
- Windows NT 3.x: a program's next window comes to the front when the one before it was there
  (batch 345).
- Fixed (Windows NT 3.1): a program that loads and frees DLLs again and again (plug-ins, custom
  actions of a set-up) no longer vanishes without a word. NT 3.1 counted KERNEL32's users
  wrongly, five too few each time, and threw it out after about ten rounds; the DLLs a program
  starts with are now marked as loaded for good, as on every later NT. .NET 4.8's set-up ended
  with 0x80070643 because of it.
- Windows Installer's log names the real error code of a custom action, and its "Return value"
  lines have Windows Installer's own numbers (1 done, 2 cancelled, 3 failed).
- .NET Framework 4.5 - 4.8 on systems without a MSCOREE.DLL (it is part of Windows 7, their
  set-up does not bring it): RXMSCOR.DLL, written for this, is put into the system folder and
  registered as Windows 7 has it; REXUNINS takes it away. Package keys SystemDll and
  [SystemReg].
- Fixed (Windows NT 3.x): programs that use OLE's drag and drop took no files from File Manager
  any more since they get the runtime's OLE32.DLL (7-Zip).
- OLEAUT32, MSXML3 and CABINET of the runtime come from Wine 11 now (before: ReactOS 0.4.15).
- Fixed (serious): a service without a TEMP folder that loaded a DLL of the system folder made
  RetroExtender prepare Windows' own KERNEL32, USER32 and GDI32 in place; Windows NT 3.1 stopped
  at the next start ("STOP c0000221 Bad Image Checksum"). Files of the system folder are never
  taken for temporary ones.
- Fixed: DLLs of the runtime that were unloaded left an entry in NTDLL's list of critical
  sections' debugging data; the next one made in the process ended in an access violation
  (Windows NT 3.1; .NET 4.8's programs).
- .NET Framework 4.8 runs on Windows NT 3.1 (seen: set-up, C# / Visual Basic / JScript
  compilers, Windows Forms, WPF with 3D and XAML). For it: programs told a Windows before 8 find
  no COMBASE.DLL; the DPI awareness of a thread is kept and read back
  (GetThreadDpiAwarenessContext and nine relatives, batch 346); a DLL loaded by its long path is
  found by its name in a call with LOAD_LIBRARY_SEARCH_*; RGB9RAST.DLL is REXDX where Direct3D
  is.
- Fixed: a program that loaded and freed Direct3D (WPF's drawing thread does it at every try)
  ended in an access violation at the next message, REXSHIM called the DLL that had gone. DLLs
  of RetroExtender's that take the place of a system one stay loaded.
- OLE32, RPCRT4 and the server for running objects (RXRPCSS) come from Wine 11 now, with an
  object context for each apartment (IContextCallback) and the functions later systems have
  (before: ReactOS 0.4.15). Visual Studio's hosting process and debugger connect to each other
  with them.
- C++/CLI assemblies (CustomMarshalers.dll, System.Transactions ...) are prepared so that .NET's
  own loader accepts them: "DLL initialization routine failed (0x8007045A)" when a project was
  made in Visual C# 2008.
- Windows NT 3.1: GetTempPathW writes behind the caller's buffer; REXSHIM answers it (Visual C#
  2008: "Attempted to read or write protected memory").
- One copy of each runtime DLL in a process, also when parts of a program lie in several
  folders.
- A runtime DLL loaded from RetroExtender's folder of stand-ins tells its name in the system
  folder (MSXML6 finds its texts).
- Programs with common controls 6: a static control without a picture is filled with the ground
  of its window, one with a centred picture with the colour of the picture's corner, both as
  Windows XP does it (measured there).
- Window classes whose background is one of the later system colours (tool tips: COLOR_INFOBK +
  1) can be registered on systems without that colour (Windows NT 3.x to 2000, 95, 98, ME);
  RegisterClass failed with "invalid handle". Visual Studio's tip window and IntelliSense did
  not open.
- GetPrivateProfileStringW with a length of 0; long names in REXLDR's "Preparing ..." window.
- Windows 2000: Rufus 4.16 writes an image to a USB stick (seen: every sector compared), BOOTICE
  lists all disks.
- Windows 2000, and XP before SP3: signatures with SHA-256 are read and checked.
- Windows 2000 and XP: programs that ask for Segoe UI get Tahoma, not a bold font a quarter too
  wide.
- Windows 2000: pictures on toolbars of programs made for common controls 6; toolbars no longer
  lie over the buttons beside them.
- Windows NT 4.0: Rufus 4.16 writes an image to a USB stick with USBNT 1.3 (seen: every sector
  compared), BOOTICE lists all disks with their names.
- Windows NT 4.0: device interface names and volume names are opened; a volume without a drive
  letter stays in the list and gets a letter with SetVolumeMountPoint (NT 3.x too).
- Windows NT 3.x and 4.0: a copy of a registry key of the System process is refused; NT 4.0
  reported "tampering with your registered product type" when Rufus searched for programs that
  use a drive.
- Windows NT 4.0: ExtTextOut with ETO_NUMERICSLOCAL draws its text.
- Windows 95/98/ME: GetDlgItem finds labels numbered -1 (IDC_STATIC), as Windows NT does;
  dialogs that move or stretch them are laid out right (seen: Rufus's messages on Windows 98).
- Windows 98: Rufus 4.16 writes an image to a USB stick (seen: every sector compared), BOOTICE
  lists both disks.
- REXNET.DLL on Windows 98/ME: names for debuggers were written into the process heap; programs
  that used certificates or HTTPS could crash.
- REXNET.DLL no longer enters its own providers in the CryptoAPI of systems that have one, and
  takes out what it had entered.
- Windows 95/98/ME: reading or writing a file at a position (OVERLAPPED) sets the event of the
  structure.
- Programs with a comctl32 6 manifest get RetroExtender's controls from the first window on
  (Windows 95/98/ME, NT 4.0); the first one was the system's.
- Windows 95/98/ME: runtime DLLs were prepared without the thread-block rewrite when a program
  was prepared in place, and kept for other programs (Rufus crashed in OLE32). Programs are
  prepared once more.
- Windows 95/98/ME: CreateFileW gave device interface paths ("\\?\usbstor#disk...") to the
  system instead of REXSHIM.
- All systems: "ext-ms-win-ntuser-..." is USER32 and unknown extension sets are not there;
  today's C runtime shows its message boxes again (a failed assertion ended a program without a
  word).
- Windows 95/98/ME: SetWinEventHook's watcher asked slow windows for their titles with a time
  limit, which could crash the slow program in USER.EXE.
- Windows 98/ME: InitializeCriticalSectionAndSpinCount says that it worked; programs of today's
  Visual C++ took 98's random result for a failure and crashed at the start (seen: Rufus 4.16 on
  Windows 98 FE).
- All systems with RetroExtender's common controls: toolbars with CCS_NOPARENTALIGN keep their
  width instead of covering the controls beside them.
- Windows 95/98/ME: FormatMessageW puts wide text in for %1 (it showed the first letter).
- Windows 98 and NT 4.0: CRYPT32 / WINTRUST functions are taken as one set where the system's
  are older than Internet Explorer 5.
- Windows XP / Server 2003: programs signed with SHA-256 are recognised: CryptQueryObject,
  CryptMsgOpenToDecode and WinVerifyTrust read their signatures (the system's own refuse them);
  a changed file is refused as before
- Windows XP / Server 2003: DeviceIoControl without a place for the number of bytes no longer
  ends the program (Rufus)
- Windows XP / Server 2003: Segoe UI in dialogs is Tahoma instead of Tahoma Bold; toolbars keep
  the width they are given
- S.M.A.R.T. and IDENTIFY for disk tools on Windows NT 3.1 to XP: requests a system does not
  know are carried out by the ways the disk's driver has (ATA PASS-THROUGH, the port driver's
  SMART requests, the system's own SMART codes); a driver with none of them is answered with
  "not supported" (seen: CrystalDiskInfo 9.9.5 on NT 3.1 with AHCINT, NT 4.0 and Windows 2000)
- Windows NT 4.0: IDENTIFY data that ATAPI.SYS mixes with another drive's are corrected
- Windows NT 3.1 to 2000: patterns in edit fields of programs for common controls 6 begin at the
  field, not at the dialog
- Windows NT 3.x: ModifyMenu keeps the submenu of an item, menu items are found in submenus,
  static controls can become owner-drawn later
- Windows NT 3.51 / 4.0: menu items made or changed with MIIM_STRING, MIIM_FTYPE and MIIM_BITMAP
  have their text
- S.M.A.R.T. on Windows 95, 98 and ME through ASPI, for SATA and SCSI disks (seen:
  CrystalDiskInfo 9.9.5 on Windows 98 with AHCINT9X)
- Displays with 16 colours: a program that is shown a true-colour display gets true-colour
  bitmaps from CreateCompatibleBitmap on every system, not on Windows NT 3.1 alone;
  CrystalDiskInfo drew none of its labels and buttons on Windows 98
- Windows 95/98/ME: true-colour pictures reach a 16-colour display through RetroExtender's own
  colour table (CrystalDiskInfo's window took ten minutes)
- Windows 95/98/ME: a window with a title is never smaller than the system's least size, as on
  Windows NT; patterns in edit fields begin at the field
- CopyImage copies 32-bit pictures with their alpha channel (WinRAR's toolbar was black on
  Windows NT 3.1)
- SHELL32's function 680 is taken by its version: with Internet Explorer 4's desktop another
  function has this number (CrystalDiskInfo started itself again and again on Windows 98)
- Programs that the Explorer of Windows 95/98 has started by their short name are found again
  when they are started by their long one, and the other way round; REXLDR finds a program typed
  with its long name on FAT under Windows NT 3.x
- balenaEtcher's list of drives is right on Windows 95, 98, NT 3.1, NT 4.0, 2000 and XP (its own
  list code, run by itself): size of a sector on XP, removal policy on 2000, write protection of
  IDE disks on NT 4.0, adapter of a disk on 95/98
- Windows NT 4.0: no "drive not ready" box when a program looks for physical drives and USBNT
  has places without a stick
- Windows 95/98/ME: a disk whose controller has no driver no longer holds up the list of disks
  for minutes
- Windows 95: large pattern brushes (more than 8 x 8 points) have a stand-in, so read-only
  fields and patterned grounds are painted (CrystalDiskInfo)
- Windows NT 3.x: a window whose 3D edge is taken off or put on is told its new size (WordPad
  opened as small as a window can be)
- Windows NT 3.x: a dialog's layout by RetroExtender is not told to the program before
  WM_INITDIALOG; labels without a number are found under -1
- Functions Windows 2000's and XP's own Task Manager, Registry Editor and WordPad ask for
  (batches 334, 335)
- Windows NT 3.x: RetroExtender's notification area no longer takes the foreground and is no
  task of its own
- Windows NT 3.x: EnumFontFamiliesEx tells a font once for each script it has, with the script's
  name and the font's signature: the "Script" boxes of font dialogs and WordPad are filled
- RichEdit: an empty font name asks for the default font (WordPad's box of fonts was empty)
- Dialogs whose window class never asks the dialog procedure get the right font, places and
  controls as well (Calculator of Windows 2000)
- Programs with common controls 6: push buttons ask their window how to be painted
  (NM_CUSTOMDRAW) on Windows 95 to 2000: the blue and red keys of Windows XP's Calculator
- Windows 95 and NT 3.1 to 4.0: edit fields of one line can be centred or right-aligned
- Pictures of disabled toolbar buttons are engraved, as Windows draws them; black ones looked as
  if they could be used
- Stock objects and system colour brushes cannot be deleted: boxes of MFC programs kept no font
  and showed the bold System font on Windows NT 3.x
- Windows NT 3.x: a new program's first window comes to the front, and a dialog in front of its
  disabled main window is the active one (Calculator, Character Map, Task Manager, Hearts,
  Spider of Windows XP)
- Windows NT 3.x, 95, 98 and ME: no black window for every console program that a program with
  windows starts in the background (CREATE_NO_WINDOW: Java and Ant from NetBeans).
- Java 9 and later: programs with windows start on systems without Direct2D (awt.dll imports
  D2D1.DLL by number).
- A DLL that needs a Visual C++ runtime RetroExtender has no copy of keeps the runtime's own
  name, so that one the program has loaded from elsewhere is found (NetBeans: "Error: loading:
  jvm.dll").
- Windows NT 3.1 with the WINVBE 1.3 display driver: programs that come with RetroExtender's
  OPENGL32.DLL start again (the driver gives GDI32.DLL functions that lead to whatever
  OPENGL32.DLL is loaded).
- Edit fields show their whole text after every change of their size, not only after the first.
- Windows NT 3.x: DragDetect no longer stops the keyboard and the mouse of the whole system
  (every click in Eclipse).
- Windows NT 3.x: flat toolbars no longer show what was on the screen before; edit fields with a
  3D edge are high enough for their text; check boxes and radio buttons in group boxes have the
  window's colour; a minimised window shows the icon it was given.
- Windows NT 3.x / 4.0: pictures of 24 and 32 bits are filled with exactly the colour of a brush
  (dark red corners in Eclipse).
- Windows NT 3.1: edit fields answer EM_GETLIMITTEXT, EM_POSFROMCHAR and EM_CHARFROMPOS (Eclipse
  and other SWT programs: all text fields stayed empty).
- Windows NT 3.x: a menu item that opens a submenu is found by the identifier the program gave
  it, for its state, its text and when it is taken out (Eclipse: "Cannot get the enabled state",
  "Item not removed").
- Programs with SDL 1.2 on a display of 16 colours are shown true colour (DOSBox 0.74-3:
  "Invalid bits per pixel").
- Windows NT 3.x and 4.0: the XMM registers survive an exception a program handles (Java lost
  them each time one of its threads was stopped; Minecraft 1.16.5 crashed with a
  NullPointerException).
- MultiByteToWideChar / WideCharToMultiByte with CP_UTF8: a length question is answered whatever
  the target pointer is (Snes9x: "Valid.Ext could not be found or created").
- Packed DLLs whose unpacker checks the DLL's own header (Petite 2; BASS.DLL in many games:
  "This file has been tampered with and MAY BE INFECTED BY A VIRUS!") start on systems for which
  the header has to be changed.
- Programs with GCC's symbol table behind their last section are prepared (BlastEm: "no header
  room for a new section").
- Windows NT 3.1: a section without a name ("[]") of a settings file is found, and written once
  (Mario Forever kept its keys there: no key moved the player).
- REXLDR says in plain words that a program is a 64-bit one, instead of "Failed to start the
  patched application".
- SDL 2 and 3 programs on a display of 16 colours are shown true colour (Chocolate Doom was
  black), and GetDIBits names the format of a 16 or 32 bit bitmap as Windows NT does.
- A DLL that another DLL uses before its own start keeps its data: MinGW programs with libgcc
  and libwinpthread ended with "requested the Runtime to terminate in an unusual way".
- GetTokenInformation: elevation, elevation type and integrity level on Windows NT before 6.0,
  by the groups of the token ("This product must be installed using an administrator account").
- Programs linked with the Microsoft Layer for Unicode find RetroExtender's functions on Windows
  NT before 5.0 without a profile entry (Plants vs. Zombies: crash at address 0).
- REXLDR's command line ends with a blank, as Explorer's does (PopCap's trial games: "Invalid
  command line parameter").
- Windows NT 3.x: GetForegroundWindow asked over and over within one tick of the clock does not
  go to the window server each time (emulators).
- The mouse is where the picture has it in a full-screen mode that is shown enlarged or shrunk
  (Plants vs. Zombies in 800x600 on a 640x480 display), and such a program is told the size of
  its mode.
- OpenGL programs on Windows NT 3.1's 16-colour display: their pictures are mixed for the
  palette the screen really has, also when the program is told a newer Windows (Minecraft: brown
  earth was pink and teal).
- Windows NT before 5.0: FindNextFile and FindClose with a handle that is none return "invalid
  handle" as later systems do; ePSXe ended with an access violation.
- RegConnectRegistry without a computer's name opens the user's own key, too, on Windows before
  2000 (ePSXe keeps its settings that way).
- File dialog: a folder to start with that is no full path (".") is shown with its name in "Look
  in".
- A program with more than 24 DLLs of its own with long names finds them all on a drive without
  long names (QEMU for Windows: "libspice-server-1.dll could not be found").
- Windows NT 3.1: a DLL that another one uses before its own start code has run finds its
  functions (QEMU for Windows, SDL 2 with libgcc: "failed to initialize properly (0xc0000005)").
- Windows NT 3.x: Shift, Ctrl and Alt work in Qt 5 programs (Alt+F4 and Alt+Space in MultiMC).
- DirectWrite (REXDW.DLL): text of programs that enlarge the letters by a transform is drawn
  sharp (GTK 3 and cairo, QEMU's menus: a, c, e, h, n were black blocks).
- Windows NT 3.1: GTK 3 programs no longer stop the keyboard and the mouse of the whole system
  (keyboard layouts by handle).
- Windows NT 3.1: GTK 3 programs take keys and mouse clicks (QEMU's menus); GetQueueStatus
  answered "nothing" for kinds of messages that came later.
- Pictures and games on displays of 16 colours keep their colours when the screen is looked at
  scaled (brown earth and blue skies looked pink and purple).
- Windows NT 3.1: empty clip regions are called empty (Office 2007 drew parts of its windows one
  over the other); title bars programs draw themselves are left alone when the window loses the
  focus; drawing is on the screen before a program waits for messages; the caret's timer message
  has the number of later systems (Word 2007 did nothing in the background any more)
- Windows NT 3.1: what is typed into Word 2007 appears at once (RedrawWindow with a region
  marked another one); fonts an installer puts into the Windows folder are there after a restart
  (Calibri, Cambria); Office's Save As no longer hangs; programs are told that long file names
  are kept where RetroExtender keeps them
- Excel 2007 on Windows NT 3.1 shows its window, sheets and charts: GetClassLong gives a program
  its own window procedure (NT 3.x and 4.0), a window that was made maximized gets the WM_SIZE
  of its first ShowWindow (NT 3.1)
- A program's own DLL that has the name of one of RetroExtender's runtime DLLs (Office 2007's
  RICHED20.DLL and USP10.DLL) is no longer replaced after an update of RetroExtender; one that
  was replaced gets its original back
- GetMonitorInfoA says the monitor's device name: programs with their own GDI+ paint on their
  windows again (bars and lines of Excel's charts)
- PowerPoint 2007 on Windows NT 3.1 runs (SendMessageTimeout without a place for the answer);
  window procedures that do not give registers back are survived on Windows NT 3.x and 4.0, as
  on later systems
- The file dialog of Windows Vista on Windows NT 3.x: controls a program hides take no room, the
  dialog follows when that changes and stays on the screen, places a program adds are in the
  list of "Look in"; the "Read-only" row goes when it is not wanted
- File types whose icons lie in folders with long names (Windows Installer's) have them on 8.3
  drives
- Colour gradients inside round or complex clip regions keep their colours on displays of 16
  colours (Office 2007's tooltips can be read)
- Windows NT 3.1 shuts down without "RunDLL cannot respond to the End Task request" after an OLE
  program was used
- Windows NT 3.1: threads that use a lock for the first time no longer wait for each other for
  ever while another thread starts (Chrome 159 shows its window)
- Windows NT 3.x: a thread of higher priority that never pauses no longer keeps the others from
  the processor for ever
- Programs started with a list of handles (STARTUPINFOEX) keep the locks of NTDLL and do not end
  with error c0000022 or c0000024 any more (Windows NT 3.1 to XP; seen with Chrome 159 on NT
  3.1)
- Windows NT 3.1: programs that look up a thread's COM apartment in the thread block find it
  (Chrome 159 ended itself when its updater started)
- Windows NT 3.x: window properties with a name can be read by other processes (no black frames
  round the menus and bubbles of Chrome)
- The see-through edges of layered windows follow what is drawn beside them later
- Windows NT 3.x: no title bar of the system over the one a program draws itself (Chrome, Office
  2007)
- Windows NT 3.x: WSADuplicateSocket - sockets can be handed to another process (Chrome 159's
  pages no longer end with "took too long to respond")
- Windows NT 3.x: threads that wait for the processor for more than a second and a half get a
  turn, however busy the others are
- Installers made with Inno Setup that ask for a newer Windows are shown the version they ask
  for (Visual Studio Code)
- RichEdit shows the text of links and other fields of RTF files (licence pages)
- Shortcuts can keep properties such as the AppUserModelID; set-ups no longer stop with
  "Interface not supported"
- GetModuleHandle finds DLLs RetroExtender stands in for under their path as well (Visual Studio
  Code ended at once)
- Windows NT 3.1: programs in folders with long names are started with command lines of any
  length, and by several threads at once
- LoadLibrary takes names with the prefix \\?\ (native modules of Node.js and Electron programs)
- GetHostNameW (Node.js 18 and later)
- CancelSynchronousIo for reads of pipes before Windows Vista (Visual Studio Code and Node.js
  programs end when they are closed, instead of taking the whole processor)
- Windows NT 3.x: windows with a title bar of their own (Chrome, Visual Studio Code) are empty
  until they paint, no longer full of what was on the screen before
- Windows NT 3.x: pipe names of the form \\?\pipe\name (child processes of Node.js and Electron
  programs, language servers of Visual Studio Code)
- Pseudo consoles (CreatePseudoConsole, Windows 10): the terminal of Visual Studio Code and of
  other programs made with it works on older Windows, seen on Windows NT 3.1
- Windows NT 3.x: no title bar of the system in windows that draw their own while they are
  loading
- Node.js 14 to 18 (32-bit) runs on Windows NT 3.1
- Executable memory asked for with the Control Flow Guard flag of Windows 10 is given on systems
  that do not know it
- The end of a child process's output is no error for Node.js programs any more ("read UNKNOWN")
- GetFinalPathNameByHandle names the program's own file, not RetroExtender's copy of it (Git for
  Windows)
- Windows NT 3.1: a program that watches folders gets the end of the watch reported when it
  closes them (Visual Studio Code no longer stays in memory after it was closed)
- Windows NT 3.x: a program that ends while its threads come and go always ends, with its own
  result (Windows NT 3.1 itself leaves some of them standing)
- Console programs that a window program runs without a window (CREATE_NO_WINDOW) no longer show
  one on Windows NT 3.x, 95, 98 and ME
- ReadDirectoryChangesW calls completion routines on Windows NT 3.x (the folder watcher of
  Visual Studio Code)
- **The keyboard in dialogs that hold dialogs, on NT 3.x** (batch 76,
  `shimapi76.c`, `shimapi25.c`): installer wizards (an outer dialog with
  Back / Next / Cancel and a child dialog per page) could only be worked with
  the mouse - NT 3.x looks at the direct children of one dialog.  Tab now
  walks through all controls, Enter presses the outer default button, Esc its
  Cancel button, Alt+letter finds its control anywhere.  REXSHIM runs the
  loop of the modal dialogs it creates there itself (EndDialog and
  IsDialogMessage are bound to it); commands go through the message queue as
  a mouse click's do.  Two other ways were measured to be fatal on NT 3.1 and
  are described in the source: a WH_MSGFILTER hook (the process vanished when
  a second thread put a dialog on top), and sending the command from inside
  the key handling (Mozilla's installer never came back from its banner).
- **CREATE_UNICODE_ENVIRONMENT on NT 3.1** (`rexcore.c`): the flag is not
  known there - the child starts, but with none of the variables (ENVTEST,
  `docs/img/envtest-nt31.txt`).  Firefox builds its content processes'
  environment that way; they ran without REX_LDR, so DLLs they loaded first
  were not prepared and DirectWrite was not found: **"Gah. Your tab just
  crashed"** whenever Firefox had been started through REXLDR or by its
  installer.  The block is converted and the flag removed.
- **Preparation (`REXLDR /PREP`)** is one at a time on the whole machine (a
  named mutex), builds the patched file under another name and puts it in
  place in one step, prepares the DLLs a file imports before the file itself
  becomes visible, and completes a preparation that was cut short.
- **Program Manager items made by a program's installer** (`shimapi51.c`):
  the working directory and the icon file are given as short paths -
  Program Manager refused the item for "...\Mozilla Firefox" ("The working
  directory is invalid") - and the icon comes from the original kept in
  `_REX\` (NT 3.1's Program Manager finds no icons in a prepared file).
- `GetShortPathNameA` and `GetEnvironmentStringsA` on NT 3.1 (were "not
  available" / missing).
- REXSETUP does not apply a runtime pack twice (`Version=` / `Present=` in
  PACKS.INI): no second "restart Windows" for WINSIMD.
- The Watcom-built REXLDR, REXSETUP and REXUNINS carry their icon and version
  resource (the icons of the RetroExtender group were the generic ones).
- **Icon files** (`tools/icowrite.py`, used by `mkicons.py` and `mkappico.py`):
  the .ICO files held PNG-compressed 32-bit images only, which no Windows
  before Vista reads - Windows 95 showed the generic icon for RetroExtender's
  programs and for its Desktop shortcut (measured).  They now hold
  uncompressed 16-colour and 32-bit images; shortcuts and Add/Remove entries
  on the systems before XP use the 16-colour file.
- A twin made by an older RetroExtender is made again after an update.
- **Thread-local storage of DLLs loaded at run time** (`rexcore.c`
  `RexTlsEntry`, `rexpe.c` `rexpe_tls_entry`): the loaders before Windows
  Vista give a TLS index only to the modules present when the process starts.
  A DLL with `__declspec(thread)` data that is loaded later kept index 0 and
  used another module's block.  Measured on NT 3.1 with Firefox 115 as
  Mozilla's own installer leaves it: `xul.dll` (loaded with LoadLibrary) died
  in its first thread-local access (xul+1109eba).  A DLL with a TLS directory
  now gets an import of `REXCORE!RexTlsEntry` and a position-independent entry
  stub that calls it before the DLL's own entry point; REXCORE gives the
  module the next index, replaces each thread's TLS vector by one with room
  for 64 more modules (NT) or uses a TlsAlloc slot (9x), allocates the block
  from the template in every thread, and calls the module's TLS callbacks.
  REXLDR and REXSETUP apply it to every such DLL.  On NT 3.1 the import joins
  the one REXCORE descriptor (its loader binds only the first of a name).
- **InterlockedIncrement / InterlockedDecrement results** (batch 75,
  `shimapi75.c`): Windows NT 3.1 returns 32767 for every positive result and
  -1 for every negative one (measured with ILTEST, `docs/img/iltest-nt31.txt`);
  Windows NT 4.0 and 98 return the new value, and programs count references
  with it.  Where the system's own functions do not return the new value
  (measured at install time and at run time) programs get REXSHIM's.  REX's
  own code no longer asks the system for the value either: **REXCORE's crash
  report was never written on NT 3.x and 95** (`InterlockedIncrement() == 1`),
  nor did the thread pool's idle event follow its counter.
- **A program with DLLs of its own, started through REXLDR**: the patched
  copy ran from `_REX\` and did not find them ("Unable To Locate DLL
  mozglue.dll" - measured with Firefox on NT 3.1).  Such a program is now
  prepared in its own folder (the originals are kept in `_REX\`) and runs
  from there.
- **Two threads loading the same unprepared DLL at once** (`rexcore.c`): the
  second went on while the first was still preparing the file, loaded the
  unprepared one - and NT 3.1 keeps a DLL whose imports it could not bind in
  the process, so the first thread got that one too (Firefox, `dwrite.dll`
  from two threads; call through an unbound import slot).  Preparation is
  now one thread at a time and the others wait for it.
- **Data folders on a Windows drive that keeps only 8.3 names** (NT 3.1 on
  FAT) for programs started through REXLDR: Firefox could not create its
  profile (`xxxxxxxx.default-release`) and showed an empty profile manager.
  The profile REXLDR writes now puts the per-user folders and TEMP on a drive
  that keeps long names (the program's own, else the first fixed one), as
  REXSETUP does for LongNames=1 packages.
- A prepared program's runtime files (REXSHIM, REXCORE, REXUNI) follow an
  update of RetroExtender: they were only copied the first time.
- A program's own profile (`<program>.RXP`) now comes before the profile of
  the program that started it (an application started by its installer has
  its own settings).

- **Tiny user-interface text on Windows NT 3.51** (`src/shim/shimapi23.c`):
  NT 3.51 answers SPI_GETNONCLIENTMETRICS itself, and its "MS Shell Dlg"
  fonts carry lfHeight=+8 (+4 for the small caption) - measured with SPITEST.
  The raster face is drawn with its 8 point strike (cell 13, ascent 11)
  whatever the number says, but the scalable face REX_UIFONT puts in its
  place really came out 8 pixels tall (ascent 6), and Firefox, which sizes its
  user interface from that font, drew its tabs, address bar and status bar
  that small.  On NT 3.x a font with a positive lfHeight is now realised with
  the system's own face and the height rewritten as the em height the system
  really draws with (-11 here).  Measured after the fix on NT 3.51: Arial
  cell 14, ascent 11.

- REXSETUP no longer reads a whole executable for each of its queries and
  small in-place changes (is it a DLL, subsystem version, load address,
  unbinding): `rexpe` reads the headers and only the sections it needs.
  Installing the Electron package on Windows 95 with 256 MB took over an hour
  of paging and did not finish; it now finishes in 25 minutes (REXSETUP exit 0,
  Add/Remove entry and Desktop shortcut created).
- **IndexedDB on Windows 9x** (Firefox: "IndexedDB UnknownErr:
  ActorsParent.cpp:557" on 95 RTM, every page that stores data): Firefox's
  QuotaManager names its files with the device-path prefix (`\\?\C:\...`,
  dom.quotaManager.useDOSDevicePathSyntax), and REXSHIM's GetFileAttributesExW
  (with CopyFileExW, GetDiskFreeSpaceExW, GetLongPathNameW and
  PathSearchAndQualifyW) passed it on to the ANSI functions of 9x, which
  answer ERROR_ACCESS_DENIED: the origin's `.metadata-v2` was never renamed
  from its temporary name.  The prefix is now removed first
  (`src/shim/shimapi11.c`).  Found with a rename test in Firefox itself:
  `C:\...` renamed, the same path as `\\?\C:\...` failed with
  NS_ERROR_FILE_ACCESS_DENIED.
- **UnlockFileEx on Windows 9x** answers ERROR_NOT_LOCKED for a range that is
  not locked, as NT does; 9x's UnlockFile says ERROR_LOCK_VIOLATION, which
  SQLite turns into SQLITE_IOERR_UNLOCK (it accepts only ERROR_NOT_LOCKED when
  it releases a read lock it may not hold).
- **Large stack frames on new threads (Open Watcom builds)**: the x86
  binaries are built without the run-time stack checks (they are wrong on
  fiber stacks), so a function with a frame of a page or more could step over
  the guard page of a fresh thread's stack; the fault cannot be reported on
  that stack and the process ended with exit code 80h and no exception
  (measured on NT 3.1 with gdb on NtTerminateProcess: Electron's browser
  process, 2 s after the IP Helper watcher thread started).  Every Open
  Watcom binary is now built with `-sg` and links REX's own `__GRO`
  (`src/common/rexgro.c`), which touches such a frame a page at a time.
- **RtlCaptureStackBackTrace on NT 3.1** (`src/shim/shimapi4.c`): NT 3.1's
  ntdll adds into the hash without checking it for NULL (measured: access
  violation at ntdll+0xC099 when Electron passed none).  REXSHIM walks the
  EBP chain itself, frame 0 being the return address into the caller,
  bounded by the stack limits of the thread or running fiber.
- **RtlRunOnceBeginInitialize / Complete / ExecuteOnce** (shimapi2.c): own
  NTSTATUS forms instead of the BOOL InitOnce functions (BeginInitialize
  also took one argument too many off the stack); **vDbgPrintExWithPrefix**
  is stdcall, as ntdll's.
- **GetLongPathNameW / GetShortPathNameW without the system's**
  (shimapi11.c): the roots "\\?\X:", "\\?\UNC\server\share" and
  "\\server\share" are kept and looked up without the prefix; short names
  come from each component's 8.3 name, and a missing component is
  ERROR_FILE_NOT_FOUND (measured with the new `FPTEST` probe).
- **comctl32 ordinals 380 / 381** (`src/core/rexpe.c`, `tools/simrex.py`):
  380 is LoadIconMetric and 381 LoadIconWithScaleDown (they were swapped).
- **Lazily made critical sections** (shimapi2.c, shimapi24.c, shimapi33.c):
  made with `rexl_cs_once` (compare-and-swap), so no caller can enter one
  before it is initialised (the first version of the UI language code also
  waited for ever on its second call, measured with REX_HANGDUMP).
- **User-mode completion ports on NT 3.1** (`src/shim/shimapi11.c`): the
  program's event goes back into its OVERLAPPED in the program's own thread
  as soon as the operation is under way, and the watcher thread only reads
  the OVERLAPPED and signals that event.  Before, the watcher wrote the event
  back after the operation ended - into memory the program may already have
  reused once GetOverlappedResult had told it the operation was over.
- **EventRegister / EventSetInformation** (`src/shim/shimapi9.c`): a
  registration handle of its own instead of 0, and the provider information
  classes of Windows 8 accepted; Chromium logged "Provider resistration
  failure" when EventSetInformation answered ERROR_NOT_SUPPORTED.
- **Open Watcom builds without stack probes** (`-s`): Watcom's `__CHK`
  compares the stack pointer with the stack bottom it recorded for the thread
  and would report a stack overflow on a fiber stack lying below it; the
  system's guard page catches a real overflow as before.
- **`SetHandleInformation` / `GetHandleInformation` were empty successes**
  (`src/shim/shimapi11.c`) on the hosts without them (Windows 9x: kernel
  stubs; NT 3.1 / 3.5: no export). Chromium's process launcher makes the
  handles a child needs inheritable with exactly this call and passes their
  values on the command line, so every Firefox child process started
  without its shared memory and ended in `MOZ_RELEASE_ASSERT` in
  `Preferences::InitSnapshot` (Windows 95: "exception 03H in module
  XUL.DLL"). Now real: on Windows 9x the inherit bit of the handle's entry
  in the process handle table is set (layout measured in the Windows 95 and
  98 kernels - `DuplicateHandle` stores `bInherit` as bit 31 of the entry at
  `[PDB+44h] + 4 + index*8`, index = handle on 95, handle/4 on 98 - and
  re-checked at run time with three handles of its own before anything is
  touched); on NT 3.x the handle is replaced under the same value by a
  duplicate with the wanted flag, after the same has been proven with a
  scratch handle and `NtQueryObject`. `HANDLE_FLAG_PROTECT_FROM_CLOSE`
  fails with `ERROR_NOT_SUPPORTED`; a host where the checks do not hold gets
  `ERROR_CALL_NOT_IMPLEMENTED` instead of a pretended success.
- **`LCIDToLocaleName` / `LocaleNameToLCID` knew 12 locales**
  (`src/shim/shimapi2.c`, `src/shim/rexlcid.h`, `tools/mklcid.py`) on
  systems that cannot name their locales themselves (NT 3.x, Windows 95,
  NT 4.0 before SP4). DirectWrite maps the language IDs of a font's name
  table through it: NT 3.1's Arial Bold has a Danish style name ("fed"),
  Danish had no name, the string was taken for English, and Arial Bold
  became a font family of its own ("Arial fed"). The table now has the 414
  locale identifiers Microsoft assigned, with script tags.
- **Windows 95: Firefox 115 ended ~15 s after its window appeared** ("invalid
  page fault in module <unknown> at 0000:00000026"). The crashed thread's
  stack, read from the paused guest and symbolised, showed
  `base::SharedMemory::Map` -> `IsSectionSafeToMap`: Chromium's IPC code
  looks up `NtQuerySection` in ntdll with `GetProcAddress` and calls the
  result unchecked; Windows 9x's ntdll has no such export, so the call went
  to address 0 and ran into the interrupt vector table. REXSHIM now exports
  `NtQuerySection` (`src/shim/shimapi10.c`): an NT host's own function is
  used; on Windows 9x `SectionBasicInformation` is answered with the
  section's size (measured by mapping it once) and `SEC_COMMIT` - Windows
  9x has no image sections - and the other classes with their NT status.
- **`VerifyVersionInfo` tested the wrong type bit for the platform id**
  (`shimapi10.c`: 0x10 = `VER_SERVICEPACKMINOR` instead of 0x08) and ignored
  the service pack, suite mask and product type; all eight type bits are
  compared now, the four version fields as one number.
- **REXCFG erased profile keys it does not show** (`Env`, `IatRelocate`,
  ...): it rewrote the file from its six controls.
- **Windows 95 would not load patched images** (`src/core/rexpe.c`,
  REXSETUP): its loader refuses a DLL with a subsystem version above 4.0
  ("expects a newer version of Windows") - DLL versions are now lowered on
  every host; it walks the relocation table until an empty block, ignoring
  the directory's size (page fault in KERNEL32) - the rebuilt table ends
  with one; and it applies relocations page by page, expecting one block
  per page in ascending order (fatal exception 0E) - old and new entries
  are merged that way.
- **A start-up routine writing into a read-only section** (`rexpe.c`): the
  NT 3.1 start-up code zeroes section tails that newer linkers leave in
  `.rdata`; such sections are made writable (UltraISO).
- `SHFileOperationW` was a stub that reported failure; see above.

#### .NET, WPF, Windows Installer

- 16-bit USER.EXE, GDI.EXE, KRNL386.EXE of NT 3.x have version information
  (their 32-bit counterpart's): setup programs read the system's language
  there.
- GDI+ pictures with a transparent colour lost their black pixels on displays
  with 256 colours or fewer (check marks, radio dots, arrows of Windows
  Forms).
- memcpy, memmove, memset, memcmp work word by word: installations through
  Windows Installer spent most of their time in memmove.
- Profile files with lines without "=" (list sections) are read whole.
- **Pictures on displays of 16 and 256 colours** (`src/shim/fewpic.h`,
  shimapi17.c): photographs are found among the pixels a program draws (many
  colours, few repeats, next to more of that kind) and mixed from the few
  colours in a 4 x 4 pattern; windows, text and icons stay as they are. For
  DIB sections, SetDIBitsToDevice, StretchDIBits and StretchBlt (also scaled:
  averaged in HALFTONE mode), SetDIBits, CreateDIBitmap and LoadBitmap. Seen
  on NT 3.1 with 16 colours. `REX_NOMIX=1` switches it off.
- **Windows Installer of Wine 11** in place of ReactOS's MSI.DLL
  (`src/wine/msi.patch`): rows are found by their key at once (.NET Framework
  2.0 SP2 goes in in 7 minutes on the test machine; one of its patches alone
  had taken 13), files in use are moved aside, properties the package hides
  stay out of the log. MSPATCHA.DLL, WINDOWSCODECS.DLL, PRNTVPT.DLL of Wine
  11.
- **.NET Framework 3.5 SP1's own setup** on NT 3.1: shown Windows XP
  (`packages/NETFX35`), finds its packages (a program's parent process is
  known there now, `src/common/rexppid.h`), .NET Framework 2.0 SP2 goes in
  completely.
- Version resources: the neutral language comes first, then the user's (setups
  compared the wrong one: "File version mismatch").
- A program started by another goes by that program's compatibility mode
  (REX_PROFILE), not by the one before it.
- CreateProcess: a path with blanks and without quotation marks on NT 3.1's
  FAT. Services of `NT AUTHORITY\LocalService` and `NetworkService` before
  Windows XP run as LocalSystem. IsValidDevmode.
- Services: failure actions and descriptions (ChangeServiceConfig2) are kept
  where Windows NT 3.x has no place for them; a service whose command line is
  longer than NT 3.x takes is started through a short one (.NET's NGEN
  service: error 123 before).
- Windows NT 3.x: a program or DLL REX has prepared, and one an installer has
  just written, is written through to the disk before it is started (an image
  page could still show what stood there before: .NET Framework 3.5's
  clwireg.exe ended with exit code 128).
- Performance counters: a service's performance DLL this system cannot load is
  moved to the value RexLibrary, and programs run through REX get its counters
  all the same. Before, Dr. Watson and Performance Monitor of NT 3.1 failed
  with "Entry Point Not Found" after .NET had been installed.
- Batch 119: NtSecureConnectPort (with a SID: "the server is somebody else",
  as nobody can tell before Windows 2000), WTSRegisterSessionNotification for
  one session.
- Vectored exception handlers work while REX_TRACE is set (.NET ended with
  "CLR error: 80004005" in every trace).
- Windows NT 3.1's FAT: a DLL loaded by its long path is found by its bare
  long name afterwards, in LoadLibrary and GetModuleHandle (WPF: "Unable to
  load DLL 'wpfgfx_v0300.dll'").
- NONCLIENTMETRICS and ICONMETRICS: fonts have a weight (400) where the system
  says "any"; WPF takes 1 to 999 only.
- Batch 340: timeBeginPeriod / timeEndPeriod take a period shorter than NT
  3.x's clock can as its shortest one; Direct3DCreate9Ex answers "not
  available", as Windows Vista without a display driver of its model does.
- Direct3D 8/9: GetAdapterMonitor gives the handle EnumDisplayMonitors and
  MonitorFromPoint give (WPF looked for it among them, and drew nothing).
- Batch 341: LoadCursor and LoadImage give the cursors NT 3.x does not have
  (hand, help, "no", arrow with hourglass, four arrows); WPF's pages with a
  Cursor="Hand" ended with a XamlParseException.
- Batch 342: WPF's composite fonts name fonts that are there (Lucida Sans
  Unicode, REXFONTS): password dots, arrows and boxes were empty.
- Direct3D 9: software device (RegisterSoftwareDevice, D3DDEVTYPE_SW),
  additional swap chains with their own parameters; WPF's render thread takes
  its own software path instead of one it could not draw with.
- The .NET set-up's RGB9Rast_2.dll answers for RGB9Rast.dll, the name Windows
  Vista has.
- A program's first window comes to the front also when it takes minutes to
  appear, unless the user has turned to another window.
- Pictures on 16 colours: a program's own flat colours and the driver's
  version of them are no longer mixed.

#### Office

- A program or DLL RetroExtender prepared in place looked changed to setups
  that check their files; on NT 3.x it is now read, copied and moved as the
  original, and uninstallers can remove its folder.
- NT 3.1: every locale except US English counted as not installed
  (IsValidLocale); GetDateFormatA and GetTimeFormatA ignored format and
  language. Setups in other languages were refused.
- NT 3.1: GetDIBits of a large picture with the top row first came in bands in
  the wrong order.
- NT 3.1: SetPixelV, PolyDraw, PolyTextOut, ArcTo, AngleArc, metafiles,
  pattern brushes and RestoreDC on DIB sections.
- ReactOS's IMM32.DLL beside a program called ReactOS's kernel
  (ImmDisableIME): crash on every other system.
- NT 3.1: a folder with long file names could not be removed after its files
  were deleted; more than 256 long names in one folder were not found; two
  programs could lose each other's names.
- NT 3.1: a window class given by its atom ended the program in
  UnregisterClass.
- NT 3.1: text with pairs of distances (ETO_PDY) was spread over the line.
- NT 3.1: WaitNamedPipe waited for ever for a pipe whose server had ended.
- A DLL that another handle keeps open is loaded as a prepared copy instead of
  failing with "Entry Point Not Found".
- Files a product put into the Windows folder (MSCOREE.DLL) are loaded as
  prepared copies.
- Windows Installer (ReactOS): the setup log names an installation's
  properties without their values - a product key was written there in clear
  text.
- CreateProcessAsUser without a token (Windows XP) starts the program instead
  of failing.
- SetSecurityDescriptorControl, Get/SetNamedSecurityInfo for services and
  named kernel objects.
- NT 3.1: a DLL of resources only was refused (error 193) when its address was
  taken - the setup of Office 2007 ended at its start.
- NT 3.1: a DLL that could not be loaded stayed in the process; the next
  thread ran into it and the program vanished without a message (the setup of
  Office 2007 after nine of its eighteen packages).
- NT 3.1: LoadLibraryEx with LOAD_LIBRARY_AS_DATAFILE ran the DLL; it is
  mapped as data now.
- NT 3.1: quoted text in the pictures of GetDateFormat and GetTimeFormat cut
  the rest off.
- VirtualAlloc with MEM_WRITE_WATCH failed before Windows XP.
- NT 3.1: a DLL loaded as a data file was not found under its long name -
  Windows Installer could not register type libraries (the setup of Office
  2007 after eight packages).
- Services whose program has a long or quoted path could not be started on
  Windows NT 3.1; programs that run as services are prepared like others.
- NT 3.1: ChangeServiceConfig with a new command line ended the service
  controller.
- RICHED20.DLL from Wine 11: the last word of a text was cut off, bold text
  and the first line of a licence text were missing.
- NT 3.x: typing into a field that Uniscribe draws was very slow - the font
  was asked for its OpenType tables at every piece of text.
- MsiExtractPatchXMLData, which the installers of service packs ask about each
  patch.
- Windows Installer: side-by-side assemblies (Visual C++ 2005 and later) are
  installed on systems without a winsxs folder.
- Displays of 16 and 256 colours: programs that draw into a back buffer of the
  display's own format (Office 2007's windows) are drawn in place, without a
  search for the nearest colour in the graphics subsystem.
- REXLDR asks the system once per run what it has: preparing a DLL that brings
  many others takes a fraction of the time.
- Windows Installer (ReactOS): a custom action that crashes ends alone, as one
  that failed. Until now the process of all custom actions was gone with it
  and the installation was taken back (Office 2007's last package).
- MSIEXEC started with a package waited for ever at the first custom action
  from a DLL: it took RetroExtender's own MSIEXEC for the system's.
- NT 3.x: after a failure the print spooler's Enum and Get functions left
  garbage as the size of the buffer; the environment "all" stands for this
  computer's.
- The Restart Manager (RSTRTMGR.DLL), which the installers of service packs
  ask who uses the files they replace, and MsiGetPatchFileList.
- The thread data of a DLL whose start code failed is no longer handed to that
  DLL when a thread ends.
- Vectored exception handlers (AddVectoredExceptionHandler,
  AddVectoredContinueHandler and NTDLL's names for them) are really called on
  Windows NT 3.1 to 2000; they were only kept in a list.
- REX_TRACE names the exception behind a LoadLibrary that failed.

#### Games and DirectX

- GetTempFileName on NT 3.1 goes on to the next name when a folder has the
  name (it failed with ERROR_ACCESS_DENIED).
- INI files with long names on NT 3.1's FAT drives.
- RemoveDirectory on NT 3.1's FAT drives: a folder that only holds REX's list
  of long names is empty (programs left their temporary folders behind).
- RegSetValueEx on Windows NT 3.x counts the end of a string when the program
  forgot it (a game then looked for "dmavideo.dlle").
- wsprintf survives a %s without memory, as on Windows 95.
- The first window of a program whose starter ends (setup engines) comes to
  the front on NT 3.1; a program's message box is no longer hidden behind its
  own window.
- A DLL whose header has no room for one more section (binkw32.dll) can be
  prepared.
- A program started with Program Manager's File / Run gets its own folder as
  the current one, not REXLDR's.
- DirectInput on NT 3.1: only the thread whose window is in front is told the
  state of the keys (WINSRV); an input thread of the program no longer takes
  that for "all keys up".  Enter and the keypad are told apart.
- Sound: no deadlock with libraries that stop the main thread (Miles).
- Seen running on Windows NT 3.1, 16 colours, with sound: the demo of Grand
  Theft Auto 2 (original set-up, level, score page), the demo of Asterix &
  Obelix XXL 2 (films, title, menu).

#### Multimedia

- REXLDR: a runtime DLL that imports another one the system has in an older
  version was tied to the system's when it was prepared first ("procedure
  entry point ICCompressorChoose could not be located").
- DLLs in RetroExtender's RT folder that are registered COM servers follow an
  update.
- Menus of MFC programs on NT 3.x that showed only the shortcuts
  (GetMenuString asked for the length of a text).
- Dialogs on NT 3.x whose size is calculated from their style came out eight
  points too narrow and too low: property sheets had no margin on the right.
- Tool bars of MFC programs on NT 3.x that did not follow the window after
  being hidden (WM_SIZE left out).
- A size grip (SBS_SIZEGRIP) was a tiny scroll bar on NT 3.x.
- The position of a film was counted on after its end (DirectShow).
- `REXLDR.COM` was not built by "build.sh loader".

### Validated on real systems (QEMU)
- **Mozilla's own Firefox 115.45.0 ESR installer on Windows NT 3.1**
  (`REXLDR FFSETUP.EXE`, the file from Mozilla's download server, unchanged):
  the installer's pages are shown and advance with the mouse, the files are
  installed to an NTFS drive, a Program Manager group with the Firefox icons
  is made.  The installed Firefox, started with `REXLDR D:\Firefox\firefox.exe`,
  shows its window and renders about:buildconfig (`docs/img/FF31SETUP-main.png`,
  `FF31SETUP-about.png`, 640x480).
- **The whole way on Windows NT 3.1, as a user goes it** (2026-12-18):
  `SETUP\REXSETUP.EXE` installs RetroExtender to `C:\REXAPPS\REX` without a
  question and makes the Program Manager group (`REXSETUP31-group.png`); the
  RetroExtender icon asks for the program (`REXLDR31-open.png`) and offers an
  icon (`REXLDR31-offer.png`); Mozilla's installer is driven with the
  keyboard alone - Enter, Alt+C, Alt+N, Alt+I - through a custom install
  (first run) and a standard upgrade (`FF31SETUP-summary.png`,
  `FF31SETUP-finish.png`); the "Firefox" item it makes in Program Manager
  starts Firefox, whose New Tab page is drawn (`FF31SETUP-newtab.png`);
  about:support opens (`FF31SETUP-support.png`); the Firefox that the
  installer starts itself from its Finish page shows the New Tab page too
  (`FF31SETUP-launched.png`, behind Firefox's own "primary browser"
  question) - before the environment fix it showed a crashed tab.
- **RetroExtender's own setup on Windows 95 RTM** (2026-12-18): installs to
  `C:\REXAPPS\REX`, Desktop shortcut with the RetroExtender icon
  (`REXSETUP95-desktop.png`), the program dialog (`REXLDR95-open.png`); a
  probe run through REXLDR gets the exact InterlockedIncrement results
  (`iltest-win95.txt`: Windows 95 itself returns 1 for every positive
  result; `iltest-win95-rex.txt`).  Windows 95 has no GetEnvironmentStringsW
  result and no CreateProcessW (`envtest-win95.txt`).
- **UltraISO 9.7 on Windows NT 3.1**: main window with both file lists,
  menus, the system's file dialogs; a file added to a new image, saved as
  `D:\REXTEST.ISO`; the ISO read back on the build machine, content
  identical.
- **IrfanView 4.76 on Windows NT 3.1**: JPEG shown at 100 %, toolbar and
  status bar.
- **Firefox 115 on Windows NT 3.1** after these changes: page up, clean
  exit; minimise / restore / close buttons drawn.
- **Firefox 115 on Windows NT 3.1 on the real internet** (RLTKLANT + the
  system's TCP/IP, QEMU user network restricted to the build machine's HTTPS
  proxy, proxy CA installed through `distribution/policies.json`):
  `https://example.com/` and `https://www.wikipedia.org/` load completely
  with the padlock shown. After the `DISPLAY` and device-path entries above:
  the Library window and the "Unresponsive script" dialog open on screen,
  **the YouTube home page loads completely** (the dialog appears once - the
  emulated CPU is slow - and "Continue" goes on), BBC with its pictures,
  Wikipedia articles, the Google sign-in page. A YouTube watch page could not
  be tested from the build machine: Google answers its address with an
  "unusual traffic" CAPTCHA.
- **NTDETECT with the ISA bus first** (`tools/ntdetisa.py`): Windows NT 3.1
  with 1 GB lists the in-box network adapters and accepts a vendor
  `OEMSETUP.INF`; Windows NT 4.0 and Windows XP SP3 boot and run with the
  same patched file.
- **Firefox 115 on Windows 95 RTM**: installs, starts, shows its window
  with tab bar, address bar and a notification bar, all with readable text
  (world-transform entry above). Open: Places reports its database as
  "in use by another application"; the 16-colour display driver of the test
  image; no network adapter set up yet.

## [0.4.0] - 2026-11-12

Firefox 115 draws its window and its text on Windows NT 3.1; DIB sections,
glyph-index text and Vista COM classes for systems that have none; the rest
of the Win32 API as honest "not available" functions. **by ages2001**

### Added
- **DIB sections on Windows NT 3.1** (`src/shim/shimapi17.c`). NT 3.1 has
  no `CreateDIBSection`. REXSHIM keeps the program's pixel buffer, a real
  GDI bitmap and a shadow copy, and merges them three ways at every drawing
  call (rows the program changed go to the bitmap, pixels GDI changed come
  back with the alpha byte cleared). On such a host 57 GDI32 / USER32
  drawing functions (`BitBlt`, `TextOut`, `FillRect`, `SelectObject`,
  `GdiFlush`, `GetObject`, ...) are bound to REXSHIM. `GetObject` answers
  with a `DIBSECTION`; a caller's file-mapping section becomes the buffer.
  Self-test on any host: `REX_TEST_NODIBSEC=1`.
- **Text by glyph index** (`src/shim/shimapi18.c`): `ExtTextOut
  (ETO_GLYPH_INDEX)` and `GetGlyphOutline(GGO_GLYPH_INDEX)` on NT 3.x,
  `GetGlyphIndices`, `GetCharWidthI`, `GetCharABCWidthsI`,
  `GetTextExtentPointI` on NT 3.x / NT 4.0 / 95, from each TrueType font's
  own `cmap` table (formats 4 and 12, symbol fonts included).
  `GGO_UNHINTED` is dropped before Windows 2000.
- **COM classes of Windows Vista** (`src/shim/shimapi16.c`), created by
  REXCORE's `CoCreateInstance` where the system has no such class:
  `IApplicationAssociationRegistration` over `HKEY_CLASSES_ROOT`;
  `IFileOpenDialog` / `IFileSaveDialog` shown as the host's classic common
  dialog, with `IShellItem` / `IShellItemArray` over plain paths;
  `SHCreateItemFromParsingName`. Firefox 115's URI fix-up service (address
  bar, command-line URLs) and its file pickers depend on them on **every**
  system before Vista, 2000 and XP included.
- **REXCORE, always redirected** (now one list, `include/rexcorel.h`):
  - `MultiByteToWideChar` / `WideCharToMultiByte` retry without the flags a
    host refuses (`MB_ERR_INVALID_CHARS` on NT 3.1, `WC_NO_BEST_FIT_CHARS`,
    `WC_ERR_INVALID_CHARS`);
  - `GetEnvironmentVariableA/W` report `ERROR_ENVVAR_NOT_FOUND` where the
    system leaves the last error untouched (NT 3.1);
  - `RegQueryInfoKey`, `RegQueryValueEx`, `RegEnumKeyEx`, `RegEnumValue`,
    `RegCreateKeyEx`, `RegOpenKeyEx` (A and W): NULL optional outputs are
    safe on NT 3.x; `KEY_WOW64_*` is dropped before XP;
  - `GetVersionExA/W` work on every host (NT 3.1 has none; the EX size is
    refused before NT 4.0 SP6);
  - `CoCreateInstance` (see above).
- **The rest of the Win32 API as "not available" functions**
  (`tools/mkbulk.py` -> `src/shim/shimgen2.c`, `include/rexbulk.h`): every
  `__stdcall` function the mingw-w64 import libraries know, that at least
  one supported system lacks and REXSHIM has no hand-written code for, gets
  a body that pops its arguments and returns the failure its return type
  documents (FALSE, `E_NOTIMPL`, `STATUS_NOT_IMPLEMENTED`, an error code by
  family, NULL / `INVALID_HANDLE_VALUE`). None reports success. Functions
  whose failure cannot be expressed (void, 64-bit results, locks,
  interlocked operations, string helpers, ...) are not generated and are
  listed with the reason in `tools/bulkskip.txt`.
- **REXSHIM batch 19, what the import sweep found** (`shimapi19.c`):
  `InterlockedCompareExchange` (missing on NT 3.x and Windows 95),
  `RegisterClassExA` / `GetClassInfoExA` (NT 3.1), `SetWindowSubclass` /
  `GetWindowSubclass` / `RemoveWindowSubclass` / `DefSubclassProc`
  (comctl32 ordinals 410-413), `IsTextUnicode`, `GetBinaryTypeA/W`,
  `EnumSystemLocalesA`, `GetStringTypeExW`, `CreateIconFromResourceEx`,
  `EnumFontFamiliesExA`, `GetTextCharset`, `CoFileTimeNow`,
  `CoGetCurrentProcess`, `CLSIDFromProgID`, the Winsock 2 event and
  address functions on Winsock 1.1, `SHCreateDirectory[Ex]`,
  `SHGetSettings`, `ImageNtHeader`, `GetModuleInformation`,
  `StrCmpLogicalW`, and the DirectSound / DirectDraw / DirectInput /
  Direct3D entry points for systems without that DirectX (they report "no
  device").
- **REXSHIM batches 14-15** (delay-load targets; Qt 5): see the file
  headers. Display settings: `EnumDisplaySettingsA/ExA`,
  `ChangeDisplaySettings[Ex]A/W` (the current mode only where the host
  cannot switch). OpenGL pixel formats on NT 3.1 go to an installed
  `OPENGL32.DLL` when there is one.
- **REXUNI**: `BuildCommDCBW`, `GetProfileStringW`, `PeekConsoleInputW`,
  `RegSetValueW`, `LookupAccountSidW`, `DdeInitializeW`,
  `DdeCreateStringHandleW`, `DdeQueryStringW`, `GetStringTypeExW`,
  `IsCharAlphaNumericW`, `VkKeyScanW`, `StartDocW`,
  `GetCharABCWidthsFloatW`, `GetClipboardFormatNameW`, `GetCurrencyFormatW`.
- **FATNT** (github.com/ages2001/FATNT, GPLv3): `mkpkg.py --fatnt DIR`
  puts the FAT driver with long file names into a package. On Windows NT
  3.1, when a `LongNames=1` program is to be installed on a FAT volume,
  REXSETUP offers to install it (`FATINST.EXE`: `Fastfat.sys` is kept as
  `Fastfat.sav`), asks for a restart and is then run again. Unattended:
  `/FATNT`. `tools/fetchpacks.sh` fetches the driver.
- **MultiMC 5** package recipe (`packages/MULTIMC`), `mkpkg.py
  --rosrt-need DLL=EXPORT` (the ReactOS runtime DLL is used when the host's
  own lacks that export), Windows NT 4.0 export database
  (`tools/osexp/nt4.gz`, `tools/mkosexp.py`).
- **Tools**: `simrex.py` checks delay-load imports and models `--rosrt`;
  `tiercheck.py` reads export tables itself (very large tables no longer
  lose names); `vmtest.py` finds NT 4.0's `\WINNT4` Startup folder and
  takes `REX_KEYDELAY`.

### Changed
- **DIB transfers on NT 3.1 go as raw bitmap bytes** (`shimapi17.c`).
  Measured there (640x400, 16-bit screen, `DIBBENCH.EXE`): `SetDIBits`,
  `GetDIBits`, `StretchDIBits` and `SetDIBitsToDevice` take 38 - 56 ms in
  any DIB format, `SetBitmapBits` / `GetBitmapBits` 1 ms. A DIB section
  whose bitmap stores the program's own 32-bit format is synchronised with
  those; an unscaled 32-bit `StretchDIBits` / `SetDIBitsToDevice` to the
  screen is converted in the program, written raw into a device bitmap and
  BitBlt'ed (5 ms instead of 47). The same path draws cairo's "both heights
  negative" blit of a top-down DIB on the rows the program means; NT 3.1's
  own `StretchDIBits` puts it two rows off.
- The in-guest test driver no longer calls a live process a working
  program: it reports the program's visible windows by title, and a system
  error box ("Entry Point Not Found", "Application Error", ...) as FAILED.
  `tools/vmtest.py --on-screen REF.png=KEYS` answers a screen that comes
  back after every reboot (the NT logon prompt).
- rexpe looks import names up in a hash table; one name may now be listed
  for several shim DLLs (REXSHIM declines a `*W` function the 9x kernel
  exports as a stub, REXUNI then takes it).
- Firefox 115 package: `media.sanity-test.disabled` (the start-up graphics
  self-test paints an off-screen window, which has no drawing surface
  without a desktop compositor).
- REXSETUP's Program Manager items are replaced, not duplicated, on a
  reinstall (carried over from the 0.3.0 work, verified again here).

### Fixed
- **DIB sections came out monochrome on NT 3.1 at 16 bits** (`shimapi17.c`).
  Where the host cannot hold the program's 32-bit bitmap, REXSHIM made one
  "compatible" with the DC the program passed to `CreateDIBSection` - a
  memory DC made a moment before (cairo, Qt), still holding its 1 x 1
  monochrome bitmap, so the result was monochrome. Everything a program
  painted with GDI on such a section lost its colours (Firefox's window
  buttons were black squares), and a coloured brush on it could end the
  program: NT 3.1's GDI server realises such a brush through an
  uninitialised colour translation (`docs/NT31-NOTES.md`), CSRSS faults and
  the program dies with exit status 0x80 - Firefox in four starts out of
  six. The bitmap is now compatible with the screen. Six starts in one
  session, six clean exits.
- **`DrawEdge` and `DrawFrameControl` drawn as Windows 95 / NT 4.0 draw
  them** (`shimapi20.c`, new; they were rough sketches - every caption
  button got the same cross). All edge kinds with their soft, flat, mono
  and diagonal variants; caption buttons (close, minimise, maximise,
  restore, help), scroll arrows, the size grip, push buttons, check boxes,
  3-state boxes, radio buttons with their image and mask, menu arrow, check
  and bullet; pushed, inactive, checked, flat and mono states; the kind
  taken from the same bits NT 4.0 looks at (Firefox passes
  `DFCS_BUTTONPUSH` with its caption buttons). Glyph positions and sizes
  per control size were measured on NT 4.0 (`tools/mkuitab.py` ->
  `src/shim/shimui20.h`). `UITEST.EXE` (build/build.sh test) draws 1168
  calls through the host and through REXSHIM and counts differing pixels:
  on NT 4.0 all 104 `DrawEdge` calls and every control at its usual size
  are identical; 126 calls differ, all of them unusual sizes (radio buttons
  other than 12 / 13 pixels, check boxes of 24 and more, the help glyph
  outside 16 x 14).
- **Condition variables lost wake-ups** (`src/shim/shimapi2.c`). The
  emulation kept one semaphore per condition variable; a wake-up released
  for a thread that had not reached its wait yet was taken by whichever
  thread waited next, and the first thread slept on. WebRender's software
  compositor (render thread and SwComposite thread on one condition
  variable) deadlocked on it while holding the window's present lock, and
  Firefox froze at the first `WM_SETTEXT`. SRW locks, condition variables
  and `InitOnce*` are rewritten on one set of wait queues keyed by the
  object's address, every waiter with an event of its own: a wake-up goes
  to one particular thread, nothing is allocated per lock (the old code
  kept a critical section for every SRW lock ever used), SRW locks are no
  longer recursive or owned (as on Windows), and `InitOnce*` waits per
  object instead of under one process-wide lock. `src/test/rexsynct.c`
  reproduces the old failure in seconds and passes on the new code.
- **Global locks were initialised unsafely** ("exchange a flag, then
  initialise"): a second thread could enter the critical section before
  the first had finished initialising it. One helper (`rexl_cs_once`),
  nine call sites in REXSHIM and REXUNI.
- **App-local runtime DLLs were ignored where the system's is a known
  DLL.** On NT 4.0 `MSVCRT.DLL` is mapped by the session manager (OLECNV32
  imports it), so the ReactOS msvcrt REXSETUP put next to MultiMC was never
  loaded ("_fstat64 could not be located in msvcrt.dll"). REXSETUP now asks
  the system (`\KnownDlls` on NT, the KnownDLLs key on 9x); such a copy is
  installed under an alias (`RXMSVCRT.DLL`) and the program's imports of
  the original name are repointed at it.
- `SHGetKnownFolderPath` on hosts without OLE32 (it allocated nothing and
  failed; Firefox: "Profile Missing").
- `GetQueuedCompletionStatusEx` on hosts without completion ports.
- Hand-written exports that followed the generated block in
  `src/shim/exports.txt` would have been dropped by the next
  `mkstubs.py` run.

## [0.3.0] - 2026-11-10

Windows NT 3.1 as a real target for current programs; latest 7-Zip,
WinRAR, CPU-Z and CPython; the ReactOS runtime. **by ages2001**

### Added
- **NT 3.1 loader support** (see `docs/NT31-NOTES.md`). REXSETUP / REXLDR
  turn these on automatically on NT 3.1 (`IatRelocate=auto`):
  - **IAT relocation** in rexpe. NT 3.1 binds imports by FirstThunk. Stolen
    imports get their own null-terminated descriptors, and a
    position-independent stub (the new entry point, also the first TLS
    callback) copies the bound addresses into the original IAT. Keeper names
    go into both the name table and the on-disk IAT.
  - **Descriptors merged per DLL name.** NT 3.1 binds only the first
    descriptor of a name. A descriptor whose every import is stolen is
    dropped.
  - **Uninitialised section tails zeroed** before any code runs. NT 3.1
    fills a section's VirtualSize beyond SizeOfRawData with the following
    file bytes; the stub keeps the TLS index slot.
  - **DLL subsystem version lowered** on NT 3.x (STATUS_INVALID_IMAGE_FORMAT).
- **REXCORE**:
  - **Forwarder resolution in GetProcAddress.** NT 3.1's own GetProcAddress
    does not follow forwarders such as the api-ms-win-* contract DLLs
    programs ship. A missing target falls back to REXSHIM.
  - **LoadLibraryExA/W override** (applies even where the host has the
    functions). Before Windows 7, `LOAD_LIBRARY_SEARCH_*` becomes
    `LOAD_WITH_ALTERED_SEARCH_PATH` or the system folder, and the image
    resource flags become `LOAD_LIBRARY_AS_DATAFILE`.
  - **UTF-8 in MultiByteToWideChar / WideCharToMultiByte** where the host
    has no `CP_UTF8` (NT 3.1). Firefox's XPCOM start-up reads its paths
    and `dependentlibs.list` as UTF-8.
  - **CreateThread / CreateRemoteThread** with `lpThreadId = NULL` (NT 3.1
    writes through it) and `STACK_SIZE_PARAM_IS_A_RESERVATION` before NT 5.
  - **VirtualAlloc** (NT 3.x): re-committing committed pages applies the
    new protection, as later Windows do.
  - **CreateWindowExA/W**: an `HWND_MESSAGE` parent becomes a hidden tool
    window where message-only windows do not exist (NT 3.x / 4.0, 9x).
  - **EnumDisplayDevicesA/W** on NT 3.x go to REXSHIM (the NT 3.1 export of
    that name has a different, callback-based signature).
- **rexpe, Winsock on systems without ws2_32**: imports by ordinal from
  `ws2_32.dll` are rewritten as imports by name when WSOCK32 serves them
  (the two DLLs number 10-12 differently), and an ordinal import that stays
  bound now counts as the descriptor's keeper (before, such a descriptor
  could be dropped and its ordinal imports left unbound).
- **REXSHIM software random generator** where CryptoAPI is missing (NT 3.x,
  95 before OSR2) for `RtlGenRandom` / `BCryptGenRandom` / `CryptGenRandom`:
  SHA-256 over a key seeded from kernel tables, clocks and timer jitter,
  re-keyed after each request. Weaker than an OS entropy source; documented
  as such.
- **`Neuter=dll:export[:argbytes]`** in `REXPKG.INI` (with `NeuterMaxTier`):
  the export's first instruction becomes `ret`. Firefox's mozglue DLL
  blocklist hooks `LdrLoadDll` in a way NT 3.1's loader cannot take, so
  `DllBlocklist_Initialize` is neutered there.
- **Delay-load imports**:
  - imports by ordinal of a function the host lacks (shell32 #155/#190,
    shlwapi #437, winspool #203, msi.dll) are rewritten as imports by name,
    so the delay helper's `GetProcAddress` reaches REXSHIM.
  - `msi.dll` is renamed to REXSHIM where Windows Installer is missing.
  - `tools/simrex.py` checks delay-load imports as well.
- **REXSHIM batch 14** (40 functions reached through delay loads, found in
  Firefox 115's xul.dll): CommandLineToArgvW, EnumDisplaySettings[Ex]W,
  EnumDisplayDevicesW, GetAncestor, GetGUIThreadInfo, GetLastInputInfo,
  GetCursorInfo, AnimateWindow, window-station / desktop calls, device and
  WinEvent notifications, AddFontResourceExW, GetFontUnicodeRanges,
  GetTextExtentPointI, SetLayout, the pixel-format calls, PrintDlgExW,
  GetDefaultPrinterW, IsOS and the msi calls.
- **COM apartments without OLE32's CoInitializeEx**: REXSHIM keeps a
  per-thread record, so `CoGetApartmentType` reports the apartment a thread
  asked for (Firefox asserts its MTA thread is an explicit MTA).
- **Long file names on 8.3 file systems**:
  - `LongNames=1` installs to a drive that keeps long names (NT 3.1: NTFS /
    HPFS), or stops with a plain message.
  - `PAYLOAD.RXA` carries the payload in one 8.3-named file
    (`tools/mkrxa.py`, `mkpkg.py --rxa`).
  - `REX_DATADIR` holds per-user data and TEMP on that drive.
  - REXSHIM falls back to its own special folders where SHGetFolderPath is
    missing.
- **ReactOS runtime** (`mkpkg.py --rosrt`, `tools/fetchpacks.sh`). From the
  ReactOS 0.4.15 release (LGPL / GPL): comctl32 6, gdiplus, msimg32, usp10,
  shlwapi, msvcrt, imm32. REXSETUP copies each next to the program only where
  the host lacks it, or lacks the export named in `ROSRT.INI`, and patches
  the copy.
- **REXSETUP**:
  - DLLs next to the program are judged by their own export table on disk.
  - `api-ms-win-crt-*` imports bind to an app-local `ucrtbase.dll`.
  - Program Manager groups take the program's own name, items are
    unquoted for NT 3.1, and a reinstall replaces items (`ReplaceItem`, or
    `DeleteItem` where Program Manager has no `ReplaceItem`).
  - The uninstaller accepts a quoted log path with spaces.
- **rexpe**: imports by ordinal (comctl32 #380/#381, shell32 #100) are
  redirected under their names. `rexpe_export_names` also lists ordinals.
- **REXSHIM batch 12** (≈140 functions):
  - NT 3.1's ANSI NLS calls over the wide ones.
  - Menu-item info, scroll info, DrawEdge / DrawFrameControl / DrawState /
    DrawTextEx / DrawIconEx / CopyImage.
  - CreateDIBSection, DIB colour tables, AlphaBlend / TransparentBlt.
  - Glyph and char-width queries.
  - The C-runtime and Rtl exports ReactOS's DLLs import from ntdll.
  - TrackMouseEvent, QueueUserAPC / QueueUserWorkItem / timer-queue timers.
  - Toolhelp A, SHGetMalloc, VariantCopy, ACE helpers,
    GetProcessMemoryInfo, LoadIconMetric, SHRestricted.
- **REXSHIM batch 13** (47 functions) for CPython 3.15 and OpenSSL:
  - DLL directories, CopyFile2, stack limits, PathCch*.
  - Waitable timers Ex, fibers through the host.
  - Winsock 2 send/recv over Winsock 1.1, UuidCreateSequential.
  - The rest return documented "not supported" results.
- **REXUNI batch 7** (56 functions): the *W layer of 7-Zip / WinRAR / CPU-Z /
  ReactOS DLLs on 9x (GDI text and font calls, metafiles, accelerators, MDI,
  hooks, atoms, resources, monitor info).
- **Packages**: `7ZIP` (7-Zip **26.06**), `WINRAR` (7.01, the last 32-bit
  release; 7.23 is x64-only), `CPUZ` (CPU-Z **3.02**).
- **Tools**: `tools/vmctl.py` (drives a running QEMU guest), `REXPROBE.EXE`
  (in-guest loader probe), and `vmtest.py --disk2 / --pkg-on-d`.

### Import-complete (simrex, real export tables of NT 3.1 / 3.5 / 3.51 / 95 / 98 / 2000)
- 7-Zip 26.06, WinRAR 7.01, CPU-Z 3.02, CPython 3.15.2 (embeddable, with an
  app-local UCRT) - all six systems, with the ReactOS runtime where needed.

### Notes
- AIDA64 8.40 is 64-bit only; of the target systems only XP x64 runs it.
- CPU-Z's and AIDA64's kernel drivers are XP-era NT drivers. Where they
  cannot load (9x, NT 3.x/4.0), the programs show what CPUID and the
  user-mode queries give.

## [0.2.0] - 2026-11-10

Firefox 115 ESR and the NT 5 surface for the oldest systems. **by ages2001**

### Added
- **rexpe_patch_ex2**: TLS preload (`TlsPreload`/`TlsHosts`: DLLs with
  implicit TLS become static imports of the host EXEs, because pre-Vista
  loaders allocate TLS only for modules present at process start);
  **delay-load renames** (a delay-imported DLL the host lacks is repointed at
  REXSHIM like a static one); wildcard renames (`api-ms-win-core-*` →
  KERNEL32); **PEB fix-up** for Windows 9x (`PebFix=1`: `mov r32, fs:[30h]`
  rewritten to REXCORE's NT-layout `RexPeb`, with base relocations).
- **REXCORE**: `RexPeb` (PEB / RTL_USER_PROCESS_PARAMETERS / PEB_LDR_DATA for
  9x), `Env=` from the profile (set before the program runs), overrides that
  apply even where the host has the function: `CreateProcessW`
  (STARTUPINFOEX → STARTUPINFO before Vista), `GetKernelObjectSecurity` /
  `GetSecurityInfo` / `GetNamedSecurityInfoW` (integrity labels are Vista+).
- **REXSHIM batches 9, 9b, 10, 11 + generated stubs** (≈ 420 new exports):
  the Windows 7 surface of Firefox 115 (CNG RNG and SHA-1/256/384/512/MD5 +
  HMAC in `rexhash.h`, tested against FIPS vectors; known folders; registry
  helpers; process-attribute lists; keyed events for Rust's `std`; locale
  names from the system's own ISO names); the NT 5 surface for 9x / NT 4
  (Rtl*/Nt* helpers, VerifyVersionInfo, RegisterWaitForSingleObject, Toolhelp
  W, job objects, cert chains, ScriptItemize/ScriptBreak); NT 3.x / 95 RTM
  (GetVersionEx, user-mode I/O completion ports, shlwapi Path*, COM memory and
  GUID strings, BSTR/VARIANT, Winsock 2 over WSOCK32 incl. getaddrinfo,
  GradientFill, environment blocks); `tools/mkstubs.py` generates
  argument-exact "not available" exports for 20 DLLs the oldest systems lack.
- **REXUNI batch 6**: 50 more *W functions for 9x (wsprintfW, profile
  strings, properties, console, registry, service/security failures).
- **Export databases for NT 3.5 and NT 3.51** (`tools/osexp/nt35.gz`,
  `nt351.gz`); every build is now load-checked on NT 3.1, 3.5, 3.51, 95, 98, 2000.
- **Packages**: `FF115` (Firefox 115 ESR), WINSIMD **1.3** in FLASH32 /
  FLASH10 / FF115 (`mkpkg.py --winsimd`), `comctl` and `winsimd` entries in
  `runtime/PACKS.INI`. Catalog grown to VLC and ages2001's own native apps
  (SWFNT / RetroWin / RetroPlayer); `[app:ff115]` / `[app:ff52]` added.
- **Runtime-pack payloads fetched from GitHub releases** (`tools/fetchpacks.sh`):
  the VC++ Redistributables AIO (abbodi1406/vcredist, VC++ 2005–2026, installs
  the Universal CRT on XP) and the .NET 2.0–3.5-for-9x installer
  (itsmattkc/dotnet9x). `runtime/PACKS.INI` now carries the real sources and
  silent switches. DirectX June 2010 and .NET 4.8/98 are packager-supplied
  (Microsoft / that repo's build).
- **vmtest.py** `--reuse` / `--put`: boot an installed disk again with
  replaced files (iterations without reinstalling).

### Fixed
- `GetProcessId` read InheritedFromUniqueProcessId (the parent's PID) instead
  of UniqueProcessId — found by Firefox 115's own IPC assertion on Windows 2000.
- REXSETUP's `PatchAll` walk re-patched files on FAT (a patched file gets a new
  directory entry later in the same FindNextFile walk); files are now
  collected first.
- The locale-name functions answered "en-US" for every unknown LCID.

### Validated on real systems (QEMU)
- **Firefox 115 ESR on Windows 2000**: UA `…NT 5.0…Firefox/115.0`, ES2020,
  BigInt, `Array.at`, `structuredClone`, WebAssembly, CSS grid, canvas 2D
  (`docs/img/ff115-win2000.png`). Also validates the VC++ 2015–2022 runtime there.
- **Firefox 52.9 ESR on Windows 2000**: page with ES2015 + canvas
  (`docs/img/ff52-win2000.png`).
- **7-Zip 24.09 on Windows 95 RTM**: file manager, folder list, menus
  (`docs/img/7zip-win95.png`).
- **Flash Player 32 on Windows 95 RTM with WINSIMD 1.3**: REXSETUP install,
  desktop shortcut, Add/Remove entry, `.swf` association, the WINSIMD VxD
  **live** after restart, and the player renders a SWF and runs its bytecode
  (`docs/img/flash32-win95.png`).
- **NT 3.1 (real image)**: REXSETUP (exit 0) installs an app and creates its
  **Program Manager group** (app + uninstall item) via DDE to PROGMAN; the REX
  GUI (REXCFG, Open Watcom subsystem 3.10) runs there (`docs/img/nt31-rex.png`).
  Confirms the fix for NT 3.1's `CreateProcess`, which does not strip quotes
  from `lpCommandLine`'s first token (REX now passes `lpApplicationName`).

### Fixed (NT 3.1)
- `CreateProcess` with a quoted exe path failed on NT 3.1 (its loader does not
  unquote argv[0]); REXSETUP, REXLDR and REXTDRV now pass `lpApplicationName`.

## [0.1.0] - 2026-11-10

First working foundation. **by ages2001**

### Added
- **Patcher v2 (rexpe)** — three robustness/correctness advances: a **keeper**
  placeholder (neutralise a stolen import with another import of the *same* DLL,
  so it binds on real Windows, not only kernel32); **single-pass multi-group**
  redirection (`rexpe_patch_groups` sends REXSHIM and REXUNI names to their own
  DLLs in one `.rex` section — no fragile re-patching); and **whole-DLL
  redirect** (`rexpe_redirect_dll`) for DLLs absent on the target (e.g. dwmapi).
- **REXSHIM.DLL** — implementations of 66 missing modern Win32 APIs:
  SRW locks, `InitOnce*`, `Fls*`, `GetTickCount64`, `EncodePointer`/`Decode`,
  `GetModuleHandleExA`/`W`, `GetLongPathNameA`, `GetFileSizeEx`/`SetFilePointerEx`,
  monitor APIs, `RegGetValueA`; **condition variables**
  (`InitializeConditionVariable`, `SleepConditionVariableCS`/`SRW`,
  `Wake`/`WakeAllConditionVariable` — validated through the patch path with a
  producer/consumer test); the **locale-name family** (`LocaleNameToLCID`,
  `LCIDToLocaleName`, `GetUserDefaultLocaleName`, `GetLocaleInfoEx`,
  `CompareStringEx`, `LCMapStringEx`); and process/module helpers
  (`QueryFullProcessImageNameA`, `SetThreadErrorMode`, `GetModuleFileNameExA`,
  `GetModuleBaseNameA`). Exported under exact Win32 names via a build-time
  generated `.def`. Built for x86 and x64.
- **rexpe / REXPATCH.EXE** — PE import-table rewriter that redirects a binary's
  missing imports to REXSHIM by appending a `.rex` section, without touching any
  OS file. Validated end-to-end against real binaries. Built for x86/x64/NT3.1.
- **REXCORE.DLL** — force-loaded runtime that spoofs `GetVersion`/`GetVersionEx`
  and wraps `GetProcAddress` for dynamically-resolved APIs. Built for x86/x64 and
  NT 3.1 (Open Watcom, exact exports via a wdis-derived EXPORT list).
- **REXUNI.DLL** — Win9x Unicode (*W) layer: working implementations of 56 wide
  APIs that convert to the ANSI form, replacing the non-functional 9x stubs —
  the file/module/environment/string/registry families **and** the
  window-system layer (RegisterClass(Ex)W, CreateWindowExW, Def/CallWindowProcW,
  Send/Post/Get/Peek/DispatchMessageW, Get/SetWindowTextW, the Char*W helpers,
  LoadString/Icon/CursorW, MessageBox(Ex)W, TextOut/DrawTextW). Validated
  through the patch path, including a fully-wide-API GUI window round-trip that
  also caught and fixed an A/W DefWindowProcW conversion bug. REXLDR/REXSETUP
  auto-redirect *W imports to REXUNI on Win9x (UniRedirect). Built for x86 + NT 3.1.
- **NT 3.1 REXSHIM** — the full 51-API shim now also builds for NT 3.1 via Open
  Watcom, exporting the exact Win32 names.
- **Real-app worked example** — official 7-Zip 24.09 downloaded, import-analysed,
  redirected (its GUI's `GetMonitorInfoA`/`MonitorFromWindow`, absent on NT4/95),
  packaged and installed; the patched File Manager launches through REX
  (docs/EXAMPLE-7ZIP.md, docs/img/7zip-rex.png).
- **REXLDR.EXE** — launcher: applies a profile, patches the app into a `_REX\`
  twin, deploys runtime DLLs, launches. Built for x86/x64/NT3.1.
- **REXSETUP.EXE / REXUNINS.EXE** — OS-aware install/uninstall. Program Manager
  group (app + uninstall items) on NT 3.x; Desktop shortcut + Add/Remove entry
  on NT4/9x+. `/S` silent mode. Full install↔uninstall cycle validated.
- **Runtime-pack application** — REXSETUP now reads a package's `PACKS.INI`
  (`apply_packs`) and runs each pack whose `MinTier..MaxTier` range covers the
  detected host, from `<instdir>\<id>\`, after patching and before shortcuts.
  Tier ranges resolve through the ordered tier table. See docs/RUNTIME-PACKS.md.
- **Complete honest catalog** — `catalog/COMPAT.INI` now covers the full target
  app list (22 entries) with a machine-readable `Status`
  (SUPPORTED/PARTIAL/OLDER/SELFPORT/WALL) and, for walls, the physical reason,
  so tooling reports limits as data rather than shipping broken profiles.
- **REXCFG.EXE** — per-app compatibility settings dialog.
- **REXPROP.DLL** — shell property-sheet handler adding a "RetroExtender"
  compatibility tab to the right-click Properties of `.EXE` and `.RXP` files on
  Explorer hosts (IShellExtInit + IShellPropSheetExt; self-registering via
  regsvr32). Shares its dialog and profile I/O with REXCFG. Built for x86/x64.
- **Icons** — `REXAPP.ICO` and a red-X `REXUNIN.ICO`, 32bpp + 16-colour, embedded
  in the binaries and generated by `tools/mkicons.py`.
- **Common runtime** — host tier/shell detection, self-contained INI reader,
  path/string helpers, pre-CRT-safe logging. Builds on Watcom and mingw.
- **Catalog & docs** — honest compatibility matrix, machine-readable catalog,
  sample profiles/package, architecture / build / profile-format / runtime-pack
  documentation.
- **Cross-build system** — `build/build.sh` driving Open Watcom (NT 3.x) and
  mingw-w64 (x86/x64).

### Known gaps / next
- NT 3.x builds of REXCFG and REXPROP (Open Watcom resource/COM handling); the
  REXSHIM/REXCORE/REXSETUP/REXUNINS/REXLDR/REXPATCH NT 3.1 builds are in place.
- Expanded shim API set (Unicode/`unicows`-class coverage for 9x, psapi, more).
- QEMU per-tier boot validation across the remaining supplied disk images
  (NT 3.1 and Win95 boots confirmed; 2000/XP/NT4 boots pending).
