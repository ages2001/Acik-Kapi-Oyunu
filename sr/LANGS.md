# Programming languages and IDEs (user, 23 Dec 10:34: "IDE programlari ekle ... ve diger tum dilleri de ekle hem kendileri hem de cesitli ideleri")

For every OS, NT 3.1 first. Test of a language: its own set-up (if it has one), compile + run a small program (console; a window where the language has one), a program that reads a file and uses a thread.
Test of an IDE: start, new project, type, build, run, stop at a breakpoint, save, open again; GUI without faults. Pictures.
A version that is 64-bit only: last 32-bit version on the 32-bit systems, the newest on XP x64.
Licences: free editions and official trials only; no account data typed in, no keys.

Reachable from here (tried 10:36): download.jetbrains.com, archive.eclipse.org, archive.apache.org (NetBeans, Maven, Ant), nodejs.org, go.dev/dl.google.com, static.rust-lang.org, strawberryperl.com, windows.php.net,
downloads.freepascal.org, download.lazarus-ide.org, julialang-s3, cran.r-project.org, repo.msys2.org (mingw32), winlibs.com (page), download.qt.io, ziglang.org, downloads.dlang.org, erlang.org, downloads.haskell.org,
download.mono-project.com, builds.dotnet.microsoft.com, lua.org, cdn.azul.com (Zulu JDK, x86 too), repo.maven.apache.org, python.org, conda-forge win-32, community.chocolatey.org. Refused: nim-lang.org (403), GitHub releases, SourceForge.

| Who | What |
|---|---|
| `games` (has Java and Minecraft) | NetBeans, Eclipse, IntelliJ IDEA Community, PyCharm Community, CLion (trial: stop at the licence page), Android Studio (last 32-bit), BlueJ/jEdit; Kotlin, Scala, Groovy, Clojure, Maven/Gradle/Ant |
| `apps` | VS Code (its list already), Code::Blocks, Dev-C++, Qt Creator, Lazarus, Geany, SciTE, Notepad++ with a compiler, Arduino IDE 1.8; Python with IDLE, Thonny, Spyder; Node.js, Electron tools |
| `main` (me) | Visual Studio (2008 / 2010 Express ... 2019), MSBuild, .NET SDKs, C#, VB, F#, Mono, SharpDevelop, LINQPad; Windows SDKs, MASM |
| `os` | the compilers without windows on all systems: GCC/MinGW-w64, Clang/LLVM, TCC, Open Watcom, MSVC tools, Rust, Go, Free Pascal, D, Zig, Nim, Perl, Ruby, PHP, Lua, R, Julia, Erlang, GHC (last 32-bit), Tcl |

Order: after the point you are at now, one language or IDE between two bigger items. Disk of the host: 1.6 GB free; one download at a time, delete your own copy when it is on the guest.

# Added 10:37 (user): dropping files, DrawEdge, PDF readers, AI desktop tools
* Files dragged from File Manager / Explorer onto a program (WM_DROPFILES, IDropTarget) and out of a program (IDropSource): `main` tests 7-Zip on NT 3.1, then `apps` in each program that takes files.
* DrawEdge / DrawFrameControl against the system's own drawing: `main`.
* PDF: Acrobat Reader DC, Foxit, SumatraPDF, PDF-XChange, Nitro, Okular: `apps`.
* AI: Claude, ChatGPT, Gemini desktop, Copilot, Cursor, LM Studio, Jan, GPT4All, Ollama: first find out which have a 32-bit version; the others on XP x64: `apps` / `os`. No account data typed in.

# Added 10:43 (user): shops and game engines
* Steam, Epic Games Launcher (to the login page): `apps`.
* GameMaker Studio 1.4 / 2 (YoYo Games; Undertale, Deltarune), Unity, Unreal Engine, Unigine (Heaven, Valley, Superposition), Godot, Construct, Clickteam Fusion, RPG Maker - editors and programs made with them: `games`.
  Last 32-bit version on 32-bit systems, the newest on XP x64.

# Added 10:44 (user): benchmarks
* 3DMark 99 / 2000 / 2001 SE / 03 / 05 / 06 / Vantage / 11 / the present one, PCMark, Geekbench, Cinebench (R10 - R23), PassMark, FurMark, Novabench, UserBenchmark, SuperPi, wPrime, y-cruncher, Prime95, CrystalMark: `games` the 3D ones, `apps` the others.
  Free / basic editions only, from their makers or a host of the makers' choice; what needs a graphics chip shows a fitting message in the VM.

# Added 10:48 (user): Flash
* Macromedia and Adobe Flash Player, all versions (2 - 32: the stand-alone player, the ActiveX control in IE, the plug-in in Firefox / Opera), projectors; tested with the user's list: Super Mario 63, Final Fantasy Sonic X, Sonic RPG, MMS RPG,
  MegaMan Virus Mission and others: `games`. Only from places that give them away freely; what cannot be had from here is written down for the user to attach.

# Added 10:50 (user): every Internet Explorer, 16, 32 and 64 bit
* 16-bit: IE 2 - 5 for Windows 3.1x (NT 3.x / NT 4.0 run them in NTVDM; the user's own IE16WIN repository has the 3 / 5 port to Windows 3.0 - not to be mixed up with REX). 32-bit: IE 1.0 (Plus! 95), 1.5 (NT), 2, 3, 4, 5, 5.5, 6, 7, 8, 9, 10, 11.
  64-bit: IE 6 - 8 of XP x64 / 2003 x64, then 9 - 11 x64 on XP x64. Each: its own set-up, a page from the local relay, a page of the internet, options, printing preview. `apps` (IE 9 and 11 were on its list already); `os` tests on 9x / NT 4.0 / 2000 / XP.

# Added 10:50 (user): Opera and all other browsers
* Opera 3 - 12.18 (Presto) and Opera 15 up to the newest, Netscape 1 - 9, Mozilla Suite / SeaMonkey, K-Meleon, Safari 3 - 5.1.7 for Windows, Firefox all lines (ESR 52, 115, newest), Pale Moon, Basilisk, MyPal, Waterfox, LibreWolf, Brave, Vivaldi, Edge, Yandex, Maxthon, Lynx, Links, Dillo, NetSurf, OffByOne, Arachne-like small ones: `apps`.
  browsers.evolt.org is open from here (old versions of all of them).
