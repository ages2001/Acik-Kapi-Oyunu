# RetroExtender - User Manual

*by ages2001*

RetroExtender (REX) lets programs written for a newer Windows run on an
older one: Windows NT 3.1, 3.5, 3.51, 4.0, Windows 95, 98, Me, 2000, XP and
XP x64. It never changes a file of Windows itself.

This manual is for people who want to **use** RetroExtender. Developers
find the build and design notes in [README.md](README.md) and `docs/`.

---

## 1. Install RetroExtender

1. Unpack the RetroExtender zip anywhere on the old computer (or bring the
   unpacked folder over on a CD, a network share or a USB stick).
2. Open the `SETUP` folder and start **`REXSETUP.EXE`**.
3. Accept the folder it proposes (or choose another) and let it finish.
4. If Setup says a restart is needed, restart the computer.
   (On Windows NT 3.1 - 4.0 and Windows 95 / 98 First Edition Setup also
   installs WINSIMD, a small driver that lets programs use SSE instructions.
   It becomes active after the restart.)

After that you have a **RetroExtender** icon:

| Windows | Where the icon is |
|---------|-------------------|
| NT 3.1, NT 3.5, NT 3.51 | Program Manager, group **RetroExtender** |
| 95, 98, Me, NT 4.0, 2000, XP | on the **Desktop** |

## 2. Run a program

1. Start the **RetroExtender** icon.
2. In the dialog that opens, choose the program - or the program's own
   **installer** (`setup.exe`, `Firefox Setup ....exe`, ...) - and press OK.
3. Answer **Yes** when RetroExtender asks whether you want an icon for this
   program. Next time you start the program with that icon.

That is all. The first start takes longer, because RetroExtender prepares a
copy of the program for this Windows. Later starts are quick.

If you started an installer, the installed program is started the same way
afterwards: RetroExtender icon, choose the installed `.exe`, say Yes to the
icon.

People who prefer a command line can type

```
C:\REX\REXLDR.EXE  C:\PATH\PROGRAM.EXE  [arguments]
```

## 3. Ready-made packages

Some programs come as a RetroExtender **package**: a folder that already
contains `REXSETUP.EXE` (for example the Firefox 115 ESR package). For those
you do not need step 2:

1. Open the package folder and start **`REXSETUP.EXE`**.
2. Start the program with the icon Setup created.

A package installs everything the program needs, including RetroExtender's
own files, so it also works on a computer where RetroExtender itself was
never installed.

## 4. Remove a program, or RetroExtender

| Windows | How |
|---------|-----|
| NT 3.1, NT 3.5, NT 3.51 | the **Uninstall** item in the program's group |
| 95, 98, Me, NT 4.0, 2000, XP | Control Panel, **Add/Remove Programs** |

Icons made in step 2 are ordinary icons: delete them like any other.
The prepared copy of a program lives in a `_REX` folder next to the program
and can be deleted at any time; RetroExtender makes it again when needed.

## 5. If a program does not start

* **"... requires Windows 7 / Windows 10 or newer"** - RetroExtender tells a
  program it runs on Windows 7 unless you say otherwise. Some programs want
  a newer one: start `REXCFG.EXE` (in the RetroExtender folder), open the
  program and choose a newer Windows in the list.
* **Nothing happens, or the program closes at once on NT 3.x / Windows 95 /
  98 First Edition** - the program probably needs SSE. Check that you
  restarted after installing RetroExtender (step 1.4).
* **Long file names on Windows NT 3.1** - NT 3.1 keeps only 8.3 names on FAT
  drives. Install programs with long file names on an NTFS or HPFS drive.
* **Not enough memory** - current browsers want 512 MB or more.
* Still stuck? Set the environment variable `REX_TRACE` to a file name
  (for example `SET REX_TRACE=C:\REXTRACE.TXT`) before starting the program;
  RetroExtender then writes there which requests of the program it could not
  serve. That file is what a bug report needs.

## 6. What to expect

RetroExtender supplies the Windows functions a program asks for and the old
Windows does not have. It cannot add hardware or drivers: a program that
needs a modern graphics card, a 64-bit processor on a 32-bit Windows, or
more memory than the machine has will still not run. Programs made only for
the Microsoft Store (UWP) are not supported.

Which programs were tried on which Windows, and what was seen, is listed
honestly in [docs/COMPAT-MATRIX.md](docs/COMPAT-MATRIX.md) and
[STATUS.TXT](STATUS.TXT).
