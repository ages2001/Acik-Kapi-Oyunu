# Worker `java`: Java itself (all versions) and Minecraft

Read `/home/claude/sr/BRIEF.md` first (rules, tools, honesty rules - all binding). `source /home/claude/out/java/env.sh` in every shell call.
REPO=/home/claude/wt/java (branch wk-java), VM=/home/claude/vm/java (NT 3.1), OUTDIR=/home/claude/out/java, scratch /tmp/java, REXSHIM batches **260-279**. Disk is short (about 9 GB for everybody):
download one version at a time, delete what is done.

## The user's words
"Minecraft Java and Bedrock editions will be there. Also Java itself: all its versions and all JREs / JDKs have to work." Test priority NT 3.1; the `os` worker does Windows 95 / 98 / NT 4 / 2000 / XP later and takes over
your list, so write down in docs/EXAMPLE-JAVA.md (new) how each version is installed and tested.

## 1. Java
Versions with a 32-bit Windows build (checked 2026-12-22):
* Zulu (cdn.azul.com/zulu/bin/, listing saved in /tmp/zl.html): x86 `win_i686` for 7 (e.g. zulu7.56.0.11-ca-jdk7.0.352), 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19 (20 only early access); JRE and JDK, ZIP and MSI, with JavaFX (`ca-fx-`) for 8, 11, 13, 15, 17, 18, 19
* BellSoft Liberica (download.bell-sw.com/java/<ver>/bellsoft-jdk<ver>-windows-i586.zip): 19.0.2+9, 20.0.2+10, 21.0.5+11, 21.0.9+15 answer 200. 22 and later: no x86 build found; OpenJDK removed the port in 24. So 22+ is for XP x64 (x64 builds exist).
* OpenJDK reference builds: download.java.net/openjdk/jdk7u75/ri/openjdk-7u75-b13-windows-i586-18_dec_2014.zip, jdk8u44/ri/openjdk-8u44-windows-i586.zip
* Sun's own installers (their licence allowed passing the runtime on unchanged), from archive.org with its MD5: tucows_194327_Java_Runtime_Environment (j2re-1_4_2-windows-i586.exe, d6b97af94c53d64680105506a76fe3a7),
  java-re-5.0-update-6, java-se-runtime-environment-7-update-1-windows-32-bit; look there (advancedsearch) for 1.1.8, 1.2.2, 1.3.1, 6. Check the Authenticode signature of Sun / Oracle where there is one
  (osslsigncode); one without a valid signature is only used when the MD5 is confirmed by a second independent source. No account needed anywhere, none is made.
Order: 8 first (JRE by its MSI, JDK), then 7, 6, 5, 1.4.2, 1.3.1, 1.2.2, 1.1.8, then 11, 17, 21, then 9, 10, 12-16, 18-20. The office worker's downloads of Zulu 8 / 11 / 17 and a first test program are in /tmp/office/java (copy, do not move), packages/JAVA8 exists.
For every version: installer (icon / Program Manager group, Java Control Panel where it has one), `java -version`, a test program of ours (one source per language level; put it into src/test/java) that checks: console text with
accents, files and folders with long and non-ASCII names, NIO file watching / memory-mapped files, random access > 2 GB offsets, threads and timing, sockets and NIO selectors on the loopback, process start with pipes, environment,
time zone and locale data, preferences (registry), fonts, AWT + Swing windows (all common controls, Windows look and feel, file dialog, tray icon, clipboard, drag and drop, printing dialog), images, sound (javax.sound over AUDIONT),
Java 2D drawing compared pixel by pixel with the same program under Wine, HTTPS with the JRE's own TLS (network set-up: docs/NETWORK.md, /home/claude/out/net/STATUS.md), JNI, the client and server compilers (C1 / C2) under load, GC with a 256 MB heap,
crash-free exit. JDK tools: javac, jar, javap, javadoc, jconsole, jshell, jlink, jpackage's launcher, keytool. The demos in the JDK (SwingSet2, Java2D, Notepad) opened and looked at. No GUI errors: compare with Wine.
Then real programs on Java, for the breadth: a few free ones (e.g. JEdit, muCommander, FreeMind, an SWT program) if time allows.

## 2. Minecraft Java Edition - official files only
The user's own archives (Minecraft18_*) are a repack with a way around accounts: not used (decided). What we use:
* The official PC Gamer demo /home/claude/dl/demos/mcpcg/minecraft_pcgdemo.exe (Beta 1.3_01).
* Mojang's own servers: https://piston-meta.mojang.com/mc/game/version_manifest_v2.json -> version JSON -> client.jar, libraries, natives, assets (check each SHA-1). Start the client with its official demo switch **`--demo`** (from 1.3.1 on) as the
  JSON's `is_demo_user` rule does. Only the demo: never a full game without an account, no account is created, nobody's name is used. Write a small free launcher class or a script for it, in tools/ (it downloads on the user's side; no game file goes into the repo).
* Order: 1.8.9 (LWJGL 2, OpenGL 1.x/2.1), 1.12.2, 1.7.10, 1.5.2, 1.3.1, then 1.16.5 (LWJGL 3 / GLFW), 1.17.1 (Java 16), 1.18.2 / 1.20.4 (Java 17), 1.20.6 / 1.21.11 (Java 21 x86: Mojang's lists still name `natives-windows-x86` for them). 26.1 and later need Java 25 = 64-bit only
  (XP x64, later). Natives of 1.8 / 1.12.2 / 1.16.5 lie in /home/claude/dl/mc/natives; their imports are all known to REX, GetDeviceGammaRamp / SetDeviceGammaRamp and the wgl* names are there only as "not available" in the import check of NT 3.1.
* Goal per version: title screen, demo world created, a few minutes in the world, sound (OpenAL), window and full screen switch, quit cleanly; screenshots; frames per second measured.
* OpenGL: REX's OPENGL32 is Mesa 8.0.5's software rasteriser (OpenGL 2.1, tools/mkgl.sh, src/opengl). Minecraft from 1.17 on asks for **OpenGL 3.2 core**: that needs a newer Mesa (softpipe gives 3.3; llvmpipe with LLVM's just-in-time compiler is many times faster and needs SSE2,
  WINSIMD enables that on NT 3.x). Look at what is practical: building Mesa's gallium for i686 with mingw-w64, or MSYS2's i686 packages (repo.msys2.org, mesa + llvm; REX prepares them like every other DLL). It becomes an additional runtime DLL that is chosen when a program asks for a
  context above 2.1, or always when it is faster. The `games` worker owns src/opengl and src/dx: tell the coordinator in STATUS.md before you change files there.
* MultiMC (the user's /mnt/user-data/uploads/04e621ad-mmc-develop-win32.zip): its window, settings, instance creation, Java detection. Log-in needs the user's own account: stop there.
* The current official Minecraft Launcher (MinecraftInstaller.exe / the legacy launcher MSI from Mojang's launcher download page): install, window up to its log-in page.

## 3. Bedrock - what is possible, later
Bedrock for Windows was a UWP program (32-bit package too) up to 1.21.11x and is a 64-bit-only GDK program since 1.21.120; both come only through the Microsoft Store with a licence, so nothing is downloaded for it. Free and official is the Bedrock Dedicated Server
(x64 only, link from https://net-secondary.web.minecraft-services.net/api/v1.0/download/links): that one is for XP x64 and is on the `os` worker's list. The UWP layer itself (AppX packages, Windows Runtime activation, CoreWindow, XAML) is planned as its own piece of work: not yours now.

After every item: a line in $OUTDIR/STATUS.md, screenshots `$OUTDIR/NN-what.png`, small commits. Do not go past an open bug; fixes generic in the common layer.
