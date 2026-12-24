# java : status (branch wk-java, REXSHIM batches 260-279)

Updated 2026-12-22 20:42.  Merged with master 245d7d7a (d61aeeb5).

**Order (coordinator, 16:56):** 1.8.9 demo world with pictures; 1.16.5 with --demo; Java 6, 7, 11, 17, 21; then OpenGL 3.2 core for 1.17 to 1.21.11 (a short plan with sizes and speed here before starting).

## Newest first
* **20:41 Java 21 runs on NT 3.1 (Liberica 21.0.13.1 x86 JRE, build of 17 Nov 2026):** `java -version` and JCON1 so far every check ok (28).
* **20:33 Java 17 runs on NT 3.1 (Zulu 17.0.21.1 x86 JRE):** JCON1 38 of 38, JCON2 18 of 20 with sound, JCON3 16 of 17. The two: Java 17 and later wait for sockets through \\Device\\Afd (as Rust programs do), which NT 3.1 has not: written (batch 264, c3486e66; probe AFDTEST 27 of 27 under Wine), not run on NT 3.1 yet. The third: the watched folder (dbfe6361, not repeated yet).
* **20:22 Java 11: console tests done:** 38 of 38, 20 of 20, 16 of 17 (the watched folder).
* **20:12 Java 11 runs on NT 3.1 (Zulu 11.0.33.1 x86 JRE):** `java -version`, then JCON1 (26), so far every check ok. Before, 11, 17 and 21 all ended before their first line: they read the version of DBGHELP through a pointer that REXSHIM answered with NULL.
  Fixed for every program that reports its crashes: batch 263 (2fca8d30), DBGHELP from the export tables and the stack in memory. 17 and 21 run after it, unattended.
* **19:52 Java 7u75: console tests done.** JCON1 38 of 38 (25), JCON2 20 of 20 **with sound: 440 and 660 Hz are in the recording of the AC97 card (AUDIONT 1.2)**, JCON3 15 of 17, the two others only because of a folder an earlier run had left (the test cleans up now).
* **19:47 Java 7 (OpenJDK reference build 7u75, x86, JDK from its ZIP):** `java -version` works on NT 3.1; the console tests are running (JCON1 to 3), then the same for 11, 17 and 21, unattended.
* **19:45 OpenGL 3.2 core on NT 3.1, first run:** GL3TEST gets a context "3.3 (Core Profile) Mesa 24.3.3 | softpipe | GLSL 3.30" through REX's OPENGL32.DLL, compiles its shaders and draws. The block shader over 640 x 400: 7 to 15 s in QEMU.
  Open: (1) every context takes about 200 MB of virtual memory for softpipe's texture caches (two tests at once: "Out of Virtual Memory") - needs a build of our own with smaller caches; (2) the picture on the screen was plain grey where a blue mix was expected: being looked at.
* **19:27 Minecraft 1.16.5 stopped at 69 % of its loading screen (24):** with -Xmx384m on 512 MB the guest was paging (39 % idle, 20 disk operations a second). Again with 640 MB and a smaller heap, in a long gap.
* 19:09 Minecraft 1.16.5: window and loading screen (23).

## Items
| # | item | SEEN on NT 3.1 | open / next |
|---|------|----------------|-------------|
| 1 | Java 8 (Zulu 8u514 x86 JRE, from its ZIP) | `java -version` (00). Console: JCON1 38 of 38, JCON2 (level 1.4) 20 of 20, JCON3 (level 7) 16 of 17. AWT (02): window, menus, all controls, canvas with text and pictures, file dialog, dialog, clipboard. Swing, Metal look (03-05): all six tabs, menus, tooltips, combo list, file chooser with its details view, colour chooser, message boxes | JCON3's watched folder saw REX's _REXLFN.TXT: fixed (80bd04a2), not repeated yet. Windows, Motif and Nimbus looks. Printing, tray icon, drag and drop. The JRE by its MSI, the JDK. Euro sign: a box, NT 3.1's Arial has none |
| 2 | **Minecraft 1.8.9, official client, `--demo`: a whole round** | Loading picture (07), title screen (08), "Loading world" (09), first frame (10), "Minecraft Demo Mode" over the world (11), first view (11a), the world (12), **inventory** (13), sky, chat, achievement (14), F3 (16), walked forward (17), turned with the mouse (18), game menu (19), back at the title (21), **full screen with F11** (22), Quit Game: "Stopping!", back at Program Manager, nothing left behind. **15 and 20 are the pictures the game took of itself with F2** (640 x 400, all colours, as REX's OpenGL drew them on NT 3.1). Mouse and keyboard work | Sound (AUDIONT gets installed at the next boot). Slow in QEMU: 5 to 90 s a frame, most of it Java's own code of the game's server thread |
| 3 | **Minecraft 1.16.5, official client, `--demo`** (Java 8, LWJGL 3 with GLFW, OpenGL 2.1) | The window and the loading screen "MOJANG STUDIOS" with its bar (23), 79 minutes after the start in QEMU on the full host: the game optimises its data converters in a second thread for most of that time | title screen, demo world: going on. Found on the way: a library prepared at run time was starved by the program's other threads (fixed, b6e2d046, not in this run yet) |
| 4 | **OpenGL 3.2 core for 1.17 and later** | Not on NT 3.1 yet. Under Wine: REX's OPENGL32.DLL gives a 2.1 context from Mesa 8 and a 3.2 core context from Mesa 24 in one process, GL3TEST 23 of 23 | first run on NT 3.1 after the 1.16.5 run |
| - | IPv6 sockets over IPv4 (batch 260) | V6TEST 34 of 34, WS2TEST 62 of 62 | - |
| - | Pictures with colour masks, true-colour view (shimapi17.c, batch 261) | BFTEST through REXLDR 157 of 157; the system alone 10 of 49 | - |
| - | The shell's namespace, IShellFolder (batch 262) | NSPTEST 41 of 41 | the contents of the network folder were not looked at |

## Plan for OpenGL 3.2 core (Minecraft 1.17 to 1.21.11), written before starting
* **The shortest way found: a finished 32-bit build of Mesa 24.3.3 without LLVM** - MSYS2's package mingw-w64-i686-mesa 24.3.3-1 (repo.msys2.org, 6.7 MB packed, MIT licence): OPENGL32.DLL 0.2 MB and LIBGALLIUM_WGL.DLL 17.7 MB
  (17 MB of address space), with libwinpthread, libsystre, libtre, libintl, libiconv, zlib1 (2 MB together). It is linked against MSVCRT.DLL (not UCRT), subsystem 4.0. From the system it wants KERNEL32 67, MSVCRT 94, USER32 17, VERSION 3, GDI32 4
  functions and api-ms-win-core-synch (WaitOnAddress, condition variables). OpenGL 3.3 core, GLSL 3.30, driver softpipe.
* **Checked under Wine** with a new test, src/test/gl3test.c (3.2 core context by wglCreateContextAttribsARB, GLSL 1.50, geometry shader, instancing, framebuffer objects, fences ...): 23 of 23.
* **Speed (host, Xeon 2.1 GHz, one processor):** the block shader of 1.17 (texture x light map x colour, fog) over 640 x 400 takes 125 ms, four layers 606 ms: about 2 million pixels a second, so 3 to 5 pictures a second on a fast PC, 5 to 30 s for one in our QEMU.
  softpipe interprets shaders. llvmpipe (compiles them) would be 20 to 50 times faster, needs LLVM: an own build with MSYS2's static LLVM for i686 (260 MB packed), about 40 MB of DLL. That is the second step, if the first one works.
* **How a program gets it (written 18:30 to 19:05, commits 182e564d, b0c3a5fb):** the present OPENGL32.DLL (2.1, 3 MB, fast) stays the only one a program sees. When it is asked for a context of version 3 or later it loads REXGL3.DLL and REXGAL3.DLL (runtime/gl3, tools/mkgl3.sh,
  from ROSRT on demand) and passes on to them; no profile needed. Their pictures go through dxscreen.c, too. The set is not in git (18 MB): fetchpacks.sh gets it.

## Answers to the coordinator's message of 16:17
* **Blue screen (STOP 0A, 80116C6F):** one case only. It was not my usual C: disk but a copy of `games`' 256-colour image (w31c.raw, of 02:13) with `-vga cirrus`, io_uring, first boot. That QEMU is stopped. My usual disk
  booted right afterwards with io_uring: logon screen after 21 s, desktop 14 s later (16:18). I have not tried the copied image again, so whether the image, the card or io_uring was the reason is not known. If it comes again I start with AIO=threads and write it here.
* **Why Minecraft's title screen had plain nearest colours:** it does go through SwapBuffers -> dxscreen.c, but dxscreen.c asked GetDeviceCaps for the depth of the screen and got 32 bits: my true-colour view (batch 261) is on in every
  process that has AWT.DLL, and LWJGL loads it. So the frame went out as a 32-bit picture and shimapi17.c took the nearest colours. Fixed in 54a7998d: OPENGL32.DLL and REXDX.DLL get the display's own numbers. Seen on NT 3.1 (07, 08).

## Announcement for `games` (src/dx/dxras.c, commit 54a7998d)
Two small changes in your rasteriser: (1) blending with a colour mask without alpha (separate alpha blending, or glColorMask(1,1,1,0)) uses the plain blending loop with the old alpha kept instead of bop()/factor() for every pixel;
(2) a combiner stage "texture times one constant" has its own loop. Reason: Minecraft's title screen (panorama drawn 64 times, blurred 7 times) took 58 s for one frame in QEMU, 97.5 % of it in OPENGL32.DLL. runtime/rosrt/opengl32.dll is built from it.

## Answer: through which GDI call does Java draw its pictures?
* **Swing (every look): `SetDIBitsToDevice`** on the window's DC, 32-bit BI_RGB pixels from Java's own back buffer in main memory (AWT.DLL, GDIBlitLoops.nativeBlit; read in the disassembly). In REXSHIM that is
  rex_SetDIBitsToDevice -> show17 -> present17 -> conv17 -> fewto17 (shimapi17.c), and fewto17 takes the nearest colour. That is the place. One call carries the whole dirty rectangle of the window: flat areas, text and
  pictures together, so "is this a picture?" cannot be asked per call. What could be asked: does the colour of a pixel cover much of the rectangle (a flat area: nearest colour, or buttons and text get speckles) or is it rare (a picture: dither).
  With an ordered matrix the position has to be the one on the screen (dx + x, dy + y), because Swing repaints in pieces.
* Anti-aliased text and pictures drawn straight into a window (AWT canvas) come as a 32-bit DIB section made with colour masks: `BitBlt` from it (GDIWindowSurfaceData, lock and unlock) - syncfew17 / the in-place sections.
* Printing: `StretchDIBits`.
* Minecraft: not GDI but OPENGL32's SwapBuffers (src/opengl/rexwgl.c -> src/dx/dxscreen.c, the `games` worker's).

## Notes for the coordinator
* **The dithered pictures must be looked at 1:1.** Made smaller or squeezed (JPEG) the patterns turn into wrong colours (magenta skies, yellow hands); the pixels are right: the mean of 22 is the same sky and grass as in 15.
* **A frame longer than one second stops a game's clock** (Minecraft's timer throws such a frame away, so no click arrives). For that I have /tmp/java/slowmo.py: it saves the state of the running VM (345 MB, 3 s), starts QEMU again with `-icount shift=0`
  and goes on from there: the guest then sees a processor of 1000 MIPS, whatever the host manages. Booting with -icount takes over 7 minutes, this way the boot is at full speed. Pictures of a game taken so show what the game shows on a fast machine; its speed in QEMU says nothing.
* 10:35: the kernel ended a `python3` process of 2.2 GB (pid 7564) for lack of memory while my Java test ran under Wine. It was not one of mine; perhaps a worker misses it. My Java runs on the host are limited to -Xmx200m since.
* My VM image had no TCP/IP: installed through Control Panel with the distribution files and the RLTKLANT driver the `net` worker had unpacked (copied, not moved); NTDETECT.COM patched with tools/ntdetisa.py.  A copy of that clean C: is /home/claude/vm/java/w31net.gz.
* I changed the `net` worker's file src/shim/shimapi183.c (IPv6 hook, recv on datagram sockets).
* For the `games` worker (I changed two places in src/dx): Direct3D 9's and 8's structures are packed to 4 bytes on x86 in Microsoft's headers, Open Watcom's d3d9type.h does not say so. D3DADAPTER_IDENTIFIER9 was 1104 bytes instead of 1100 (IDENT8 1072 instead of 1068), and GetAdapterIdentifier cleared 4 bytes behind the caller's buffer: AWT.DLL of Java 8 ended with a stack cookie failure (c0000409).
* For the `os` worker: Java 7 and later in a Windows 7 mode needs AF_INET6 sockets. On systems with WS2_32 but no IPv6 (98, ME, NT 4.0, 2000, XP without it) batch 260 is not bound yet: use CompatMode=WINXP there or -Djava.net.preferIPv4Stack=true.
* The packaging needs runtime/gl3 (tools/mkgl3.sh) from now on for OpenGL 3; `vm.py deploy` does not copy it, I put it into ROSRT by hand in my VM.
* My mistake, please pass on: between 11:58 and 12:05 I ended hanging debuggers three times with `pkill -f "gdb -q -batch -x /home/claude/sr/ntg.py"`. That pattern fits the debugger of every worker that uses ntg.py, so a debugger session of somebody else may have been ended then. I do not know whether one was. Since then I stop only my own processes by their number.
* build.sh `loader` does not build REXLDR.COM, `setup` does. With only one of the two rebuilt they carry different numbers of the way of preparing programs, and each prepares again what the other prepared: every start of a program takes minutes. My /home/claude/out/java/b.sh builds both whenever the number changed.
* For the `office` worker (idea, not done): RICHED20 of Wine shapes all text with Uniscribe ("treating all non-password text as complex for better testing", wrap.c). With simple text drawn by ExtTextOutW, REX's fallback font would reach RichEdit (the euro sign in a Java TextArea is a box) and it would be faster.
