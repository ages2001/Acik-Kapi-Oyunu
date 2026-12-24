f='/home/claude/wt/integ/STATUS.TXT'; s=open(f).read()
i=s.index('Marks used below')
new='''RetroExtender (REX) - work status
by ages2001
State of: 2026-12-23, evening (sections A and B).  This is a development
state on the way to 1.0, not the release.  Sections 1 - 4 are the notes of
18 December and earlier, kept for their details; where they differ from A
and B, A and B are right.

"Seen" below means: run in QEMU on that system and looked at (pictures,
logs).  Speed in QEMU without hardware support is far below a real PC.


======================================================================
A. DONE AND SEEN SINCE 18 DECEMBER
======================================================================

Windows NT 3.1 - programs
  * Tools: 7-Zip (also files dropped from File Manager), Notepad++, HxD,
    Process Explorer, Everything, WinRAR and PeaZip (original set-ups),
    IrfanView, UltraISO, Winamp, ImDisk (RAM disk), CPU-Z, GPU-Z,
    CrystalDiskInfo (S.M.A.R.T. through the disk's driver), Rufus 4.16,
    BOOTICE, balenaEtcher's own list of drives, Media Player Classic.
  * Office 2007 Enterprise: original set-up; Word (typing, save, open),
    Excel (sheets, charts), PowerPoint (themes, slide show).
  * Chrome 159 (win32): window, pages over HTTPS.  Slow in QEMU.
  * Visual Studio Code 1.83.1: original set-up, editor, commands, terminal,
    search, Git views; Python 3.8, Node.js 14 - 18 and Git in its terminal.
  * .NET Framework 2.0 SP1, 3.5 SP1, 4.0 and 4.8 with their original
    set-ups; C#, Visual Basic and JScript compilers, MSBuild, Windows Forms,
    WPF with 3D.  Windows Installer (Wine 11) as a program and a service.
  * Visual C# 2008 Express SP1: original set-up, start page, new project,
    form designer, code editor, Properties, Solution Explorer.
    Build and F5 do not work yet (see B).
  * Eclipse 4.9 and NetBeans 9.0 (Java 8 / 9): project, editor, run,
    breakpoint, stepping, variables.
  * Microsoft Store packages (x86): Hill Climb Racing 1.41.1 plays;
    Windows 10's Calculator (2016) works; Windows 11's Calculator opens.
  * Windows XP's and 2000's own programs and games, among them Calculator,
    WordPad, Character Map, Task Manager; Solitaire, Spider, FreeCell,
    Hearts, Pinball, Minesweeper.
Windows NT 3.1 - games and emulators
  * Undertale's demo, Mario Forever 6.11, Cave Story, Plants vs. Zombies
    (trial), GTA 2's demo, Asterix & Obelix XXL 2's demo, Chocolate Doom,
    Minecraft 1.16.5's demo world (slow in QEMU), MultiMC's window.
  * Snes9x, BlastEm, ePSXe (its window and settings), DOSBox 0.74-3,
    QEMU 7.2, 86Box 4.3 and our 32-bit build of 86Box 7.0 (FreeDOS started
    in each of the last four).
Other systems
  * Windows 95, 98, NT 4.0, 2000: Rufus 4.16 wrote an image to a USB stick,
    every sector compared; disks and sticks are listed right in Rufus and
    balenaEtcher's list; BOOTICE on 98, NT 4.0 and 2000.
  * CrystalDiskInfo on 98, NT 4.0 and 2000.
  * Windows XP / Server 2003: signatures with SHA-256 are recognised.

In the common layer
  * OLE32, RPCRT4, OLEAUT32, MSXML3, CABINET, RichEdit, GDI+, MSI, DirectShow,
    XAudio, DirectMusic, riched32 and more from Wine 11 instead of
    ReactOS 0.4.15.
  * Direct3D 9 with shaders 2.0 / 3.0, Direct3D 11 at feature level 9_3,
    OpenGL 3, DirectSound effects, WASAPI; all drawn or mixed by REX itself.
  * The whole list is in CHANGELOG.md under "Unreleased".

This build
  * Built completely (x86 and x64); tools/verify_build.py and checkconv.py
    without a complaint.  Tried after the merge on NT 3.1 only: 7-Zip,
    Notepad++, HxD.  What is listed above was seen with builds of the last
    days; it was not all repeated with this one.


======================================================================
B. MISSING, OPEN, NOT RIGHT YET
======================================================================

Known faults of this build
  * HxD on NT 3.1 shows "Failed to write ImageList data to stream." several
    times at its start; after OK it works.  (new fault, being looked for)
  * Notepad++ on NT 3.1: the band beside the tabs is black instead of grey.
    (new fault, being looked for)
  * Visual C# 2008 on NT 3.1: "Build" ends with "Unspecified error", F5 with
    "The debugger cannot continue running the process."  In "New Project" the
    template groups are missing and two buttons are black.
  * Windows 11's Calculator lacks its menu button.
  * REX's MSVCRT.DLL writes text files opened with ccs=UTF-8 wrongly; Wine
    11's is right and will take its place after tests.
  * Windows XP's Internet Games do not start.
  * 86Box 7.0 (our build) sometimes ends with a damaged heap.
  * Task Manager of XP: selection grey instead of blue at the start.

Not finished
  * GUI: lists with groups, AutoComplete, pictures of the common controls'
    newest version (move from ReactOS's to Wine 11's COMCTL32).
  * An HTML engine for programs that show web pages inside their window
    (planned: Wine's MSHTML with Gecko as an optional package).
  * VS Code: extensions (.vsix, marketplace), F5, tasks.
  * Most of the NT 3.1 list above on NT 3.5, 3.51, 4.0, 95, 98, ME, 2000, XP
    and XP x64.
  * .NET 4.8: native images (NGEN); .NET on systems other than NT 3.1.
  * Office 2007 SP3, the latest official Office that is not a Store app.

Not started or not seen yet
  * Visual Studio 2008 / 2012 and later, Lazarus, Code::Blocks, PyCharm,
    IntelliJ, CLion, Rust, Go and the other languages of the list.
  * Steam, Epic Games, Discord, Teams, Zoom, WhatsApp, AnyDesk, OBS.
  * VirtualBox, VMware, Virtual PC, PCem, Bochs; Hyper-V cannot run here.
  * Firefox's newest, Opera, MyPal, Supermium, all Internet Explorers.
  * Flash Player's versions with the wished games, Shockwave.
  * Unity, Unigine, Unreal, GameMaker Studio, 3DMark and other benchmarks.
  * Acrobat, Foxit and modern PDF readers; Claude, ChatGPT, Gemini desktop.
  * Roblox / Blox7, Minecraft 26.4.1 and Deltarune (64-bit: XP x64 only),
    Minecraft Bedrock (has to be supplied by the user).
  * Games of Vista and 7; Notepad, Paint and other Store apps of 10 / 11.
  * IDM, AIDA64, StarWind, Daemon Tools, DiskGenius, K-Lite, EasyBCD.
  * The v1.0 package.

The display driver WINVBE (more colours on NT 3.1) is optional and is not
part of this package.


'''
open(f,'w').write(new+s[i:])
