#!/usr/bin/env bash
# mksnd.sh FOLDER - what soundapp needs: three sound files (needs ffmpeg) and the import library of XAUDIO2_9.DLL
# by the Retro Driver Consortium (initial development: ages2001)
set -eu
D="$1"; mkdir -p "$D"
ffmpeg -v error -y -f lavfi -i "sine=frequency=440:duration=3:sample_rate=44100" -f lavfi -i "sine=frequency=660:duration=3:sample_rate=44100" -filter_complex "[0][1]amerge=inputs=2" -c:a pcm_s16le "$D/a.wav"
ffmpeg -v error -y -i "$D/a.wav" -c:a libmp3lame "$D/b.mp3"; ffmpeg -v error -y -i "$D/a.wav" -c:a aac "$D/c.m4a"
printf 'LIBRARY XAUDIO2_9.DLL\nEXPORTS\nXAudio2Create@12\n' > "$D/xa.def"; i686-w64-mingw32-dlltool -k -d "$D/xa.def" -l "$D/libxa29.a"
printf 'LIBRARY MFPLAT.DLL\nEXPORTS\nMFCreateMFByteStreamOnStreamEx@8\n' > "$D/mf.def"; i686-w64-mingw32-dlltool -k -d "$D/mf.def" -l "$D/libmfx.a"
