# Windows NT 4.0: what REX does differently there

**by the Retro Driver Consortium (initial development: ages2001)**

Everything here was measured on Windows NT 4.0 Workstation SP1 (build 1381) in
QEMU, 640 x 480 with 16 colours, before it was changed. Service Pack 6a and
Internet Explorer 4 or later bring newer DLLs; REX asks for the functions
themselves, not for the version, wherever that is possible.

## The test machine

| Property | What was measured |
|---|---|
| Processor type in QEMU 8.2 | With a CPUID level of 5 or more (`-cpu coreduo`) QEMU itself stops with an assertion while NT 4.0 SP1 starts. `-cpu coreduo,level=2`, `pentium2` and `pentium3` start. |
| `HAL!KeQueryPerformanceCounter` | Stands still while interrupts are off. A driver that waits for it at a raised IRQL waits for ever (CPU-Z's driver froze the machine). REXK.SYS asks at its start whether the counter goes on with interrupts off and gives such drivers one that does (`qpc_stands`, rexkx.c). |
| Display | The image has the VGA driver only: 16 colours. Its bitmaps are one plane of 4 bits. |

## System DLLs that are not there, or too old

| DLL | SP1 | What REX does |
|---|---|---|
| COMCTL32 | 4.70.1144: has `InitCommonControlsEx`, no flat scroll bars, no `ImageList_DrawIndirect`, no `GetMUILanguage` | Programs get RetroExtender's common controls (RXCOMCTL.DLL) below version 5.80 (`REX_CC_NEEDS`, rexhost.h). HxD's "InitializeFlatSB could not be located" was the first sign. |
| CRYPT32, WININET, URLMON, PSAPI, SECUR32, IPHLPAPI, MSIMG32, SHLWAPI, DPLAYX | none | as on NT 3.x |
| OLE32 | has `CoInitializeEx`; no `HICON_`, `HDC_`, `HRGN_`, `HMONITOR_UserSize` and their kind | batch 301. WINDOWSCODECS.DLL did not load without them, so GDI+ read no PNG picture (WinRAR's toolbar). |
| RPCRT4 | no `I_RpcExceptionFilter` | batch 301. MSI.DLL did not load. |

## Loader

* From NT 3.5 on, an import slot that REX has moved to another DLL carries the
  name of another function ("keeper") in the original descriptor. The slot is
  filled by a later descriptor, and REXCORE's own hooks must leave it alone
  until then: `CreateFileW`'s hook went into the slot of `LoadLibraryExW`, and
  Process Explorer ended at its start (`slot_taken`, rexcore.c).
* REXLDR may count a DLL in `ROSRT\` as "beside the program" only where it is
  really copied. On NT 4.0 the system's OLE32 is used, and what only ReactOS's
  has must come from REXSHIM (`g_rset`, rexldr.c).

## USER32

| What | Measured | What REX does |
|---|---|---|
| Window and dialog procedures with a wrong calling convention | USER32 calls a procedure with `call edx / pop ebp / ret 20`: the stack is what the procedure left. A `cdecl` procedure (Process Explorer's) returned to address 7. Windows since 2000 puts the stack right itself. | a plain thunk for every procedure a program gives (batches 80, 25) |
| Extended styles | `CreateWindowEx` answers NULL, without an error, for any bit of `FFF88800h` in a module marked for Windows 4.0 or later (WS_EX_LAYERED, WS_EX_COMPOSITED, WS_EX_NOACTIVATE ...); dialog templates are read with the same test. | the bits are left out (rexexst.h) |
| `MsgWaitForMultipleObjectsEx` | Every flag but MWMO_WAITALL and MWMO_ALERTABLE: error 87 at once. A loop on MWMO_INPUTAVAILABLE runs without a stop (Winamp). | the queue is looked at first, then the wait without that flag (batch 217) |
| Fonts of dialogs | A template whose font is not there (`MS Shell Dlg 2`, `Segoe UI`, `Tahoma`) comes out in the bold System font. GDI's `CreateFont` takes Arial for every unknown name, also for `Consolas` and `Cambria`. | a font of the kind: MS Sans Serif in its sizes, else Arial; Lucida Console; Times New Roman (batches 149, 25) |
| Bitmap resources with a BITMAPV4HEADER or BITMAPV5HEADER | `LoadBitmap` and `LoadImage` answer NULL without an error. | REXSHIM reads them (batch 41). The parent folder button of 7-Zip comes from one. |
| TLS index 0 | belongs to the system's MSVCRT.DLL, which SHELL32 and OLE32 bring into every process | a value a program sets there by mistake is dropped (batch 300) |

## GDI32

The probe DIBHDR.EXE asks for all of this; run by itself it finds 77 of 150
things wrong on SP1, started by REXLDR none.

| What | Measured | What REX does |
|---|---|---|
| Bitmap headers longer than 40 bytes | With colour masks: `CreateDIBSection` and `CreateDIBitmap` NULL, `SetDIBitsToDevice` and `StretchDIBits` 0. `SetDIBits`: 0 for every such header, masks or not. `GetDIBits` sets the caller's header to 40 bytes and writes the colour table behind that, into the middle of the longer one. No error code. | GDI gets a header of 40 bytes, and what it writes goes to its place (batch 17, rexdibh.h asks the running system). Programs of today make every picture with alpha with a BITMAPV5HEADER. |
| A bitmap like a 32-bit DIB section | `CreateCompatibleBitmap` for a memory DC with such a section answers NULL without an error (24, 16, 8, 4 and 1 bits work). GDI makes the new one from what `GetObject` says, and that calls every 32-bit section BI_BITFIELDS, with masks of zero. | REXSHIM makes it (batch 17) |
| `GetDIBits` of a section | gives the pixels with their alpha, the bitmap selected into a DC or not | `AlphaBlend` reads its source that way (batch 12) |
| `GetDiskFreeSpace`, `GetDiskFreeSpaceEx` (KERNEL32) with NULL for an answer | writes through it | batches 11, 26 |
| A bitmap deleted while a DC has it | `DeleteObject` answers 1; the bitmap goes on working until it is deselected | nothing |

## Shell

* `explorer.exe FILE` opens folders only: "The path ... does not exist or is
  not a directory". REXCORE opens the file itself.
* RUNDLL32 and REGSVR32 with a DLL that a program brings run through
  REXRUND.EXE, so that the DLL gets what it needs (Winamp's setup:
  "RUNDLL: Error loading ShellDispatch.dll").
