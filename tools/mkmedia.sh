#!/usr/bin/env bash
# mkmedia.sh - build REXMEDIA.DLL: the file formats and codecs behind
#              DirectShow (and Windows Media Format, Video for Windows, Media
#              Foundation) for Windows versions that have none
# by the Retro Driver Consortium (initial development: ages2001)
#
#   tools/mkmedia.sh                     runtime/rosrt/rexmedia.dll
#   RN_TRACE=1 tools/mkmedia.sh          with Wine's TRACE lines (REX_TRACE and REX_WINETRACE=1)
#
# Wine's DirectShow (tools/mkwine.sh quartz devenum ...) takes splitters and
# decoders from its winegstreamer.dll, whose work the GStreamer of the Unix
# system below does.  REXMEDIA.DLL is those filters (dlls/winegstreamer of
# Wine 11.0, LGPL 2.1 or later) on FFmpeg's libraries (LGPL 2.1 or later: no
# part of it that is under the GPL is built) - src/media/rxback.c answers
# the calls Wine makes to its Unix side (unixlib.h).
#
# Needs: mingw-w64 (gcc, widl, windres), make, curl, tar, patch, python3.
# Sources in $REX_MEDIA_SRC (default build/mediasrc): ffmpeg-7.1.3.tar.xz of
# https://ffmpeg.org/releases/; Wine's as in tools/mkwine.sh.
set -eu
HERE="$(cd "$(dirname "$0")/.." && pwd)"
SRC="${REX_MEDIA_SRC:-$HERE/build/mediasrc}"
FV="${FFMPEG_VERSION:-7.1.3}"
OUT="${OUT:-$HERE/runtime/rosrt}"
T=i686-w64-mingw32
J="${REX_MEDIA_J:-1}"
F="$SRC/ffmpeg-$FV"
mkdir -p "$SRC"
if [ ! -d "$F/libavcodec" ]; then
    [ -s "$SRC/ffmpeg-$FV.tar.xz" ] || curl -fsSL -m 900 -o "$SRC/ffmpeg-$FV.tar.xz" "https://ffmpeg.org/releases/ffmpeg-$FV.tar.xz"
    tar -C "$SRC" -xJf "$SRC/ffmpeg-$FV.tar.xz"
fi
# (F/.rex is the patch that is in the tree)
if ! cmp -s "$HERE/src/media/ffmpeg.patch" "$F/.rex"; then
    [ ! -s "$F/.rex" ] || (cd "$F" && patch -s -R -p1 < .rex)
    (cd "$F" && patch -s -N -p1 < "$HERE/src/media/ffmpeg.patch"); cp "$HERE/src/media/ffmpeg.patch" "$F/.rex"
fi

# ---- FFmpeg: what programs of the Windows 95 - 7 years meet in films, games and music
DEMUX="mpegps mpegts mpegvideo mpegtsraw mp3 avi wav w64 asf mov matroska flv ogg flac aac ac3 eac3 dts aiff au caf m4v h264 h263 mjpeg dv vc1 vc1t amr ape tta wv ivf rm
    pcm_u8 pcm_s16le pcm_s16be"
VDEC="mpeg1video mpeg2video mpegvideo mpeg4 msmpeg4v1 msmpeg4v2 msmpeg4v3 h261 h263 h263p flv h264 wmv1 wmv2 wmv3 vc1 wmv3image vc1image mjpeg mjpegb cinepak msrle msvideo1
    indeo2 indeo3 indeo4 indeo5 rawvideo theora vp3 vp4 vp5 vp6 vp6a vp6f vp7 vp8 vp9 dvvideo svq1 svq3 rpza smc qtrle eightbps huffyuv ffvhuff lagarith utvideo fraps
    tscc2 mss1 mss2 yuv4 v210 v410 ulti aura aura2 cyuv cljr asv1 asv2 truemotion1 truemotion2 rv10 rv20 rv30 rv40 png"
ADEC="mp1 mp2 mp3 mp3adu aac_fixed aac_latm ac3_fixed eac3 dca wmav1 wmav2 wmapro wmalossless wmavoice vorbis opus flac alac gsm gsm_ms truespeech amrnb amrwb qdm2 qdmc mace3 mace6
    nellymoser cook ra_144 ra_288 sipr atrac3 imc iac tta wavpack ape speex g723_1 g729 adpcm_ms adpcm_ima_wav adpcm_ima_qt adpcm_ima_dk3 adpcm_ima_dk4 adpcm_yamaha adpcm_swf adpcm_g722 adpcm_g726 adpcm_ct
    adpcm_sbpro_2 adpcm_sbpro_3 adpcm_sbpro_4 pcm_u8 pcm_s8 pcm_s16le pcm_s16be pcm_u16le pcm_u16be pcm_s24le pcm_s24be pcm_s32le pcm_s32be pcm_f32le pcm_f32be pcm_f64le pcm_f64be
    pcm_alaw pcm_mulaw pcm_dvd pcm_bluray pcm_lxf"
PARS="mpegvideo mpegaudio mpeg4video h261 h263 h264 vc1 aac aac_latm ac3 dca flac mjpeg vp3 vp8 vp9 opus vorbis gsm rv34 cook sipr png dvaudio tak amr"
BSF="null vp9_superframe_split mpeg4_unpack_bframes h264_mp4toannexb aac_adtstoasc extract_extradata"
B="$SRC/build"; FB="$B/ff${REX_MEDIA_ASM:+asm}"
CFG="--prefix=/x --enable-cross-compile --cross-prefix=$T- --arch=x86_32 --target-os=mingw32 --cpu=i586 --enable-static --disable-shared
    --disable-everything --disable-autodetect --disable-programs --disable-doc --disable-network --disable-pthreads --disable-w32threads --disable-avdevice --disable-avfilter --disable-iconv
    --disable-debug --disable-runtime-cpudetect ${REX_MEDIA_ASM:---disable-asm}"
for x in $DEMUX; do CFG="$CFG --enable-demuxer=$x"; done
for x in $VDEC $ADEC; do CFG="$CFG --enable-decoder=$x"; done
for x in $PARS; do CFG="$CFG --enable-parser=$x"; done
for x in $BSF; do CFG="$CFG --enable-bsf=$x"; done
mkdir -p "$FB"
if [ ! -f "$FB/.cfg" ] || [ "$(cat "$FB/.cfg")" != "$CFG" ]; then
    echo "[*] FFmpeg $FV: configure"
    (cd "$FB" && "$F/configure" $CFG --extra-cflags="-march=i586 -mtune=generic -fno-asynchronous-unwind-tables -D__USE_MINGW_ANSI_STDIO=0" > configure.log 2>&1) || { tail -30 "$FB/configure.log"; exit 1; }
    printf '%s' "$CFG" > "$FB/.cfg"
fi
echo "[*] FFmpeg $FV: libraries"
make -s -C "$FB" -j"$J" libavformat/libavformat.a libavcodec/libavcodec.a libswscale/libswscale.a libswresample/libswresample.a libavutil/libavutil.a > "$FB/make.log" 2>&1 || { grep -m5 -B2 -A8 "error:" "$FB/make.log"; tail -5 "$FB/make.log"; exit 1; }
[ "${1:-}" != ffmpeg ] || exit 0

# ---- Wine's filters and our side of them
WS="${REX_WINE_SRC:-$HERE/build/winesrc}"; WV="${WINE_VERSION:-11.0}"; W="$WS/wine-$WV"; WB="$WS/build"; GEN="$WB/gen"
[ -s "$WB/lib/libstrmbase.a" ] && [ -s "$WB/libcrt.a" ] || "$HERE/tools/mkwine.sh" quartz
G="$HERE/src/media"; P="$B/wsrc/winegstreamer"; O="$B/obj${RN_TRACE:+t}"; LIBD="$WB/lib"
if [ ! -f "$P/.done" ] || [ "$G/wine-media.patch" -nt "$P/.done" ]; then
    mkdir -p "$P"
    for f in quartz_parser.c quartz_transform.c wg_sample.c wm_reader.c gst_private.h gst_guids.h unixlib.h; do sed '/DebugInfo->Spare\[0\] *=/d' "$W/dlls/winegstreamer/$f" > "$P/$f"; done
    (cd "$P" && patch -s -p1 < "$G/wine-media.patch"); touch "$P/.done"
fi
mkdir -p "$O"
DEFS="-D__WINESRC__ -D_MSVCR_VER=0 -DDECLSPEC_IMPORT= -D_ACRTIMP= -D_CRTIMP= -D__WINE_PE_BUILD -DREX_WINEDLL -DWDLL=\"REXMEDIA\"${RN_TRACE:+ -DRN_TRACE}"
WINC="-I$HERE/src/net/compat -I$GEN -I$W/include -I$W/include/msvcrt"
FL="-march=i586 -mtune=generic -O2 -ffunction-sections -fno-asynchronous-unwind-tables -fno-strict-aliasing $DEFS -Werror=implicit-function-declaration -Werror=int-conversion"
one() { local o="$O/$(basename "${1%.c}").o" s="$1"; shift; OBJS="$OBJS $o"; [ "$o" -nt "$s" ] && [ "$o" -nt "$0" ] && [ "$o" -nt "$G/rxmedia.h" ] && [ "$o" -nt "$P/gst_private.h" ] || "$T-gcc" -c $FL "$@" -I"$P" -I"$G" $WINC -o "$o" "$s" 2> "$O/warnings.txt" || { grep -m3 -A6 error "$O/warnings.txt"; exit 1; }; }
OBJS=""
echo "[*] REXMEDIA"
for f in quartz_parser quartz_transform wg_sample wm_reader; do one "$P/$f.c"; done
one "$G/rxmain.c" -Wall -Wno-unused; one "$G/rxback.c" -Wall -Wno-unused -I"$F" -I"$FB"; one "$G/rxcrt.c" -Wall -fno-builtin
one "$HERE/src/wine/wdbg.c"; one "$HERE/src/wine/wreg.c"; for f in exception setjmp; do one "$W/dlls/winecrt0/$f.c"; done
"$T-gcc" -c -O2 -w $DEFS $WINC -o "$O/uuid.o" "$W/libs/uuid/uuid.c"; rm -f "$O/libu.a"; "$T-ar" rc "$O/libu.a" "$O/uuid.o"
"$T-windres" -I "$G" -O coff -o "$O/rexmedia.res.o" "$G/rexmedia.rc"
FL_="$FB/libavformat/libavformat.a $FB/libavcodec/libavcodec.a $FB/libswscale/libswscale.a $FB/libswresample/libswresample.a $FB/libavutil/libavutil.a"
"$T-gcc" -shared -nostdlib -o "$O/rexmedia.dll" $OBJS "$O/rexmedia.res.o" "$G/rexmedia.def" -L"$LIBD" -Wl,--start-group $FL_ -lstrmbase -lstrmiids -ldxguid "$O/libu.a" -lole32 -loleaut32 "$WB/libcrt.a" "$WB/libmusl.a" -lgcc -Wl,--end-group \
    -luser32 -ladvapi32 -lkernel32 -Wl,-e,_wine_entry@12 -Wl,--enable-stdcall-fixup -Wl,--gc-sections -Wl,-Map,"$O/rexmedia.map" -s
cp "$O/rexmedia.dll" "$OUT/rexmedia.dll"; ls -l "$OUT/rexmedia.dll"

# ---- REXMF.DLL: Media Foundation's transforms and sources, on REXMEDIA.DLL (tools/mkwine.sh mfplat first: its import library)
Q="$B/wsrc/mf"; OM="$O/mf"; mkdir -p "$OM"
if [ ! -f "$Q/.done" ] || [ "$G/wine-mf.patch" -nt "$Q/.done" ]; then
    mkdir -p "$Q"
    for f in aac_decoder video_decoder wma_decoder resampler color_convert video_processor media_source mfplat; do sed '/DebugInfo->Spare\[0\] *=/d' "$W/dlls/winegstreamer/$f.c" > "$Q/$f.c"; done
    (cd "$Q" && patch -s -p1 < "$G/wine-mf.patch"); touch "$Q/.done"
fi
[ -s "$WB/mfplat.obj/mfplat.def" ] || "$HERE/tools/mkwine.sh" rtworkq mfplat
[ "$LIBD/libmfplat.a" -nt "$WB/mfplat.obj/mfplat.def" ] || python3 -I "$HERE/tools/implib.py" "$WB/mfplat.obj/mfplat.def" "$LIBD/libmfplat.a" "$T-dlltool"
python3 -I "$HERE/tools/implib.py" "$G/rexmedia.def" "$OM/librexmedia.a" "$T-dlltool"
echo "[*] REXMF"
FL="${FL/WDLL=\"REXMEDIA\"/WDLL=\"REXMF\"}"; OBJS=""; O_="$O"; O="$OM"
for f in aac_decoder video_decoder wma_decoder resampler color_convert video_processor media_source mfplat; do one "$Q/$f.c"; done
one "$P/wg_sample.c"; one "$G/rxmf.c" -Wall -Wno-unused; one "$HERE/src/wine/wdbg.c"; for f in exception setjmp; do one "$W/dlls/winecrt0/$f.c"; done
O="$O_"
for f in wmcodecdspuuid mfuuid dmoguids; do [ -s "$LIBD/lib$f.a" ] || { echo "lib$f.a is not there: tools/mkwine.sh mf"; exit 1; }; done
"$T-windres" -I "$G" -O coff -o "$OM/rexmf.res.o" "$G/rexmf.rc"
"$T-gcc" -shared -nostdlib -o "$OM/rexmf.dll" $OBJS "$OM/rexmf.res.o" "$G/rexmf.def" -L"$LIBD" -L"$OM" -Wl,--start-group -lrexmedia -lmfplat -lmsdmo -lmfuuid -lwmcodecdspuuid -ldmoguids -lstrmbase -lstrmiids -ldxguid "$O/libu.a" -lole32 -loleaut32 "$WB/libcrt.a" "$WB/libmusl.a" -lgcc -Wl,--end-group \
    -luser32 -ladvapi32 -lkernel32 -Wl,-e,_wine_entry@12 -Wl,--enable-stdcall-fixup -Wl,--gc-sections -s
cp "$OM/rexmf.dll" "$OUT/rexmf.dll"; ls -l "$OUT/rexmf.dll"

# ---- REXDOOR.DLL: what the registry names for MCI's film devices (needs KERNEL32 only)
printf 'LIBRARY REXDOOR.DLL\nEXPORTS\n  DriverProc=DriverProc@20 PRIVATE\n' > "$O/rexdoor.def"
"$T-windres" -O coff -o "$O/rexdoor.res.o" "$G/rexdoor.rc"
"$T-gcc" -march=i586 -mtune=generic -O2 -Wall -fno-asynchronous-unwind-tables -fno-builtin -shared -nostdlib -o "$O/rexdoor.dll" "$G/rexdoor.c" "$O/rexdoor.res.o" "$O/rexdoor.def" -lkernel32 -Wl,-e,_DllMain@12 -Wl,--enable-stdcall-fixup -Wl,--image-base,0x6fd00000 -Wl,--major-os-version,3 -Wl,--minor-os-version,10 -Wl,--major-subsystem-version,3 -Wl,--minor-subsystem-version,10 -s
cp "$O/rexdoor.dll" "$OUT/rexdoor.dll"; ls -l "$OUT/rexdoor.dll"
