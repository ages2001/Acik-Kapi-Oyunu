# apps - programs on NT 3.1 (from 22 Dec 22:10)
In this order; each with a picture of the working program, menus and dialogs looked at, faults fixed in the common layer:
1. Word 2007 (VM office, installed): the drawing faults, then Excel and PowerPoint, then SP3 (out/office/STATUS.md; MSOINTL.DLL's 64 KB of zeros is still unexplained)
2. Chrome 159's window and first page (VM net; out/net/STATUS.md), then Chromium / Supermium, VS Code / Electron, Visual Studio
3. PeaZip's main window, DiskGenius, CPU-Z, GPU-Z, AIDA64, HWiNFO32 (VM apps)
4. MPC-HC, VLC, OBS, Media Foundation (VM media)
5. Second wave: Steam, WhatsApp, Discord, MS Teams, Zoom, AnyDesk, VirtualBox / VMware / QEMU, IE 9, Foxit, the newest official Office (Microsoft's own source only), Claude / ChatGPT / Gemini desktop, balenaEtcher (its disk list: worker os)

## 22:26 - the user: "86Box, QEMU, VirtualBox, Hyper-V, VMware etc. too, do not forget them"
Item 5 grows: QEMU (32-bit builds), Bochs, 86Box / PCem (they need the BIOS files of the emulated machines, which are not ours to hand out: tested up to that message unless the user attaches his own), DOSBox / DOSBox-X, Virtual PC 2007, VirtualBox (last 32-bit hosts: 6.0; its driver VBoxDrv.sys needs REXK's kernel layer), VMware Workstation / Player (last 32-bit hosts: 10 / 6). A guest system started in them is the picture.
Hyper-V is a part of 64-bit Windows itself (hypervisor loaded by its boot loader), not a program that can be installed: only its management console could run, on XP x64; note it, do not spend time on it now.
