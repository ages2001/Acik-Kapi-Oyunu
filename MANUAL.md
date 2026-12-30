# RetroExtender - User Manual

*Version 1.0, by the Retro Driver Consortium (initial development: ages2001)*

RetroExtender (REX) lets programs written for a newer Windows run on an older
one. This manual shows how to install it, how to start your first program with
it, and what to do when something does not work. You need no other document.

Developers find the build and design notes in [README.md](README.md) and in
the `docs` folder.

**Contents**

1. [What you need](#1-what-you-need)
2. [Install RetroExtender](#2-install-retroextender)
3. [Your first program, step by step](#3-your-first-program-step-by-step)
4. [Install a program with its own installer](#4-install-a-program-with-its-own-installer)
5. [Microsoft Store programs (.appx, .msix)](#5-microsoft-store-programs-appx-msix)
6. [Choose the Windows version a program sees](#6-choose-the-windows-version-a-program-sees)
7. [Programs with a driver of their own](#7-programs-with-a-driver-of-their-own)
8. [Fonts and pictures of Windows](#8-fonts-and-pictures-of-windows)
9. [Remove a program, or RetroExtender](#9-remove-a-program-or-retroextender)
10. [When something does not work](#10-when-something-does-not-work)
11. [For the command line](#11-for-the-command-line)
12. [For fun: the Explorer of Windows NT 4.0 on Windows NT 3.1](#12-for-fun-the-explorer-of-windows-nt-40-on-windows-nt-31)
13. [What to expect](#13-what-to-expect)

---

## 1. What you need

| | |
|---|---|
| **Windows** | NT 3.1, NT 3.5, NT 3.51, NT 4.0, 95, 98, Me, 2000, XP or XP x64 |
| **Account** | an administrator (on Windows NT, 2000 and XP) |
| **Disk** | about 200 MB free for RetroExtender itself |
| **Memory** | what the *program* asks for: a small tool runs with 32 MB, a current browser wants 512 MB or more |

RetroExtender never changes a file of Windows itself. (The one exception is
the driver FATWIN on Windows NT 3.1, and only when you say Yes to it.)

> **Windows NT 3.1 on a FAT disk:** NT 3.1 keeps only short names (8 letters,
> a dot, 3 letters) on FAT disks, and today's programs need long ones. Setup
> offers **FATWIN** for that (chapter 2, step 3), a driver of the Retro Driver
> Consortium that gives FAT disks long names. A second disk or partition
> formatted with **NTFS** (or HPFS) does as well: install your programs there,
> and RetroExtender keeps their settings and temporary files on that disk too,
> in the folder `\REXDATA`.

---

## 2. Install RetroExtender

**Step 1.** Unpack the RetroExtender zip. You can do that on any computer and
bring the `SETUP` folder to the old one on a CD, a USB stick or over the
network. Every file in it has a short name, so any medium will do.

**Step 2.** On the old computer open the `SETUP` folder and start
**`REXSETUP.EXE`**. (Program Manager: *File*, *Run...*, for example
`D:\SETUP\REXSETUP.EXE`.)

![Program Manager, File, Run: D:\\SETUP\\REXSETUP.EXE](docs/img/manual/RUN.png)

**Step 3.** Wait. Setup copies RetroExtender to `C:\REXAPPS\REX` (the disk
Windows is on) and says when it is done.

On **Windows NT 3.1**, and on no other system, it first asks whether to install
**FATWIN**, when neither FATWIN nor its older version FATNT is there. With
**Yes** FAT disks keep long file names after the next restart of Windows. The
original driver stays as `Fastfat.sav`;
`C:\REXAPPS\REX\FATWIN\FATINST.EXE /U` puts it back. With **No** Setup goes on
and tells you what will not work; start it again when you change your mind.

![Setup copies the files](docs/img/manual/COPYING.png) ![RetroExtender was installed to C:\\REXAPPS\\REX](docs/img/manual/DONE.png)

**Step 4.** If the message says **"Restart Windows before starting the
application"**, restart now. On Windows NT 3.1 - 4.0, 95 and 98 First Edition
Setup also installs WINSIMD, a small driver that lets programs use the SSE
instructions of your processor. It works after the restart only.

You now have:

| Windows | Where | Icons |
|---------|-------|-------|
| NT 3.1, NT 3.5, NT 3.51 | Program Manager, group **RetroExtender** | **RetroExtender**, RetroExtender Compatibility, Uninstall RetroExtender |
| NT 4.0, 95, 98, Me, 2000, XP | the **Desktop** | **RetroExtender** |

![The RetroExtender group in Program Manager of Windows NT 3.1](docs/img/manual/GROUP.png)

**Updating:** run the `SETUP` of the newer version over the old one. Your
programs, their icons and their settings stay.

---

## 3. Your first program, step by step

The example is Notepad++; any other program goes the same way.

**Step 1.** Double-click the **RetroExtender** icon.

**Step 2.** Choose the program's `.exe` file and press **OK**.

![Choose the program or installer to run](docs/img/manual/OPEN.png)

**Step 3.** RetroExtender asks whether you want an icon for it.

* A program you will use again: **Yes**.
* An installer you run only once: **No**.

![Do you also want an icon that starts it with RetroExtender next time?](docs/img/manual/ASK.png)

**Step 4.** The program starts. The first start takes longer, because
RetroExtender prepares the program for your Windows: some seconds for a small
tool, a few minutes for a browser on an old machine. Later starts are quick.

![Notepad++ on Windows NT 3.1](docs/img/manual/NPP.png)

*What "prepares" means:* RetroExtender adapts the **program's own** files where
they are, and keeps the untouched originals in a folder named `_REX` beside
them.

---

## 4. Install a program with its own installer

Use the same icon for installers (`setup.exe`, `Firefox Setup.exe`, `.msi`
files ...):

1. Double-click **RetroExtender** and choose the installer. When it asks about
   an icon, say **No**.
2. Go through the installer as usual. On Windows NT 3.1 without
   FATWIN choose a folder on your NTFS disk, for example `D:\PROGRAMS\...`.
3. Afterwards start the program with the icon **its installer** made, like on
   any Windows. RetroExtender has prepared the program on the way; you do not
   need the RetroExtender icon for it again.

If the installer made no icon, start the installed `.exe` once as in chapter 3
and answer **Yes**.

**Ready-made packages.** Some programs come as a RetroExtender package: a
folder that already holds a `REXSETUP.EXE`. Start that one; it brings
everything the program needs, even if RetroExtender was never installed.

---

## 5. Microsoft Store programs (.appx, .msix)

RetroExtender opens the packages of Windows 10 and 11 too: `.appx`, `.msix`,
`.appxbundle` and `.msixbundle`.

1. Put the package and the packages it depends on (such as
   `Microsoft.VCLibs...` and `Microsoft.UI.Xaml...`) into **one folder**. Take
   the **x86** ones on every 32-bit Windows; `x64` ones run on XP x64 only.
2. Start **RetroExtender** and choose the package. In *List Files of Type*
   pick **Packages**.
3. RetroExtender shows name, publisher and version and asks once. After **Yes**
   it unpacks the program, makes its icon and starts it.
4. If a package is missing, RetroExtender names it. Put it into the same folder
   and try again.

![Windows 11's Calculator on Windows NT 3.1](docs/img/manual/CALC11.png)

*Windows 11's Calculator on Windows NT 3.1, with a display driver for true colour.*

On a FAT disk of Windows NT 3.1 name the file with three letters after the
dot, for example `CALC.APP` or `CALC.MSB`.

Encrypted packages (`.eappx`, `.emsix` ...) cannot be opened. They belong to
the account that bought them.

---

## 6. Choose the Windows version a program sees

A program sees **Windows 7** unless you say otherwise. If one says that it
needs a newer (or an older) Windows:

* **NT 3.1 - 3.51:** double-click **RetroExtender Compatibility** and choose
  the program.
* **All others:** right-click the program's `.exe`, *Properties*, page
  **RetroExtender**; or start `C:\REXAPPS\REX\REXCFG.EXE`.

Pick the version in **"Report Windows version as"** and press **Save**.

![Compatibility Settings](docs/img/manual/COMPAT.png)

**System-wide default...** sets the version for all programs that have no
setting of their own. Leave the other boxes as they are; they are for the rare
program that needs them.

---

## 7. Programs with a driver of their own

Tools such as CPU-Z, GPU-Z or ImDisk install a small driver the first time they
run. Start them as in chapter 3, as an administrator. RetroExtender prepares
the driver for your Windows:

* On Windows NT 3.1 - 2000 it gets the newer kernel functions from
  **REXK.SYS**, RetroExtender's helper driver (service "RexK"). It starts with
  Windows from then on.
* **Windows NT 3.1 only:** this Windows gives nobody the right to load device
  drivers, not even an administrator. When a program asks for it, RetroExtender
  shows a box with the program's name: **Yes** allows it for this program, **No**
  leaves it as Windows has it (the program then says that its driver could not be
  installed). Say Yes only to a program that you trust: a driver can do
  everything on your computer. The answer is remembered; to change it, open
  **RetroExtender Compatibility** for the program and set **"Its own device
  drivers"** to *Ask me*, *Allowed* or *Not allowed*. A user who is no
  administrator is not asked, and gets no driver.
* The original driver is kept in a `_REX` folder beside it.
* After an update of RetroExtender restart Windows once.
* A driver that needs something no old Windows can give (for example the
  Plug and Play bus driver of Daemon Tools) stays as it is, and the program
  says that its driver could not be loaded.

Disk tools (CrystalDiskInfo, Rufus, BOOTICE ...) show what your disk driver
reports. If it cannot be asked for S.M.A.R.T. data, they say so.

---

## 8. Fonts and pictures of Windows

Newer programs ask for the font **Segoe UI**. Microsoft does not allow it to be
passed on, so RetroExtender brings **RexUI**, a free font of the same widths
made from Microsoft's open *Selawik*. You need to do nothing.

If you own a Windows 10 or 11, you may copy its `segoeui.ttf`, `segoeuib.ttf`,
`segoeuil.ttf` and `seguisb.ttf` into `C:\REXAPPS\REX\REXFONTS`. RetroExtender
is made to prefer them; this has not been tested yet.

**Microsoft's own toolbar pictures:** cut, copy, paste, "parent folder" and the
like come from Windows' file `COMCTL32.DLL`. Windows NT 3.1 has none, so
RetroExtender shows Wine's pictures. If you own a Windows 98, 2000 or XP, copy
its `COMCTL32.DLL` into `C:\REXAPPS\REX\ORIG`: programs show Microsoft's
pictures from their next start on. The file is only read. (Seen on NT 3.1 with
the file of Windows 98.)

**More colours on Windows NT 3.1:** the standard VGA driver has 16 colours. A
display driver with more colours (for example WINVBE by the same author) makes
programs look as on a newer Windows. It is optional and not part of this
package.

---

## 9. Remove a program, or RetroExtender

| What | How |
|------|-----|
| A program with its own installer | its own uninstaller, as usual |
| A Store program | the **Uninstall** icon in its group |
| RetroExtender, or a RetroExtender package, on NT 3.x | the **Uninstall** icon in its Program Manager group |
| the same on NT 4.0, 95, 98, Me, 2000, XP | Control Panel, **Add/Remove Programs** |

Icons made in chapter 3 are ordinary icons: delete them like any other.

To give a program its original files back, move the files of its `_REX` folder
over the ones beside it.

---

## 10. When something does not work

| What you see | What to do |
|--------------|------------|
| "... requires Windows 8 / 10 or newer" | Chapter 6: choose a newer version. |
| Nothing happens, or the program closes at once (NT 3.x, NT 4.0, 95, 98 First Edition) | It probably needs SSE: restart Windows once after installing RetroExtender (chapter 2, step 4). |
| The first start takes very long | Let it finish; it is quick the next time. |
| "Cannot find ..." or half of the program is missing on NT 3.1 | It was installed on a FAT disk without long names. Start RetroExtender's Setup again and let it install FATWIN, or install the program on an NTFS or HPFS disk (chapter 1). |
| Setup: "the file REXPKG.INI ... is missing" | `REXSETUP.EXE` was opened inside the zip file, or copied alone. Unpack the whole zip and start `REXSETUP.EXE` in its `SETUP` folder. |
| "Not enough memory" | Give the machine more memory, or make the paging file bigger (Control Panel, System, *Virtual Memory*). |
| "This is not a valid Win32 application" | It is a 64-bit program. Start it with RetroExtender: 64-bit programs run on 32-bit Windows NT 3.1 and later, at full speed when the processor has 64-bit mode, and on Windows 98 slowly. The 32-bit (x86) version is always the better choice. |
| An icon in Program Manager looks plain | Program Manager of NT 3.x shows icons of 16 colours only. |

**Still stuck?** Let RetroExtender write down what the program asks for:

1. Open a command prompt and type

   ```
   SET REX_TRACE=C:\REXTRACE.TXT
   C:\REXAPPS\REX\REXLDR.EXE C:\PATH\PROGRAM.EXE
   ```

2. Wait until the program fails.
3. Send `C:\REXTRACE.TXT` with your report: the name and version of the
   program, your Windows, and what you saw.

For an x64 program on 32-bit Windows, REX64 writes a trace of its own. In a command prompt:

```
SET REX64_TRACE=C:\REX64.TXT
C:\REXAPPS\REX\REX64\REX64W.EXE "C:\path\program.exe"
```

Send `C:\REX64.TXT` afterwards. If RetroExtender is installed in another folder, the path is another one.

---

## 11. For the command line

```
C:\REXAPPS\REX\REXLDR.EXE  PROGRAM.EXE [arguments]    start a program
C:\REXAPPS\REX\REXLDR.EXE  SETUP.MSI                  start an installer package
C:\REXAPPS\REX\REXLDR.EXE  PROGRAM.APPX               install and start a Store package
C:\REXAPPS\REX\REXLDR.EXE  /PKGQ PROGRAM.APPX         the same without questions, not started
C:\REXAPPS\REX\REXCFG.EXE  PROGRAM.EXE                Windows version for this program
C:\REXAPPS\REX\REXCFG.EXE  PROGRAM.EXE /DRIVER=ask       NT 3.1: its device driver: yes, no or ask
REXSETUP.EXE /S                                       install RetroExtender without messages
```

For a console program write `REXLDR` without `.EXE`: it then uses the window
you are in, and its output can be sent to a file.

---

## 12. For fun: the Explorer of Windows NT 4.0 on Windows NT 3.1

Start menu, taskbar and Explorer of Windows NT 4.0 run as the shell of Windows NT 3.1. They are Microsoft's files, so they are
not in RetroExtender: you need a Windows NT 4.0 of your own.

1. Make a folder, for example `C:\NT4`, and copy `EXPLORER.EXE`, `REGEDIT.EXE` and `SYSTEM32\SHELL32.DLL` of your NT 4.0 into it.
2. Put an empty file `EXPLORER.LOC` beside them. It says that the DLLs in this folder come before the system's.
3. Start `REXLDR C:\NT4\EXPLORER.EXE` once. An Explorer window opens; the files are prepared now.
4. To have it as the shell, start `REGEDT32`, go to `HKEY_LOCAL_MACHINE\SOFTWARE\Microsoft\Windows NT\CurrentVersion\Winlogon`,
   **write down the value `Shell`** (normally `progman,wowexec`) and change it to `C:\NT4\EXPLORER.EXE`. Log off and on.

To go back, write the old value again: Start, Run, `REGEDT32`. If the Explorer does not start, log on from another computer's
registry editor or repair the value with the emergency repair disk; try step 3 before step 4.

Known: the folder Printers does not open, and minimized windows are icons on the desktop as well.
Double clicks on `.EXE` and `.BAT` files need the file types of NT 4.0 in the registry.

**The Explorer of Windows 2000** goes the same way (first version, tried on Windows NT 3.1). Folder of its own, for example `C:\EX2K`;
copy from your Windows 2000: `EXPLORER.EXE`, and from `SYSTEM32`: `SHELL32.DLL`, `SHLWAPI.DLL`, `BROWSEUI.DLL`, `BROWSELC.DLL`,
`SHDOCVW.DLL`, `SHDOCLC.DLL`, `COMCTL32.DLL`, `MYDOCS.DLL`, `NTSHRUI.DLL`, `LINKINFO.DLL`, `WEBVW.DLL`, `WEBCHECK.DLL` and `STOBJECT.DLL`.
Put an empty `EXPLORER.LOC` beside them and start `REXLDR C:\EX2K\EXPLORER.EXE C:\` once: this registers its parts (some minutes).
Then step 4 with `C:\EX2K\EXPLORER.EXE`. Do not use a leaked or changed set of files; the original ones are what was tried.

**The Explorer of Windows XP** (first version, tried on Windows NT 3.1) goes the same way, folder for example `C:\EXXP`. Files of
Windows XP SP3: `EXPLORER.EXE`; from SYSTEM32 `SHELL32 SHLWAPI BROWSEUI BROWSELC SHDOCVW SHDOCLC MYDOCS NTSHRUI LINKINFO WEBVW WEBCHECK
STOBJECT THEMEUI` (.DLL); as `COMCTL32.DLL` the one of version 6 (`WINDOWS\WinSxS\x86_Microsoft.Windows.Common-Controls_..._6.0.2600.5512...`);
from RetroExtender's folder `ROSRT\ADVPACK.DLL`; an empty file `EXPLORER.LOC`. For its blue look also the folder
`WINDOWS\Resources\Themes\Luna` as `C:\EXXP\Resources\Themes\Luna`: at its first start the Explorer takes that style for this user. Other
programs that ask for the common controls 6 are then drawn in it too. To switch styles off: `ThemeActive` = `0` in
`HKEY_CURRENT_USER\Software\Microsoft\Windows\CurrentVersion\ThemeManager`. What is still wrong stands in STATUS.TXT.

## 13. What to expect

RetroExtender supplies the functions of newer Windows that a program asks for
and the old Windows does not have. It cannot add hardware. A program that needs
a modern graphics card, a 64-bit processor on a 32-bit Windows, or more memory
than there is will still not run.

This is prerelease 2 of version 1.0. What has been tried, on which Windows, and what
was seen is written down honestly in [STATUS.TXT](STATUS.TXT) (what works, what
is known to be wrong, what is missing) and in
[docs/COMPAT-MATRIX.md](docs/COMPAT-MATRIX.md).
