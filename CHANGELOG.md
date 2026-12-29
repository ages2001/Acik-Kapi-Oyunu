# Changelog

## 1.0 — Initial Release

- **Windows NT 3.1 – 4.0** (`bin/NT/PSE36NT.SYS`) and **Windows 2000 / XP, 32-bit**
  (`bin/2KXP32/PSE36NT.SYS`, standard kernel): a kernel driver that turns all the memory above
  4 GB into one FAT32 disk, X:, and puts Windows' paging files on it.
  - X: is formatted at every start (no 32 GB limit, up to 2 TB; 32 KB clusters) with the folders
    `PF01` … `PFnn`. The driver writes one paging file per folder, at most 4095 MB each, into
    the paging-file list (`X:\PF01\pagefile.sys`, …) and keeps every other entry; up to 16
    paging files in all.
  - Memory is reached through a PSE-36 4 MB page-directory window.
  - Memory from the registry (`BaseMB` / `SizeMB`), the E820 map stored by `NTDETECT.COM`
    (2000 / XP, NTCPUPAE loader pair) or SMBIOS type 19 (also a structure table above
    4 GB). Several ranges are merged and every 4 MB page is checked before use.
  - A PAE kernel is refused at start-up. `Status` and `TotalMB` are written to the registry.
  - Handles the disk IOCTLs of NT 3.1 – XP, including the `_EX`, length and hot-plug queries,
    and on 2000 / XP the paging usage notification without which no paging file is created.
  - `SingleVolume` = 0 gives FAT16 disks R:, S:, … of up to 2047 MB instead.
  - `PSE36UI.EXE` keeps running on NT 3.1 when the hook is refused to its second copy (error 14);
    before, the RAM line in the About box could be missing. Only `bin/NT` was rebuilt for this.
  - Setup updates an installed FATWIN / FATNT that is older than the `FATWIN.SYS` in its folder; the
    old driver stays as `FATWIN.OLD`.
  - **Hibernation**: X: is saved to save files of the driver's own (`PSE36HIB.*` in
    `HiberPath`, by default the Windows folder; made and grown as needed, only blocks written
    since the last save) and put back at resume; without enough free space the hibernation
    is refused with the reason (`Hibernation`, `HiberSave` under `Parameters`). Stand-by
    keeps the memory.
    - 2000 / XP: a power device of the driver's own (`Root\PSE36NT\0000`, class System,
      hidden, no INF needed) saves at the hibernation query; later writes go to a journal in
      memory below 4 GB; a token on X: tells at resume whether the contents were kept. If
      the device does not start or is removed, hibernation is turned off.
    - NT 3.1 – 4.0: with WINPOWER's `WPSLP3.SYS` and RLDR 1.1. PSE36NT finds WPSLP3 by itself
      and puts itself in front of its device-control entry: it saves X: before WPSLP3 writes
      its image, or refuses in WPSLP3's own result; writes to X: wait in a queue meanwhile.
      NT 3.1 – 3.51 find the save files' sectors by markers (no
      `FSCTL_GET_RETRIEVAL_POINTERS`).
- **FATWIN 1.4** (`bin/NT/FATWIN.SYS`, `FATINST.EXE`): the FAT32 driver that NT 3.1 – 4.0 need
  for X:, from the FATWIN project.
- **`PSE36SET.EXE`**: one build per family folder. A copy started on the wrong Windows names the
  right folder; Windows 95 / 98 / Me are refused.
  - Checks first and stops with an error message when there is no PSE-36, when 2000 / XP runs
    a PAE kernel, on an unsupported Windows, without administrator rights, or when files
    are missing. The PAE check reads the running kernel's file and looks for the PAE module
    names (`ntkrnlpa.exe` / `ntkrpamp.exe`) in it. It does not depend on `boot.ini`
    switches or on the kernel's file name.
  - Asks for confirmation (Install / Cancel) and ends with Restart Now / Restart Later.
  - Its windows (questions and messages alike): a dark blue band with the PSE36NT icon and
    title, the message icon and text, and the buttons; sized to the text so that nothing is
    cut off; 16 VGA colours only, for NT 3.1's displays.
  - NT 3.1 – 4.0: when FATWIN is not installed, asks in a separate window (Install FATWIN /
    Cancel) and runs `FATINST.EXE`. FATWIN counts as installed when the file the FAT file
    system is loaded from (Fastfat's `ImagePath` or `FASTFAT.SYS`, or an enabled `fatwin` /
    `fatnt` service's file) contains "fatwin" or "fatnt"; then nothing is asked.
  - Stops a running PSE36UI (event `PSE36UI_QUIT`) before it copies. Files in use are
    renamed and replaced at once; the old ones go at the restart.
  - Leaves hibernation on (the driver saves X:). On 2000 / XP a power device left behind by
    an earlier copy is removed at a new installation.
  - `PSE36SET /REMOVE` removes everything. Reinstalling before the restart that a removal
    asked for is safe: the removal's pending deletes are cancelled.
- **`PSE36UNI.EXE`**: the uninstaller, copied to the system folder and listed in Add/Remove
  Programs (NT 4.0 and later). The paging files on X: are taken out of the paging-file list;
  FATWIN stays installed. The save files `PSE36HIB.*` are deleted; on 2000 / XP the power
  device is removed and hibernation is turned off until the restart.
- **`PSE36UI.EXE` / `PSE36UI.DLL`**: "(<n> <unit> RAM with PSE36)" after the RAM size, in the
  unit and number format that Windows uses there:
  - System Properties on NT 4.0, 2000 and XP;
  - Program Manager's About box on NT 3.x.

  The line is wrapped or the box widened so that the text fits.
- **`tests/p36test.c`**: a file write / read-back test and a memory-pressure test; `set` and
  `show` for the values under `Parameters` (NT 3.1 has no registry import), `hiber on|off`.
- **`tests/p36run.c`**: a test service (`P36RUN`) that carries out the lines of `D:\RUN.TXT` at
  the start (commands, `sleep N`) and logs them to `D:\RUN.LOG`, for tests without a logon.
