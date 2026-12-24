# Worker `media`: DirectShow and the other media layers

Read `/home/claude/sr/BRIEF.md` first (rules, tools, honesty rules - all binding). `source /home/claude/out/media/env.sh` in every shell call.
REPO=/home/claude/wt/media (branch wk-media), VM=/home/claude/vm/media (NT 3.1), OUTDIR=/home/claude/out/media, scratch /tmp/media, REXSHIM batches **280-299**.

## Why
The user wants every function closed that games like GTA Vice City / San Andreas need (their executables themselves are NOT used or started - decided; only their import tables and GUIDs were read). What REX lacks there is **DirectShow**:
Vice City asks for CLSID_FilterGraph with IGraphBuilder, IMediaControl, IMediaEventEx, IMediaSeeking, IVideoWindow (its logo films are MPEG-1 files, RenderFile + put_Owner + put_WindowStyle + SetWindowPosition + put_MessageDrain + SetNotifyWindow + Run);
San Andreas the same plus DirectSound 8 renderer, filter mapper, system device enumerator, sample grabber, and WMVCORE.DLL (IWMReader / IWMSyncReader: the player's own music). K-Lite / LAV / VLC / Winamp / OBS / Windows Media Player class programs, Office (films in slides) and .NET / WPF
(MediaElement) need the same layer. Windows NT 3.x, NT 4.0 and 95 have no DirectShow at all.

## The design (decided; deviate only with a measured reason)
1. **quartz.dll, devenum.dll, qedit.dll, amstream.dll, msdmo.dll (later qcap, wmvcore, evr) from Wine 11.0**, built with `tools/mkwine.sh` like gdiplus and msvcrt (Wine 11.0 sources: /home/claude/dl/wine11/wine-11.0 has dlls/{quartz,devenum,qedit,qcap,amstream,msdmo,winegstreamer,wmvcore,mfplat,
   iccvid,msrle32,msvidc32,*.acm,avifil32,msvfw32,msacm32,mciavi32,mciqtz32,mciwave,mciseq,winmm} and libs/strmbase, strmiids, dxguid; the whole archive is /home/claude/dl/wine11/t/wine-11.0.tar.xz - copy to your own build/winesrc, do not change that one).
   mkwine.sh needs: libstrmbase, type library (control_tlb.idl -> widl -t) as a resource, .rgs registration or a replacement for it.
   They only take their place where the system has none (NT 3.x, NT 4.0, 95): a system with its own DirectShow (98 with DirectX media, 2000, XP) keeps it.
2. **REXMEDIA.DLL**: Wine's `winegstreamer/quartz_parser.c` (decodebin / MPEG-1 splitter / AVI splitter / WAVE parser filters), `quartz_transform.c` (MPEG video / audio, MP3 decoder filters) and later `wm_reader.c`, with the GStreamer side (`wg_parser_*`, `wg_transform_*`, see unixlib.h) replaced by
   a backend of ours on **FFmpeg** (LGPL 2.1+ parts only; https://ffmpeg.org/releases/ffmpeg-7.1.3.tar.xz answers 200): static libavformat / libavcodec / libswscale / libswresample cut down with `--disable-everything` + a list: MPEG-1/2 program and transport streams, MPEG audio, AVI, WAV, ASF, MOV/MP4,
   Matroska/WebM, FLV, OGG, FLAC, AAC, AC-3; decoders MPEG-1/2/4, MS-MPEG4 v1-3, H.263, H.264, WMV 1-3 / VC-1, MJPEG, Cinepak, MS RLE, MS Video 1, Indeo 2-5, raw video, Theora, VP3-VP9; MP1-3, AAC, AC-3, WMA, Vorbis, Opus, FLAC, ALAC, PCM, ADPCM (MS, IMA), GSM. `--cpu=i586`, no threads, C code only at first
   (an SSE unit without the system's support for its registers would destroy other programs' state: use MMX / SSE only behind the test REX already has, WINSIMD / IsProcessorFeaturePresent).
   No separate threads are needed in the backend: each output pin's own thread asks for the next buffer; it reads packets (through IAsyncReader::SyncRead) under one lock and queues what belongs to the other pins.
3. **REXSHIM** (batch 280): CoCreateInstance / CoGetClassObject of DirectShow's classes finds these DLLs when the system has no class of that name (see how `rexsh_dx_create` in src/shim/shimapi120.c is hooked into src/shim/shimapi16.c), and registers their filters once per system
   (IFilterMapper2 reads them from the registry), so that filters a program installs itself (LAV, ffdshow, K-Lite) take part.
4. The picture: Wine's video renderer draws with StretchDIBits. On displays with 16 / 256 colours it has to be dithered (src/dx/dxscreen.c and src/wine/gdiplus_dither.c have ordered dithering); sound through DSOUND (REXDX.DLL) or waveOut; a machine without a sound card plays the picture alone.
5. Tests: `src/test/dstest.c` = the call sequence of a game above, on films you make yourself with the host's ffmpeg (MPEG-1 320x240 with MP2 sound, AVI Cinepak + PCM, MP3, WAV, WMV + WMA) - no copyrighted material; frame pictures compared with the host's decoder; seeking, stop / run, volume, EC_COMPLETE, window owner, full-screen.
   Then Wine's own conformance tests of quartz / devenum / qedit (dlls/*/tests) as far as they build with mingw.
6. After that, in this order: WMVCORE (IWMReader, IWMSyncReader) on the same backend; Video for Windows (AVIFIL32, MSVFW32, MCIAVI and its codecs) and the ACM codecs for NT 3.1 (Wine's); MCI (mciqtz: MPEG films by MCI, mciseq, mcicda); Media Foundation (mfplat, mf, mfreadwrite) for what is newer;
   then real programs: Media Player Classic Home Cinema / MPC-BE (official builds), VLC 3 (get.videolan.org), Winamp's DirectShow input, K-Lite's parts, the XXL 2 demo of /home/claude/dl/demos/xxl2demo if it plays films with DirectShow, San Andreas-like user tracks (WMA) with your own test program.

The `games` worker owns src/dx (DirectDraw, Direct3D, DirectInput, DirectSound): tell the coordinator in STATUS.md before you change files there. A second screen size with more colours: `$V boot vga=cirrus`.
After every item: a line in $OUTDIR/STATUS.md, screenshots `$OUTDIR/NN-what.png`, small commits on wk-media. Do not go past an open bug; fixes generic in the common layer.
