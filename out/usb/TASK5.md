# usb, 28 Dec 20:15 (read sr/BRIEF.md first, its last part above all; then out/usb/STATUS.md)
1. The user agreed (28 Dec, 19:49) that REXK answers yes to SeLoadDriverPrivilege on Windows NT 3.1 only, for members of Administrators only. Written by the coordinator, built, NOT tested: src/kernel/rexkx.c, rk_w_SeSinglePrivilegeCheck, rx_caller_is_admin (wk-me 0ce29815).
   Test: HWiNFO32 on NT 3.1 as administrator (its device \\.\HWiNFO_206 gave error 5 before); as a user who is no administrator it must stay refused; other privileges unchanged. The disk of vm/usb is ready for it (53 = before).
2. ImDisk's set-up script on NT 4.0 with the merged shell_line/script_line (vm/usb/nt4rex.qc2 is the base; fresh4.sh, tour4.sh; 54 = a look after the merge).
3. Browsers on NT 3.1, then 3.51: r3dfox https://github.com/Eclipse-Community/r3dfox/releases/download/v152.0.4-hotfix/r3dfox-152.0.4.en-US.win32.installer.exe ; lun3r (New Moon) and hydra (Serpent) from SourceForge, project lun3r, folder v2025.04.28 or later (lun3r-2025.04.28.win32.installer.exe). Longboard and Aura are done (50-52), but no network/HTTPS yet: do that.
4. x86 programs with their own drivers on NT 3.51, 2000, XP (CPU-Z, HWiNFO32, HWMonitor, ImDisk, UltraISO, GPU-Z, LibreHardwareMonitor, Process Explorer/Monitor); CPU-Z's empty Chipset and Graphics pages on NT 4.0: cause.
5. An updated REXK.SYS is only taken at the next start of Windows (62f6b043): test it once more with an update by REXSETUP.
6. Inside Out Networks USB: 2.70, 3.10, 4.04 on NT 3.1; one first and one last version on NT 3.5; 4.10 over 4.06 without a restart; a USB keyboard before the first restart on NT 3.1.
7. VirtualBox, DAEMON Tools, WinPcap/Npcap: what can work, what cannot and why (tools/drvscan.py); NDIS functions NT 3.x lacks for WinPcap.
