#!/bin/bash
# the test films: made here, nobody's work but ours
cd /tmp/media/films || exit 1
F="nice -n 10 ffmpeg -hide_banner -loglevel error -y"
V="testsrc=size=320x240:rate=25:duration=10"
A="sine=frequency=440:beep_factor=4:sample_rate=44100:duration=10"
S="-ac 2"
$F -f lavfi -i "$V" -f lavfi -i "$A" $S -c:v mpeg1video -b:v 1150k -g 15 -bf 2 -c:a mp2 -b:a 128k -f mpeg MPEG1.MPG
$F -f lavfi -i "$V" -c:v mpeg1video -b:v 1150k -g 15 -bf 2 -an -f mpeg MPEG1V.MPG
$F -f lavfi -i "$V" -c:v mpeg1video -b:v 1150k -g 15 -bf 2 -an -f mpeg1video MPEG1.M1V
$F -f lavfi -i "$V" -f lavfi -i "$A" $S -c:v cinepak -c:a pcm_s16le CINEPAK.AVI
$F -f lavfi -i "$V" -f lavfi -i "$A" $S -c:v libxvid -b:v 900k -c:a libmp3lame -b:a 128k XVID.AVI || $F -f lavfi -i "$V" -f lavfi -i "$A" $S -c:v mpeg4 -vtag XVID -b:v 900k -c:a libmp3lame -b:a 128k XVID.AVI
$F -f lavfi -i "$V" -f lavfi -i "$A" $S -c:v msmpeg4 -vtag DIV3 -b:v 900k -c:a libmp3lame -b:a 128k DIVX3.AVI
$F -f lavfi -i "$V" -f lavfi -i "$A" $S -c:v wmv2 -b:v 900k -c:a wmav2 -b:a 128k WMV8.WMV
$F -f lavfi -i "$V" -f lavfi -i "$A" $S -c:v mpeg2video -b:v 2500k -c:a mp2 -b:a 192k -f mpeg MPEG2.MPG
$F -f lavfi -i "$V" -f lavfi -i "$A" $S -c:v libx264 -pix_fmt yuv420p -b:v 700k -c:a aac -b:a 128k H264.MP4
$F -f lavfi -i "$V" -f lavfi -i "$A" $S -c:v msvideo1 -c:a pcm_s16le -t 3 MSVIDEO1.AVI
$F -f lavfi -i "$V" -f lavfi -i "$A" $S -c:v mjpeg -q:v 4 -c:a adpcm_ms MJPEG.AVI
$F -f lavfi -i "$V" -f lavfi -i "$A" $S -c:v rawvideo -pix_fmt bgr24 -c:a pcm_s16le -t 2 RAW.AVI
$F -f lavfi -i "$V" -f lavfi -i "$A" $S -c:v libtheora -q:v 6 -c:a libvorbis THEORA.OGV
$F -f lavfi -i "$V" -f lavfi -i "$A" $S -c:v libvpx -b:v 700k -deadline realtime -cpu-used 8 -c:a libvorbis -f webm VP8.WBM
$F -f lavfi -i "$A" $S -c:a pcm_s16le TONE.WAV
$F -f lavfi -i "$A" $S -c:a libmp3lame -b:a 128k TONE.MP3
$F -f lavfi -i "$A" $S -c:a wmav2 -b:a 128k TONE.WMA
$F -f lavfi -i "$A" $S -c:a libvorbis TONE.OGG
$F -f lavfi -i "$A" $S -c:a flac -f flac TONE.FLA
ls -l
