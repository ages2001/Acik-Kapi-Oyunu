# games - DirectX, games, Java, Minecraft, function coverage (from 22 Dec 22:10)
1. Minecraft Java 1.16.5 past 69 % (VM java, out/java/STATUS.md), 1.8.9 with sound, OpenGL 3.2's colours and memory; Java 17 / 21 sockets on NT 3.1 (batch 264), Java 6, the JDKs
2. XXL 2 demo (VM games): walking with the keys, sound, clean end, the crash when Enter is pressed while the level loads; vertex / pixel shaders on NT 3.1 (VSHTEST); RWTEST
3. GTA 1 / 2 (Rockstar's free versions, if they can still be had from the maker), free games; atrim's and Blox7's / Studio7's programs only when the user attaches them
4. Coverage (out/corpus/STATUS.md): RITEST on NT 3.1, REXNLS.DLL tested, Wine's DBGHELP / OLEACC / UIAUTOMATIONCORE / PROPSYS / MSCMS / MLANG / XMLLITE
gta_sa.exe, gta-vc.exe, the AO XXL ISO and the user's "Minecraft 1.8.exe" are never executed (function lists only).

## 22:20 - the user: "Give the third one more games. Force it, modern games too, GTA 4 and the like."
Alternate from now on: one Java / coverage item, then two games. A game counts as done with a picture of the game itself (menu AND play), sound heard on the way (AUDIONT), a clean end. When it stops: the missing function or
Direct3D feature is written in full in the common layer, then on.
Wave A, older 32-bit ones, quick wins (they show regressions of the merge as well): Chocolate Doom + Freedoom, Quake shareware / GLQuake, OpenTTD, SuperTux, Cave Story, Teeworlds, Half-Life Uplink demo, Unreal Tournament demo, Max Payne demo, Warcraft III demo, Diablo / StarCraft shareware, a Need for Speed demo, Plants vs. Zombies / Zuma demos.
Wave B, Direct3D 9 with shader model 2 / 3 - what GTA IV needs (its maker never gave out a demo, so it is reached through its neighbours): Half-Life 2 demo, Far Cry demo, F.E.A.R. demo, Need for Speed Most Wanted / Carbon / ProStreet demo, Call of Duty 4 demo, BioShock demo, Unreal Tournament 3 demo, Crysis demo (Direct3D 9 path), Devil May Cry 4 and Street Fighter IV benchmark, Resident Evil 5 benchmark.
   Write for it: shader model 3.0 (vertex texture fetch, dynamic branches, gradients, MRTs, float targets, instancing), occlusion queries, XInput, XAudio2 / X3DAudio / XACT, D3DX9, Raw Input, the DirectX June 2010 runtime set-up.
Wave C, Direct3D 10 / 11 and OpenGL 3+: Unigine Heaven / Valley benchmark, Just Cause 2 demo, a Unity 32-bit and an Unreal Engine 3 (UDK) demo, Godot and Ren'Py games, SuperTuxKart, Xonotic, 0 A.D., Warzone 2100, Luanti (Minetest), OpenMW's engine test.
Sources: demos, shareware, benchmarks and open-source games as their makers gave them out (the maker's site, archive.org's copies of the official demo files, npm / pypi). No full commercial games, no cracks, no "no-CD" files, no repacks, no abandonware sites; a demo whose copy protection or online activation refuses is left and noted. What cannot be had from here: write the exact file name down, the user can attach it.
Speed: Direct3D is drawn by the processor here, inside an emulated one: seconds per picture are normal in the VM. Say the measured time per picture; take the smallest resolution and details. Correct pictures come first, then speed (SSE2 paths, fewer copies).

## 22:26 - the user: "Add Undertale and Deltarune too. And all Mario Forever games and their kind. Snes9x, NES, all emulators."
* Undertale: the free demo of its maker (undertale.com); Deltarune: Chapter 1 / the free Chapters 1 & 2 demo (deltarune.com) - both GameMaker, Direct3D 9 / 11. The full versions only when the user attaches his own copy, and never past a protection.
* Mario Forever: every freeware version and its relatives (Mario Forever 2.x to 7.x, Mario Forever Flash, Advance, Minus Worlds, the community editions; Clickteam / Multimedia Fusion and Godot / GameMaker programs), what the user has already sent first. Installers that bring adware: say so, install without it.
* Emulators of consoles: Snes9x, bsnes / higan, ZSNES; FCEUX, Nestopia UE, Mesen, Jnes; VisualBoyAdvance-M, mGBA; Kega Fusion, Gens, BlastEm; Project64, Mupen64Plus; ePSXe, DuckStation, PCSX2 1.6 (last 32-bit); PPSSPP; DeSmuME, melonDS; Dolphin 5 (x64) on XP x64; MAME (32-bit), Stella, RetroArch (32-bit, for old Windows).
  Tested with free homebrew and test programs only (240p Test Suite, nestest, blargg's tests, Blade Buster and the like). No commercial ROMs, no console BIOS files: an emulator that needs one is tested up to there and that is written down.

## 22:28 - the user: "Then try with the ROMs that can be tried. And add PS1/2/3/4/5 emulators."
Free ROMs, as said at 22:26 (homebrew whose makers give it away, test suites). PlayStation:
* PS1: DuckStation (last 32-bit), ePSXe, PCSX-Redux / PCSX-R (PCSX-R has a built-in replacement for the BIOS: test programs run without Sony's file; OpenBIOS of PCSX-Redux is free software)
* PS2: PCSX2 1.4 / 1.6 (32-bit; needs a BIOS file, which is not ours to hand out: set-up assistant, menus and settings; Play! has a replacement of its own and runs homebrew without)
* PS3: RPCS3, PS4: shadPS4, PS5: nothing that runs games yet (SharpEmu, Kyty are experiments). All 64-bit only and made for Windows 10 with Vulkan: XP x64 is the only system of ours they could start on. Last in the order: start, window, menus; say what is missing.

## 22:46 - the user, on Minecraft, launchers and the PS2 BIOS
* Minecraft: "the latest version that officially supports 32-bit operating systems is 1.20.4; current releases like 26.4.1 require 64-bit." So the goal on the 32-bit systems is **1.20.4** (Java 17, 32-bit builds of Azul / BellSoft; OpenGL 3.2 core) after 1.8.9 and 1.16.5, in its demo mode; 1.20.5 and later, 26.4.1 last (Java 21 / 25, 64-bit), only on XP x64.
* Launchers: MultiMC (32-bit build, Qt 5), Prism Launcher (legacy / Qt 5 builds), ATLauncher and HMCL (Java programs), Technic Launcher, GDLauncher (Electron), Mojang's own old launcher (Minecraft.exe of 2013-2020). Window, settings, "add instance", Java detection, list of versions from the real internet. No account is typed in anywhere: signing in is the user's own business; stop at that page. No launcher that gives the game away without an account (TLauncher and the like).
* PS2 BIOS: the user has attached a pack (/mnt/user-data/uploads/0888f691-ps2-bios-usa.zip, read only) with the files of four different console models. Do not use it yet: the coordinator asks him which console is his; only that model's file would be taken, inside the VM only, never into the repository, the package or a picture's folder. Until then PCSX2 as said at 22:28.
