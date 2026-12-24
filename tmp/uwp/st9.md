## 9. Sound as games for the Store make it, on NT 3.1 (23 Dec) - SEEN AND HEARD (11-nt31-uwp-xaudio2-sound.png)
* `SOUNDAPP.APPX` (own): Media Foundation's source reader (new: batch 422, on REXMEDIA.DLL) reads a WAVE, an MP3 and an AAC file, the last through StorageFile.OpenReadAsync and MFCreateMFByteStreamOnStreamEx; XAudio2 2.9 (XAUDIO2_9.DLL is REX's 2.8 under another name) plays them. The recording of the sound card, measured: 440 Hz left / 660 Hz right; an octave lower 220 / 330 Hz; the third only on the left, 440 Hz. As it should be.
* src/test/mfrtest.c on NT 3.1: 450 checks right, 0 wrong; WAVE byte for byte, the sums of MP3, AAC and MPEG-4 the same as under Wine; also with a callback, as float, in one channel, and jumps.
* Not there: streams undecoded, files from the network, IMFMediaSource, IMFMediaEngine, sink writers.
* A fault of my own found: batch 421 had joined two names in include/rexapis.h (a comma was missing), so ReadDirectoryChangesW was not in the list any more. Repaired in this commit.
* For the coordinator: /home/claude/sr/vm.py puts XAUDIO2_7/8, X3DAUDIO, XAPOFX, XACTENGINE into ROSRT under long names NT 3.1 does not see ("XAUDIO28.DLL could not be found"); packages have the short names. My copy /home/claude/out/uwp/vm.py takes them from tools/mkpkg.py now (4 lines in deploy()), and has 'REXWRT.dll' in the list.

