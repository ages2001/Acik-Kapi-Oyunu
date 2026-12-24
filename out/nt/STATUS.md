# nt - RetroExtender on NT 4.0, 2000, XP, NT 3.51, NT 3.5, XP x64 (branch wk-nt, batches 300-319)

Updated 22 Dec 19:05. SEEN = seen on the VM. Tools: `ntvm.py` (my VM script, one folder per system), `tools/ntgx.py` (exceptions with call chains on NT 4.0), `tools/cw4.py`, `imps.py`, `r.sh`, `csheet.py`.

**For the user: `00-nt4-contact-sheet.png`** - 13 of today's programs on Windows NT 4.0 SP1, with what is right and what is wrong under each picture. It is made again when the faults below are gone.

## Windows NT 4.0 SP1 (build 1381) - IN WORK
VM: /home/claude/vm/nt/nt4 (C: = copy of the user's image, D: = programs), QEMU `-cpu coreduo,level=2` (with the CPUID level of a real Core Duo QEMU itself stops while NT 4.0 SP1 starts), 256 MB, 640x480, 16 colours. Boots in 45 - 200 s.

| Program | SEEN on NT 4.0 SP1 | Open |
|---|---|---|
| REX's own setup | installs, "installed" message, asks for a restart (01), Desktop icon, Add/Remove entry, REXCFG opens and asks for a program | no entry in the Start menu; uninstall not tried |
| PuTTY 0.85 | configuration window right (02) | pages, About, a connection |
| Everything 1.4 | main window, tray icon (03) | search |
| SumatraPDF 3.6.1 | start page (04) | its light grey is dotted; a PDF |
| Process Explorer 17 | process tree, icons, tray icon (05) | text of the licence dialog at the first start; dotted colours |
| HxD 2.5 | main window (06) | pictures of disabled toolbar buttons |
| BOOTICE 1.3.4 | main window with its tabs (07) | too bold letters; disk list (floppy first, others not looked at) |
| CPU-Z 3.02 | main window (08) | "init driver error 2" (left over from the frozen run before; to be tried with a clean registry) |
| Notepad++ 8.9.9.1 | original installer to its end (09), typing, tabs, menus (12) | installer: first and last page empty (10, 11), "Run Notepad++" at its end answered by Explorer with an error; disabled toolbar pictures; pin on the tab black |
| IrfanView 4.76 | original installer to its end (14), main window with toolbar (15): right | pictures, dialogs |
| WinRAR 7.01 | original installer to its end, main window (13) | too bold letters in the setup; toolbar pictures missing, file list not painted, an empty first window |
| Winamp 5.92 | original installer to its end (17, 18), its first setup starts | asks for the VC++ runtime (16), DirectX component, RUNDLL error at the end (19), bullets drawn as bars; the player itself |
| 7-Zip 26.06 | original installer to its end, File Manager (21) | icons in the list |
| Rufus 4.16 | main window (20) | too bold letters |

### Faults found and fixed (commits 18a8c702, ee78f4ae, details in the messages)
1. REXCORE's hook for the program's own file took over every redirected import when CreateFileW was the first import of KERNEL32 - every system but NT 3.1.
2. The system's COMCTL32 4.70 is too old for today's programs: RetroExtender's is used below 5.80.
3. GetDiskFreeSpace(Ex) with NULL, window procedures with a wrong calling convention, unknown extended styles, TLS index 0, the kernel's performance counter with interrupts off (CPU-Z froze the machine).

### Being fixed now (causes measured or seen)
* Fonts: "Segoe UI", "Tahoma", "MS Shell Dlg 2" are not on NT 4.0, GDI takes the bold System font. RetroExtender's font choice (batches 148, 149) is bound on NT 3.x only.
* Icons in lists (SHGetFileInfoW), disabled toolbar pictures, WinRAR's toolbar and list.
* First and last page of NSIS installers.
* explorer.exe FILE, RUNDLL32 with a program's own DLL, VC++ runtime keys.

## Next
Pale Moon, Firefox 115, Java 8, DirectX / OpenGL tests, a film on NT 4.0; then the faults one after the other; then Windows 2000.
