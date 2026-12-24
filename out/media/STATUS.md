# media - status (worker `media`, branch wk-media)

Updated after every item, newest on top. SEEN = seen on Windows NT 3.1 in the VM; everything else is said as what it is (built, under Wine, planned).

## 22 Dec, 20:45 - Media Player Classic looked at closely; mixer, MIDI streams; Media Foundation's DLLs built
* SEEN on NT 3.1 (17 - 21): the player's film with its sound (recording against the film's own sound: unbroken 0.16 - 10.56 s, after a pause on to 23.44 s), menus with all texts (21), options with all pages (20), open dialog, properties, play list, full screen and back, single pictures (19), the end of the film (00:32 / 00:32). It draws with VMR9 on REXDX's Direct3D 9.
* Five faults found with it, all in the common layer: menus with nothing but shortcuts (GetMenuString without a buffer), dialogs 8 points too narrow (AdjustWindowRect of a DS_MODALFRAME dialog), the position counted twice after the end, single pictures missing (IVideoFrameStep), a WM_SIZE lost for MFC's control bars (REX's own filter in batch 80: the volume slider was gone after full screen). The first four seen right; the last one, the size grip and "sound follows the single pictures" are built and looked at next.
* SEEN on NT 3.1: MIXTEST (mixer on the device's volume, MIDI stream: eight notes at 0 / 510 / 1005 / 1500 / 2010 / 2250 / 2505 / 2760 ms for 0 / 500 / 1000 / 1500 / 2000 / 2250 / 2500 / 2750); MCITEST with the AVI script OK ("avivideo!film.avi" too); Wine's AVIFile test api: 226 of 228 right, the two left corrected since.
* For the coordinator: `/home/claude/sr/impchk.py` calls names from "W..." on missing: pefile reads only 8192 exports, REXSHIM has more than 9000.
* Commit 8c2cb2e8 (master 9cb0ab62 is in it). Next: MPC-HC 1.7.9 with its LAV filters, MPC-BE, VLC 3.0.24 on NT 3.1; Media Foundation (REXMF.DLL, MFPLAT, MF, MFREADWRITE, RTWORKQ, MP3DMOD are built; packages, first run and tests are next).

## 22 Dec, 18:55 - Media Player Classic plays a film on NT 3.1
* SEEN on NT 3.1 (17-mpc6491-film-mpeg1-nt31.png, 18-mpc6491-start-nt31.png): Media Player Classic 6.4.9.1 (Unicode build of 2010 for Windows 2000 / XP, from its SourceForge project guliverkli2), started through REXLDR with a film: menu, tool bar, slider, volume, status line "Playing 00:05 / 00:32"; the film is the trailer of Big Buck Bunny (Blender Foundation, download.blender.org) as MPEG-1 320x192, played by REX's DirectShow. The picture is dithered: the VM's screen has 16 colours. Sound, menus and dialogs of the player are looked at next.
* SEEN on NT 3.1 since the last entry: MCI films in the program's window, in the driver's own window and full screen, Cinepak AVI by our driver where the system's refuses it (14, 15); MCIWnd with playbar and menu (13); VP8 + Vorbis, MPEG-2 + AC-3 and FLV by DirectShow with unbroken sound 0.00 - 9.99 s (16).
* Fixed: the long-name translation took "avivideo!" in front of a file for a folder; AVIFile's classes for CoCreateInstance; AVIBuildFilter where nothing is registered (the three not run on NT 3.1 yet).
* NOTE for the coordinator: /home/claude/sr/vm.py's `deploy` does not copy REXLDR.COM. A guest with an old REXLDR.COM prepares programs with the old code when they are started from a batch or a console (measured here: old fault came back). My copy /tmp/media/bin/vm.py does it.
* Master 9cb0ab62 is merged (two conflicts: number of runtime DLLs in rexldr.c, order of lines in mkwine.sh), everything rebuilt.
* Next: the player's sound, menus, dialogs; mixer functions of WINMM (batch 283); MPC-HC 1.7.9, MPC-BE 1.9.3, VLC 3.0.24 (all downloaded from their official places); then Media Foundation (MFPLAT, MF, MFREADWRITE build; the decoders' DLL is next).

## 22 Dec, 16:50 - Video for Windows, ACM, AVIFile, first MCI film on NT 3.1; before that: jump, all formats with sound, WMVCORE
* SEEN / HEARD on NT 3.1 (250-MIPS guest with a sound card, recording measured): XviD+MP3, DivX 3+MP3, WMV 8+WMA, H.264+AAC, Cinepak+PCM, MJPEG+MS ADPCM, Theora+Vorbis, MP3, WMA through DirectShow: sound unbroken 0.00 - 9.99 s, EC_COMPLETE. Pictures shown of 250: XviD 250, DivX 3 166, WMV 8 250, H.264 213, Cinepak 250, MJPEG (4:4:4) 45, Theora 94; the rest left out, the sound goes on (10-h264-aac-with-sound-nt31.png). The jump while playing is right now.
* WMVCORE.DLL (IWMSyncReader, IWMReader; Wine's on REXMEDIA): WMTEST on NT 3.1 OK, its W1.WAV the same bit for bit as under Wine (09-wmtest-wma-callbacks-nt31.png). Commit b88e807a.
* Wine's tests ON NT 3.1: quartz filtergraph 7391, 1 failure (UYVY source); dsoundrender 727, 0; WMVCORE 40438: 6 x line 2980 (last WMA frame later than on Windows), 4 x line 2453 (a race in the test).
* AVIFIL32, MSVFW32, MSACM32 (Wine's, with FFmpeg's codecs behind them) on NT 3.1, test program VFWTEST: AVIFile + DrawDib play Cinepak 250 of 250, XviD 251 of 251, MS Video 1 75 of 75 pictures in time (11-, 12-*.png), pictures at 0 / 2 / 4.8 s the same as the host's decoder (50 - 64 dB). ACM to PCM: MS ADPCM, A-law, u-law, GSM identical to FFmpeg's, IMA 55 dB, MP3 / WMA 2 / AC-3 within 1 of 32768; encoders MS ADPCM, IMA, GSM write files (their quality measured under Wine only).
* MCI on NT 3.1: "open SWEEP.MPG type mpegvideo", window, put, play: seen, and heard without a gap 0.00 - 9.99 s, through REXDOOR.DLL named in MCI32. "status" failed: the return type of Wine's command table (13) is unknown to NT 3.1; changed, to be seen again. The driver (Wine's MCIQTZ32) has all digital-video commands now: built, not run yet.
* Measured on NT 3.1: a driver's path as device type is refused (263); its own MCIAVI32 refuses FFmpeg's MS Video 1 AVI (296) and Cinepak (6): such films will go to our driver.
* Fixed in REXLDR: a runtime DLL patched before the copy of another one that gets an alias (RXMSVFW3.DLL) kept the import of the system's old DLL: "entry point ICCompressorChoose not found".
* Running: Wine's tests of msvfw32, msacm32, avifil32 and the DirectShow splitters on NT 3.1.
* Next: MCI registration and redirection in REXSHIM (batch 281), what WINMM of NT 3.1 lacks (mixer, midiStream, joyGetPosEx), then Media Foundation.

## 22 Dec, 13:55 - jumps, pause, volume, full screen; Wine's conformance tests
* My VM runs with `-icount shift=2` and a clock tied to it now (own copy of vm.py, /tmp/media/bin/vm.py): the guest is a machine of constant speed (250 million instructions a second) however busy the host is. Real-time tests with sound were meaningless otherwise (host load 10 - 18).
* SEEN on NT 3.1: 07-grtest-fullscreen-nt31.png (put_FullScreenMode, 640x480, back again), 08-grtest-own-window-nt31.png ("ActiveMovie Window"), pause (goes on at the same millisecond), four pictures by GetCurrentImage at 0 / 1000 / 3480 / 9000 ms: the same as the host's decoder (PSNR 50 dB).
* HEARD (measured): pause film 0.00 - 2.60 / 2.62 - 9.99 s, volume -2000 = 1/10, full screen without a gap, a sound of 0.6 s three times by SetPositions(0) + Run.
* Jump while playing (SetPositions 6000): worked, but the sound began 1.5 s too early and the film stood for that time. Fixed, to be seen again.
* Wine's own tests of quartz / devenum / msdmo (tools/mkwtest.sh) under Wine with my DLLs: only 8 of some 24,000 checks fail that do not fail in Wine itself (see the commit), 15 pass that Wine fails. Not run on NT 3.1 yet.
* Speed on that 250-MIPS guest: 320x240 MPEG-1 in its own size 25 pictures a second, none dropped; scaled to 400x300 some 14 a second (the rest are left out, the sound goes on). To be improved.
* QEDIT and AMSTREAM are built, not tried.

## 22 Dec, 12:45 - early goal reached: an MPEG-1 film with sound on NT 3.1
* SEEN (01-grtest-mpeg1-nt31.png): MPEG-1 + MPEG audio, 320x240, in the program's own window, calls of a game (RenderFile, put_Owner, put_WindowStyle, SetWindowPosition, put_MessageDrain, SetNotifyWindow, Run), to EC_COMPLETE; dithered in 16 colours.
* HEARD (recording of the emulated card, measured): the film's sound is one unbroken run 0.01 - 9.99 s; WAV the same.
* SEEN, pictures only (no sound card then): Cinepak AVI (02), XviD AVI (03), DivX 3 AVI (04), WMV 8 (05), H.264 MP4 (06), MPEG-2, MPEG-1 without sound: all to EC_COMPLETE.
* Fixed on the way: Wine's DirectSound renderer lost the first second to gaps, told the end too early for short sounds, had no common clock with the sound card (rewritten in quartz.patch); RT\ copies loaded by their registered path never followed an update (REXCORE rt_fresh).
* Commits 7e24011, and the one with REXMEDIA.DLL after it.
* Next: seeking, pause, full screen, volume, frame comparison; then QEDIT / QCAP / AMSTREAM / QASF, Wine's own tests.

## 22 Dec, 11:35 - the whole chain plays under Wine (not yet on NT 3.1)
* Nothing SEEN on NT 3.1 yet: that is the next step.
* QUARTZ, DEVENUM, MSDMO (Wine 11.0) and REXMEDIA.DLL (FFmpeg 7.1.3, LGPL parts, C code for i586, 7.5 MB) are built. Under Wine 9.0, with these DLLs instead of its own, GRTEST plays an MPEG-1 film (320x240, 10 s) in its own window to EC_COMPLETE; picture looked at, right. No sound device there: sound not heard.
* REXSHIM batch 280 written and built (classes of DirectShow, registration once per system); not run yet.
* Commit 3798e40.

## Notes for the coordinator
* `src/dx/dxscreen.c` and `dxfmt.c` are compiled into QUARTZ.DLL as well (as OPENGL32.DLL does): used unchanged.
* `src/test/dstest.c` is the games worker's DirectSound test; my DirectShow test is **GRTEST** (src/test/grtest.c).
* REXMEDIA.DLL is 7.5 MB: I commit it at milestones only.
