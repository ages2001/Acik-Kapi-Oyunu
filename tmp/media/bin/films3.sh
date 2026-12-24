#!/bin/bash
# the sweep in every other format
cd /tmp/media/films || exit 1
F="nice -n 10 ffmpeg -hide_banner -loglevel error -y"; V="testsrc=size=320x240:rate=25:duration=10"
A="aevalsrc=0.3*sin(2*PI*(300*t+60*t*t)):s=44100:d=10"
$F -f lavfi -i "$V" -f lavfi -i "$A" -ac 2 -c:v libx264 -pix_fmt yuv420p -b:v 700k -c:a aac -b:a 128k SWH264.MP4
$F -f lavfi -i "$V" -f lavfi -i "$A" -ac 2 -c:v msmpeg4 -vtag DIV3 -b:v 900k -c:a libmp3lame -b:a 128k SWDIVX3.AVI
$F -f lavfi -i "$V" -f lavfi -i "$A" -ac 2 -c:v cinepak -c:a pcm_s16le SWCINE.AVI
$F -f lavfi -i "$V" -f lavfi -i "$A" -ac 2 -c:v mjpeg -q:v 5 -c:a adpcm_ms SWMJPEG.AVI
$F -f lavfi -i "$V" -f lavfi -i "$A" -ac 2 -c:v libtheora -q:v 6 -c:a libvorbis SWTHEO.OGV
$F -f lavfi -i "$V" -f lavfi -i "$A" -ac 2 -c:v libvpx -b:v 700k -deadline realtime -cpu-used 8 -c:a libvorbis -f webm SWVP8.WBM
$F -f lavfi -i "$V" -f lavfi -i "$A" -ac 2 -c:v mpeg2video -b:v 2500k -c:a ac3 -b:a 192k -f vob SWAC3.VOB
$F -f lavfi -i "$V" -f lavfi -i "$A" -ac 2 -c:v flv -b:v 800k -c:a libmp3lame -b:a 128k SWFLV.FLV
ls -l SW*
