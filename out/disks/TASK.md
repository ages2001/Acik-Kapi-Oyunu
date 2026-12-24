# Worker `disks`: disks, USB sticks and SMART as every program expects to see them, on all systems

Read `/home/claude/sr/BRIEF.md` first (rules, tools, honesty rules - all binding). Your places: `source /home/claude/out/disks/env.sh`; REPO=/home/claude/wt/disks (branch wk-disks, from master 245d7d7a);
VM=/home/claude/vm/disks; OUTDIR=/home/claude/out/disks; scratch /tmp/disks; REXSHIM batches **320-339**. New REXSHIM exports: BRIEF.md says how.

## Why (the user, 22 December, 19:28)
"In programs like Rufus, BOOTICE or balenaEtcher the disks and USB sticks must be shown correctly (you can use USBWIN etc.). And for programs that need sound you can use AUDIOWIN etc."
And at 16:20 on SMART: "If the vanilla driver does not support it, use AHCIWIN, NVMEWIN, IDEWIN from the Retro-Driver-Consortium. 'Not supported' is shown only where nothing can be got from the driver, with a fitting message."
Known now: NT 3.1: BOOTICE shows both hard disks with name, size and letters; a USB stick was never tried. NT 4.0 SP1: Rufus' list is empty, BOOTICE begins with the floppy ("IFS: Virtual Disk (1.4 MB, A:)"), the hard disks were
not looked at. Windows 95: BOOTICE's list is empty.

## What it is about
One device view in the common layer, the same for every program: what SETUPAPI / CFGMGR32 (SetupDiGetClassDevs with GUID_DEVINTERFACE_DISK / _VOLUME / _USB_DEVICE / _USB_HUB / _CDROM, properties, SPDRP_*, CM_* parents and ids:
USBSTOR\DISK&VEN_..., USB\VID_xxxx&PID_xxxx\serial), DeviceIoControl (IOCTL_STORAGE_GET_DEVICE_NUMBER, IOCTL_STORAGE_QUERY_PROPERTY with bus type, removable, vendor, product, serial; IOCTL_STORAGE_GET_HOTPLUG_INFO, IOCTL_STORAGE_CHECK_VERIFY,
IOCTL_STORAGE_GET_MEDIA_TYPES_EX, IOCTL_DISK_GET_DRIVE_GEOMETRY(_EX), IOCTL_DISK_GET_LENGTH_INFO, IOCTL_DISK_GET_DRIVE_LAYOUT(_EX), IOCTL_DISK_GET_PARTITION_INFO(_EX), IOCTL_VOLUME_GET_VOLUME_DISK_EXTENTS, FSCTL_LOCK/DISMOUNT_VOLUME,
IOCTL_USB_* of hubs), mount points and volume names (FindFirstVolume, GetVolumeNameForVolumeMountPoint, GetVolumePathNamesForVolumeName), GetDriveType, \\.\PhysicalDriveN, \\.\X:, WM_DEVICECHANGE / RegisterDeviceNotification, WMI
(Win32_DiskDrive, MSFT_Disk) and VDS as far as programs ask - say about the SAME real disks and sticks. What is there already: src/shim/shimapi15, 26, 102, 151, 213, 228, 230 (read them first). On NT 3.x - 4.0 the facts come from
\Registry\Machine\HARDWARE\DEVICEMAP\Scsi, INQUIRY through IOCTL_SCSI_PASS_THROUGH / the driver, and USB ids from the USB driver (registry or its IOCTLs, see its README); on Windows 95/98 from Configuration Manager
(HKEY_DYN_DATA\Config Manager, HKLM\Enum) and INT 13h / int 25h / VWIN32. Nothing invented: what cannot be known is left out or refused with the error the real function would give, never filled with made-up values.

## Drivers (all cloned here, read only: /home/claude/retro-driver-consortium)
* USB: `rdc-usb-windows` (release 0.2.0.0 in its folder releases/ for 95/98/ME, NT 3.1 - 4.0 and 2000 - 7; on 95 and NT 3.1 - 4.0 it needs rdc-winwdm 1.5: clone github.com/Retro-Driver-Consortium/rdc-winwdm the same way, one clone at a
  time), `USBNT` (1.3, NT 3.1 - 4.0, one usbnt.sys), `WINUSB` (1.2, Windows 3.x / 9x). Which of them installs in a VM quickest is your choice; look into /mnt/user-data/uploads for built packages first (read only).
* SATA/IDE/NVMe with SMART: rdc-ahciwin, rdc-idewin, rdc-nvmewin (README.md, "IOCTL interface").
* Sound (for all workers): AUDIONT 1.2 (NT), WINAUDIO 1.2 (9x).
Drivers are used as they are: no change in them, no driver bug worked around inside REX. A fault you find in one goes into STATUS.md with the measurement, for the user.

## Order
1. **NT 3.1** with a USB stick in QEMU (`-device piix3-usb-uhci -drive if=none,id=u,file=stick.img,format=raw -device usb-storage,drive=u,removable=on,serial=...`; also plugged in while running with device_add / device_del). A FAT32 or FAT16
   stick image of about 256 MB with a volume label. Test program DSKTEST (your own): prints everything above for every disk. Then Rufus 4.16 (stick listed as on Windows 10: label, letter, size; its options fill; write a small ISO, e.g. a FreeDOS
   or Tiny Core one, to the STICK IMAGE and compare it afterwards), BOOTICE (hard disks and stick, sizes, letters; MBR/PBR windows), a hot-plugged stick appears and goes in both.
2. **SMART bridge** (taken over from `apps`): CrystalDiskInfo 9.9.5 (/home/claude/dl/cdi) on NT 3.1 with rdc-ahciwin / rdc-idewin and a QEMU disk (QEMU answers SMART READ DATA); then with NT's own ATDISK, which gives nothing: the program must then
   say so in its own way. CrystalDiskMark's list of drives.
3. **NT 4.0 SP1, Windows 95, then 98, 2000, XP, NT 3.5x, XP x64**: the same with the systems' own USB support where they have it. How to boot them: /home/claude/out/nt/ntvm.py + STATUS.md and /home/claude/out/os/osvm.py + STATUS.md (copy the
   script and one overlay, never use another worker's disk). BOOTICE's empty list on 95 and Rufus on NT 4.0 come first there.
4. balenaEtcher (Electron, 64-bit builds today, last ia32 build 1.18.x; from its npm/GitHub sources only if reachable: say plainly if not): its `drivelist` module is C++ on SETUPAPI and the IOCTLs above - write your test after
   its source (npm package `drivelist`), so that Etcher works as soon as Electron does (worker `net`).

After every item: a line in $OUTDIR/STATUS.md (seen / open / next, newest on top), pictures `$OUTDIR/NN-sys-program-what.png`, small commits on wk-disks; `/home/claude/sr/sync.sh` before each new item. One VM at a time, off while you read or
write code (two processor cores for eleven machines). Disk space: about 5 GB for everybody; delete what you no longer need of your own files. Never write to a guest disk while the guest runs. Do not open the archives GTA*, AO_XXL*, FLT-AO-XXL*, Minecraft18*.
