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
3. Setup asks nothing. It copies RetroExtender to `C:\REXAPPS\REX` (on the
   drive Windows is on) and tells you when it is done.
4. If the message says **"Restart Windows before starting the application"**,
   do restart. (On Windows NT 3.1 - 4.0 and Windows 95 / 98 First Edition
   Setup also installs WINSIMD, a small driver that lets programs use SSE
   instructions. It only works after the restart.)

After that you have these icons:

| Windows | Where | Icons |
|---------|-------|-------|
| NT 3.1, NT 3.5, NT 3.51 | Program Manager, group **RetroExtender** | **RetroExtender**, RetroExtender Compatibility, Uninstall RetroExtender |
| 95, 98, Me, NT 4.0, 2000, XP | the **Desktop** | **RetroExtender** |

## 2. Run a program

1. Start the **RetroExtender** icon.
2. In the dialog that opens, choose the program - or the program's own
   **installer** (`setup.exe`, `Firefox Setup ....exe`, ...) - and press OK.
3. RetroExtender asks whether you want an icon that starts this program with
   RetroExtender next time. For a program: **Yes**. For an installer you run
   only once: **No**.

That is all. The first start takes longer, because RetroExtender prepares the
program for this Windows (a large program can take a few minutes on an old
machine). Later starts are quick.

**After an installer has finished** you start the installed program with the
icon the installer made, like on any Windows. RetroExtender has prepared it
on the way; you do not need the RetroExtender icon for it again.

What "prepares" means: RetroExtender never changes Windows. It adapts the
program's files where they are and keeps the untouched originals in a folder
named `_REX` beside them.

People who prefer a command line can type

```
C:\REXAPPS\REX\REXLDR.EXE  C:\PATH\PROGRAM.EXE  [arguments]
```

### Windows NT 3.1 on a FAT drive

NT 3.1 keeps only short (8.3) file names on FAT drives, and today's programs
need long ones. Have a second drive formatted with NTFS (or HPFS) and install
your programs there. RetroExtender then also puts the programs' own data
(settings, temporary files) on that drive, in `\REXDATA`.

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

* A program you installed with its own installer is removed with that
  installer's own uninstaller, as usual.
* A RetroExtender package, and RetroExtender itself:

| Windows | How |
|---------|-----|
| NT 3.1, NT 3.5, NT 3.51 | the **Uninstall** item in its Program Manager group |
| 95, 98, Me, NT 4.0, 2000, XP | Control Panel, **Add/Remove Programs** |

Icons made in step 2 are ordinary icons: delete them like any other.

To give a program its original files back, move the files of its `_REX`
folder back over the ones beside it.

## 5. If a program does not start

* **"... requires Windows 7 / Windows 10 or newer"** - RetroExtender tells a
  program it runs on Windows 7 unless you say otherwise. Some programs want
  a newer one: start **RetroExtender Compatibility** (the icon, or
  `REXCFG.EXE` in the RetroExtender folder), choose the program and pick a
  newer Windows in the list.
* **Nothing happens, or the program closes at once on NT 3.x / NT 4.0 /
  Windows 95 / 98 First Edition** - the program probably needs SSE. Restart
  Windows once after installing RetroExtender (step 1.4).
* **Windows NT 3.1** - install programs on an NTFS or HPFS drive (see the
  end of step 2).
* **Not enough memory** - current browsers want 512 MB or more.
* Still stuck? Set the environment variable `REX_TRACE` to a file name
  (for example `SET REX_TRACE=C:\REXTRACE.TXT`) before starting the program;
  RetroExtender then writes there which requests of the program it could not
  serve. That file is what a bug report needs.

## 5a. Programs with a driver of their own

Some programs install a small kernel driver of their own the first time they
run: CPU-Z, GPU-Z, ImDisk and the like. Start them the usual way (step 2);
RetroExtender prepares the driver for your Windows by itself:

* On Windows NT 3.1 - 2000 the driver is linked to **REXK.SYS**,
  RetroExtender's kernel helper, which supplies the newer kernel functions
  the driver asks for. REXK.SYS is put into `SYSTEM32\DRIVERS` and starts
  with Windows from then on (service "RexK").
* The original driver file is kept in a `_REX` folder beside it.
* After RetroExtender is updated, a REXK.SYS that is in use is replaced the
  next time Windows starts: restart Windows once.
* A driver that needs something no old Windows can give (for example
  Plug and Play bus drivers such as the one of Daemon Tools) is left as it
  is; the program then reports that its driver could not be loaded.

Run such programs as an administrator.

## 6. What to expect

RetroExtender supplies the Windows functions a program asks for and the old
Windows does not have. It cannot add hardware or drivers: a program that
needs a modern graphics card, a 64-bit processor on a 32-bit Windows, or
more memory than the machine has will still not run. Programs made only for
the Microsoft Store (UWP) are not supported.

Which programs were tried on which Windows, and what was seen, is listed
honestly in [docs/COMPAT-MATRIX.md](docs/COMPAT-MATRIX.md) and
[STATUS.TXT](STATUS.TXT).
