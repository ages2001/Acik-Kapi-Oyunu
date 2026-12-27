# Example: Java on Windows NT 3.1

**by the Retro Driver Consortium (initial development: ages2001)**

Which Java runs, how it is put on the machine, what was tested, and what each
version needed. Everything here was measured on Windows NT 3.1 in QEMU
(`tools/vm`-style images, VGA 640x480 in 16 colours, 256 or 512 MB of memory);
what was not tested is named as such.

## Getting a 32-bit Java

Oracle's own downloads of old versions ask for an account; these do not:

| Version | Build | From |
|---|---|---|
| 8 to 20 | Azul Zulu, `win_i686`, JRE and JDK as ZIP and MSI | cdn.azul.com |
| 21 | BellSoft Liberica, `windows-i586`, JRE and JDK as ZIP and MSI | download.bell-sw.com |
| 7 | OpenJDK reference implementation 7u75, `windows-i586`, ZIP | jdk.java.net/java-se-ri/7 |
| 8 | OpenJDK reference implementation 8u44, `windows-i586`, ZIP | jdk.java.net/java-se-ri/8 |
| 6 and older | Sun's installers, `windows-i586` | archive.org; check Sun's signature (`osslsigncode verify`) |

## Putting it on the machine

From a ZIP: unpack it on the PC that has the disk image (NT 3.1 has no
unpacker for ZIP files) into a folder with a short name, e.g. `D:\J8`, and
start programs through the loader:

```
C:\REXAPPS\REX\REXLDR.COM D:\J8\BIN\JAVA.EXE -version
C:\REXAPPS\REX\REXLDR.COM D:\J8\BIN\JAVA.EXE -cp D:\JT\JT.JAR JCON1
C:\REXAPPS\REX\REXLDR.EXE D:\J8\BIN\JAVAW.EXE -jar D:\PROG\PROGRAM.JAR
```

`REXLDR.COM` is the loader for console programs: it waits for the end and
hands on input, output and exit code. The first start prepares the program
and its DLLs, about a minute in QEMU; after that a start costs nothing extra.

A JRE keeps long file names (`lib\ext\access-bridge-32.jar`,
`lib\security\java.security`). On FAT NT 3.1 sees the short names; REX finds a
file by its long one (`_REXLFN.TXT`, `docs/NT31-NOTES.md`).

## Results

| Java | Console (JCON1-3) | AWT (JWIN1) | Swing (JWIN2) |
|---|---|---|---|
| 7u75 (OpenJDK reference build, JDK) | 38 of 38, 20 of 20, 15 of 17 (1) | not tested yet | not tested yet |
| 8u514 (Zulu JRE) | 38 of 38, 20 of 20, 16 of 17 (2) | menus, every control, canvas, file dialog, modal dialog, fonts, clipboard | Metal look: six tabs, menus, tooltips, combo list, file and colour chooser, message boxes |
| 11.0.33.1 (Zulu JRE) | 38 of 38, 20 of 20, 16 of 17 (2) | not tested yet | not tested yet |

(1) Two checks met a folder an earlier, stopped run had left; the test cleans
up now. (2) The watched folder (`WatchService`): with Java 8 it was told of
REX's own file, with Java 11 it could not be opened by its long name. Both are
fixed; the check has not been repeated yet.

Sound (`javax.sound.sampled`) was checked in the recording of the virtual
machine's AC'97 card with AUDIONT 1.2 (Java 7): both test tones, 440 and 660 Hz.

What stopped Java 8 on NT 3.1, and what answers it now:

| What was seen | REX's answer |
|---|---|
| `JVM.DLL` in `bin\client` did not find the DLLs in `bin` | the program's folder is searched for the DLLs of a DLL in another folder (REXLDR, REXCORE) |
| JNI functions with names of 62 and more characters not found | NT 3.1's `GetProcAddress` refuses them; REXCORE looks into the export table itself |
| `Could not reserve enough space`, version checks | the Windows 7 mode, `GetFileVersionInfo` of the system DLLs in step with it |
| no socket at all (Java 7 and later uses IPv6 sockets only) | IPv6 sockets over IPv4 (`shimapi260.c`) |
| an AWT canvas stays empty | NT 3.1 names a 16-colour display "1 bit, 4 planes"; a true-colour view for AWT (`shimapi261.c`) |
| text and scaled pictures missing | pictures with colour masks (`BI_BITFIELDS`), DIB sections of every kind (`shimapi17.c`) |
| `Could not get desktop shell folder` (file chooser) | the shell's namespace (`shimapi262.c`) |
| `AWT.DLL` ends with a stack cookie failure | Direct3D 9 structures packed as in Microsoft's headers (`src/dx`) |
| an empty password field | RichEdit of Wine 11 |
| Java 9 and later end before the first line (`jvm.dll`, access violation) | they read DBGHELP's version through a pointer; DBGHELP with symbols from the export tables (`shimapi263.c`) |
| `WatchService` | `ReadDirectoryChangesW` with long names (`shimapi42.c`) |

## The tests

`src/test/java`: see `docs/TOOLS.md`. Compile them with `javac` for the level
named there, put the classes into a JAR, start each as shown above.

## Minecraft: Java Edition, demo mode

`tools/mcdemo.py VERSION FOLDER` fetches one version from Mojang's servers
(every file compared with Mojang's SHA-1) and writes `MCDEMO.BAT`, which starts
the client with its own switch `--demo`. No account is used or asked for, and
nothing of the game is part of this repository. OpenGL comes from REX's
`OPENGL32.DLL` (Mesa's software rasteriser, `tools/mkgl.sh`).

| Version | Java | Seen on NT 3.1 |
|---|---|---|
| 1.8.9 | 8u514 | title screen, demo world, inventory, walking, screen pictures (F2), debug screen (F3), game menu, full screen (F11), quit; without sound so far |
| 1.16.5 | 8u514 | window and loading screen; stopped there because the machine (512 MB) was paging |

Speed in QEMU says little: Java's own code and the rasteriser are emulated. A
frame that takes longer than one second of the machine's clock stops the
game's clock altogether (its timer throws such frames away), so clicks have no
effect; on a machine that slow a smaller window and view distance help.
