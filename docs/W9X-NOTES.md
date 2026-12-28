# Windows 95: what REX does differently there

**by the Retro Driver Consortium (initial development: ages2001)**

Windows 95 (4.00.950, the first release of July 1995) looks like a relative of
Windows NT 4.0 to a program and is another system underneath: half of USER and
GDI is 16-bit code, text is ANSI, the loader has rules of its own. Everything
below was measured on that release in a virtual machine (QEMU), with the tools
in `tools/` and the test programs in `src/test/`. Windows 98 and ME have not
been measured yet; what REX does there is what it does on 95, unless a table
says otherwise.

## The image loader

| Windows 95 behaviour | What REX does |
|---|---|
| **A DLL with a TLS directory is refused by LoadLibrary**: error 1114, before its entry point is called. | REXLDR and REXSETUP hide the directory from the loader (`rexpe_tls_hide`), REXCORE gives the DLL its storage (`RexTlsEntry`). |
| **A missing import ends LoadLibrary with error 31** (ERROR_GEN_FAILURE), not 126 or 127. | REXCORE prepares the DLL then and tries again. |
| **A page of an image without the WRITE flag is read from the file again when it was thrown out.** An import table in such a page loses its bindings: a call then jumps to the address of the function's name (Notepad++ 8.9.9.1 ended in a stack fault in KERNEL32 minutes after its start). | Sections with import tables are made writable (`rexpe_iat_writable`, `src/common/rexfit.h`). |
| Resource numbers of 8000h and more are not found. | Lowered in the file (`rexpe_low_resids`), and asked for both ways. |
| `SetGraphicsMode(GM_ADVANCED)` fails. cairo gives up on such a DC: Firefox 13 had no text at all, every width was 0. | The mode is kept per DC, together with the world transforms (`shimapi27.c`). Not done: `Rectangle`, `Ellipse` and the like include the right and bottom edge in this mode. |
| `EnumFontFamiliesEx` leaves full name, style and flags of bitmap fonts to chance. | Filled in as Windows 2000 has them (`rexuni7.c`). |
| A bitmap font made bold is made so for the device it is first used on, and kept for all: too thin on a DIB section, or too fat on the screen. Its character widths hold the overhang each. | `ExtTextOutW` draws the light font twice (`rexuni3.c`); widths by glyph number are advances (`shimapi18.c`). |
| `SHGetSpecialFolderLocation` knows the numbers of its own time only (95: no `CSIDL_APPDATA`, no common folders). | The folder REXSHIM gives for the number (`shimapi50.c`). |
| The exception dispatcher cannot make the stack longer: a first touch of a new stack page inside a fault handler ends the program. | EXE files get 256 KB of stack at once (`rexpe_stack_commit`), threads 128 KB. |
| KERNEL32's GetProcAddress refuses KERNEL32's own ordinals; NTDLL.DLL exports about 40 functions. | Export tables are read directly where a number is needed; REXSHIM has the NTDLL functions programs import (batches 242 and 244). |
| The start code of a program packed with UPX calls ExitProcess when one of its imports is missing: the program ends without a word (Rufus 4.16, seven functions of NTDLL). | The functions are there (batch 244). |
| Programs linked with the Microsoft Layer for Unicode load `UNICOWS.DLL` when the system is based on DOS, and end or fail where it is missing (Everything 1.4). | REXCORE answers for that name with REXUNI.DLL. |

## Critical sections

`InitializeCriticalSection` writes 4 into the first DWORD and the address of a
lock object into the fourth (`{type, depth, owner, -, lock count}`; the count is
1 when free, 0 when taken). `EnterCriticalSection` raises an access violation
when the first DWORD is not 4. A critical section filled in at compile time - as
every DLL of ReactOS and Wine has them - therefore ends the program at the first
Enter. REXSHIM's own Enter initialises such a section first (batch 240).

## Text: *W functions

`KERNEL32` has 123, `USER32` 121, `ADVAPI32` 58, `GDI32` 40 and `SHELL32` 25
*W functions that only set ERROR_CALL_NOT_IMPLEMENTED; all nine of `COMDLG32`
are stubs, those of `IMM32` return 0. Real ones: TextOutW, ExtTextOutW,
GetTextExtentPointW, GetTextExtentPoint32W, GetCharWidthW, MessageBoxW,
MessageBoxExW, wsprintfW, FindResourceW, FindResourceExW, EnumResource*W,
GetCommandLineW, lstrlenW.

**REXUNI.DLL** (`src/uni/`) has them for programs and, since REX's own DLLs call
*W functions too, for REXSHIM, REXDW and REXNET (`rexwide9.h`):

* **Windows** (`rexuni8.c`). There is one kind of window on Windows 95:
  IsWindowUnicode is always FALSE. A program's UTF-16 procedure is registered
  behind a small stub that turns the text of a message into UTF-16, the ANSI
  procedure a program gets as "the previous one" stands behind a stub that does
  the opposite; text between two UTF-16 procedures of one process is not
  converted at all. Hooks, WM_CREATE names, WM_CHAR (by the keyboard's code
  page) and dialog templates are covered.
* **Characters** (`rexuni10.c`, `unitab.h`). Upper and lower case and the
  character types come from the Unicode data for the whole Basic Multilingual
  Plane, not from the ANSI code page. CompareStringW has no length limit.
* **String tables** are read from the resource itself; LoadStringW with length 0
  gives a pointer as on Windows NT.
* **Common dialogs** (`rexuni9.c`), with hooks and templates.
* **Characters the code page lacks**, in menus, lists and window texts, are
  shown by similar ones (`unifit.h`): the system draws "_" for them.

ETO_GLYPH_INDEX with a bitmap font (MS Sans Serif) draws both bytes of each
index, a bar after every letter; REXUNI draws such text by character.

* **Buffers.** The registry's functions and the ANSI side of controls are asked
  with buffers of the right size: a value's size can be asked without a buffer,
  REG_MULTI_SZ is converted, and a control writes a text only when the mask of
  the item says so (`rexuni5.c`).

## Fonts

WIN.INI's `[FontSubstitutes]` has five names: Helv, Tms Rmn, Times, Helvetica
and MS Shell Dlg. For any other font that is not there - "MS Shell Dlg 2",
Tahoma, Segoe UI, Consolas ... - the font mapper takes the bold **System** font,
and a dialog, which is measured by its font, becomes half as wide again.
`src/uni/uniface.h` names the nearest font Windows 95 has: MS Sans Serif in the
sizes it has, Arial above and below them, Courier New, Times New Roman. The
user's own substitutes come first, and nothing is written to WIN.INI.

## Controls, menus, dialogs

* **Two sets of common controls** live in one process: the system's COMCTL32
  4.00, which COMDLG32 and SHELL32 use, and the ones REX puts beside a program.
  Their window classes have the same names. When REX's replaced the system's
  for the whole process, the file dialog did not come up or stopped the machine
  (blue screen). Each module gets the class it is bound to.
* Menu functions of Windows 98 (MIIM_FTYPE, MIIM_STRING, MIIM_BITMAP, a
  MENUITEMINFO of 48 bytes) are refused with error 87; the menu loader turns
  characters the code page lacks into "_".
* DrawText with DT_CENTER and a text wider than its rectangle starts left of it.
* COMDLG32 lays the program's child dialog (hook and template) over the whole
  file dialog, and moves the controls in it down by the height of the standard
  ones. Its string 257 is the question before a file is overwritten, 396 the
  one about a read-only file, both in the system's language.
* SHELL32: ShellExecuteW is a stub, ShellExecuteExW is missing;
  SHBrowseForFolder and SHGetPathFromIDList have no *W form.
* There are no `\\.\PhysicalDriveN` devices.

## Pictures

* LoadImage and LoadIcon fail for icons that have only 32-bit or PNG images, and
  a bitmap resource with a V4 or V5 header does not load: REXSHIM reads them
  (batches 41, 146).
* SHELL32 has no SHGetFileInfoW, and its icon lists mean nothing to the common
  controls REX puts beside a program: the pictures are copied (batch 241).
* SHGetFileInfo with SHGFI_USEFILEATTRIBUTES gives the icon of an unknown file
  for `c:\`.

## Folders, registry, INI files

* The special folders Windows 95 knows: Desktop, Recent, Start Menu, Programs,
  StartUp, Fonts, Templates (`C:\WINDOWS\ShellNew`), SendTo. The others are made
  under the Windows folder's own tree (batch 10), and USERPROFILE, APPDATA,
  LOCALAPPDATA, ALLUSERSPROFILE are set from them.
* TEMP is `C:\WINDOWS\TEMP`, inside the Windows folder: files there, on the
  desktop and in the Start menu belong to programs, not to Windows
  (`src/common/rexwdir.h`), and are prepared.
* There is no `HKLM\SOFTWARE\Microsoft\Windows NT\CurrentVersion`. Under a
  Windows NT compatibility mode REXCORE leads it to
  `...\Windows\CurrentVersion`.
* GetPrivateProfileString strips control characters from its default text.
* GetLogicalDriveStringsA answers in lower case; REXUNI in upper case, as NT.
* No IShellLinkW: links are made through IShellLinkA (`shimapi51.c`).

## The 16-bit lock

One lock guards the 16-bit half of USER and GDI for the whole system. A program
that waits for another process inside a callback of GDI or USER while it holds
that lock stops every window. REXCORE gives it up while it waits for REXLDR
(KERNEL32 ordinals 48, 49 and 96, which GDI32 itself uses for its callbacks).

## Speed of the preparation

Finding a file is expensive: VFAT reads and converts every name of the folder on
the way. REXLDR asks for each file once (`rexhost.h`, `local_ex`), renames files
of 1 MB and more instead of copying them, and prepares what all programs share
at the end of REX's own Setup (`REXLDR /SETUP`). REXLDR and REXSETUP show a
progress window after 1.5 seconds (`src/common/rexprog.h`).

## The test machine

* Windows 95 never halts the processor when it is idle. In an emulator that is a
  full processor for nothing, and slow answers to disk interrupts. A tiny VxD
  that executes HLT from `Call_When_Idle` brings an idle guest from a full
  processor share to 6 %. It belongs to the test machine, not to REX.
* The hard disk driver moves 512 bytes per operation (PIO).
* QEMU with `aio=io_uring`: an interrupt of the disk is lost sooner or later, and
  Windows 95 waits for it for ever (the drive is idle, no interrupt is pending,
  the kernel waits for a page). `aio=threads` is right for it.
* A CD-ROM drive on the disk's own IDE channel: the interrupt handler of
  ESDI_506.PDR returns with its stack four bytes off under heavy load, and the
  system writes into DOS memory. The machine for tests runs without one.
