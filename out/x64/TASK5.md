# x64, 28 Dec 20:15 (read sr/BRIEF.md first, its last part above all; then out/x64/STATUS.md and docs/REX64.md)
The user: "especially x64, it will open an era". There are uncommitted changes of your predecessor in src/rex64/r64main.c and test/mk.sh: read them first.
1. Firefox 162.0.2 x64 on 32-bit XP: page (51) and About box (52) seen; with the About box several boxes "RetroExtender - x64 programs: Unhandled exception c0000005 at MOZGLUE.DLL + 47599: reading 1c" of other processes: find the cause and repair it. Then a page over HTTPS.
2. After 6f61b1ad (398 prototypes corrected or refused): NT64 test on NT 3.1, NT 3.51, 2000 and XP again, and the programs seen before: 7-Zip, Notepad++, HWMonitor, HWiNFO64, CrystalDiskInfo, Teeworlds.
3. What is refused now and programs need: waveOut / DSOUND, fibers, thread pools, the list of services.
4. White patches behind labels in HWiNFO64 (X64_HWIS/HWIA.PNG in /home/claude/out/show) and other small faults of windows; compare with Wine.
5. More systems, HALs (UP, ACPI, MPS; 1 and 2 processors, PAE kernels of 2000/XP), and the interpreter on processors without long mode (speed: the hottest paths).
6. More programs, newest versions: 7-Zip 26, Notepad++, VLC x64, Chrome x64, Python 3.15 x64, Java 25 x64, Rust x64, VS Code x64 (Electron), OBS, Blender or another large one; CPU-Z / GPU-Z x64 with drivers in the driver host.
It must never collide with PSE36NT; no kernel or HAL file is changed.
