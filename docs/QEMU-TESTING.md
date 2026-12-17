# Testing RetroExtender in QEMU

RetroExtender's core mechanism is validated on the Wine loader (faithful to the
NT/XP loader) during development. To exercise it on a real guest OS, boot one of
the test disk images in QEMU and attach the **REX test CD** (`REX.iso`).

## Booting the test images

All supplied images boot from an **IDE** disk except the Windows 2000 image,
which was prepared for **AHCI**. Example (headless, software TCG — add `-enable-kvm`
on a host that has it):

```sh
# NT 3.1 / 3.5x / NT4 / 9x / XP  (IDE)
qemu-system-i386 -M pc -m 64 -cpu pentium \
  -drive file=DISK.vhd,format=vpc,if=ide,index=0,media=disk \
  -cdrom REX.iso -vga std -boot c

# Windows 2000  (AHCI)
qemu-system-i386 -M pc -m 256 \
  -device ich9-ahci,id=ahci \
  -drive file=win2000test.vhd,format=vpc,if=none,id=hd0 \
  -device ide-hd,drive=hd0,bus=ahci.0 \
  -cdrom REX.iso -vga std -boot c
```

Tips: give XP/2000 more RAM (`-m 256`/`512`); `-cpu pentium`/`pentium2` suits
the oldest guests. For a visible window drop `-display none`; for headless CI use
`-display none -qmp unix:/tmp/qmp.sock,server,nowait` and grab frames with the
`screendump` QMP command (see `tools/qmpshot.py` in this repo's dev tree).

Boots confirmed during development: **Windows NT 3.1** (to the logon screen) and
**Windows 95** (to the desktop) — see `docs/img/`.

## Windows NT 3.51 (multiprocessor kernel + MPS HAL) under TCG

The NT 3.51 SP5 test tree uses the multiprocessor kernel and HALMPS.  Under
QEMU's TCG it stops at the kernel banner ("1 System Processor ...
MultiProcessor Kernel", idle loop at 8000724Dh) when the emulator runs at
full speed, and starts when the host is busy - a timing race (measured:
alone it hangs, two instances side by side both start).  Two options make it
start every time:

```sh
qemu-system-i386 -M pc -m 512 -cpu coreduo,level=2 -smp 1 -vga std \
  -rtc base=localtime -icount shift=auto \
  -drive file=NT351.raw,format=raw,if=ide,index=0
```

`level=2` limits the CPUID leaves (the kernel faults at start with the full
list), `-icount shift=auto` ties guest time to executed instructions.  The
same run also lost keyboard and mouse input without `-icount`.

## Trying REX inside the guest (from REX.iso)

The CD's `TEST\APP.EXE` imports `GetTickCount64` + `SetFilePointerEx`, which are
absent on 2000/XP, so it normally fails to load. Inside the guest:

```bat
D:
CD \BIN
REXPATCH D:\TEST\APP.EXE C:\APP_REX.EXE REXSHIM.DLL GetTickCount64 SetFilePointerEx
COPY REXSHIM.DLL C:\
C:\APP_REX.EXE          REM now runs, served by REXSHIM
REXCFG C:\APP_REX.RXP   REM optional: edit compatibility settings
```

To test the installer, build a package folder (see `profiles/REXPKG.SAMPLE.INI`)
and run `REXSETUP.EXE` inside the guest; verify the Desktop shortcut + Add/Remove
entry (Explorer hosts) or the program group (Program Manager hosts), then run the
uninstall and confirm it reverses cleanly.

## In-VM findings (real Windows 95)

Beyond the Wine validation (a faithful NT/XP loader, where the REX-patched
7-Zip and Notepad++ run in full), the patched 7-Zip was injected into the real
Windows 95 disk image and booted. This surfaced the honest realities of
deploying onto a **bare Windows 95 RTM** (the hardest, oldest target):

1. **The boot + inject + execute pipeline works** — files copied with mtools,
   a StartUp batch ran on the real desktop (`start` is not a 9x command, so the
   batch must call the exe directly).
2. **Applications need their own C runtime.** 7-Zip is linked against
   `MSVCRT.DLL`, which Windows 95 RTM does not ship. This is a *runtime*, not an
   API gap — deploy a period `MSVCRT.DLL` with the app (REX runtime packs).
3. **The oldest target is the strictest.** Windows 95 **RTM** (1995) lacks
   functions that later 9x releases added, so a 2024 application can need more
   than the two multi-monitor APIs REXSHIM already supplies for it. REX's job is
   to fill *each* such gap; the honest matrix shows the sweet spot is 2000→XP,
   with 9x a strong assist rather than a guarantee for every modern build.

The takeaway matches `COMPAT-MATRIX.md`: REX raises the ceiling and names the
remaining dependencies plainly, rather than pretending a bare 1995 OS runs a
2024 binary unaided.

## Making the REX CD

```sh
# from the project root, after ./build/build.sh all
mkdir -p cd/BIN cd/TEST
cp bin/x86/*.exe bin/x86/*.dll cd/BIN/
# add your own test exe as cd/TEST/APP.EXE
genisoimage -J -r -V REX010 -o REX.iso cd      # or build with pycdlib
```
