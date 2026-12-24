#!/bin/bash
# films whose sound tells its own place (a sweep)
cd /tmp/media/films || exit 1
F="nice -n 10 ffmpeg -hide_banner -loglevel error -y"
A10="aevalsrc=0.3*sin(2*PI*(300*t+60*t*t)):s=44100:d=10"; A60="aevalsrc=0.3*sin(2*PI*(200*t+20*t*t)):s=44100:d=60"
$F -f lavfi -i "testsrc=size=320x240:rate=25:duration=10" -f lavfi -i "$A10" -ac 2 -c:v mpeg1video -b:v 1150k -g 15 -bf 2 -c:a mp2 -b:a 192k -f mpeg SWEEP.MPG
$F -f lavfi -i "testsrc=size=320x240:rate=25:duration=60" -f lavfi -i "$A60" -ac 2 -c:v mpeg1video -b:v 1150k -g 15 -bf 2 -c:a mp2 -b:a 192k -f mpeg LONG.MPG
$F -f lavfi -i "testsrc=size=320x240:rate=25:duration=10" -f lavfi -i "$A10" -ac 2 -c:v mpeg4 -vtag XVID -b:v 900k -c:a libmp3lame -b:a 128k SWEEP.AVI
$F -f lavfi -i "$A10" -ac 2 -c:a libmp3lame -b:a 128k SWEEP.MP3
$F -f lavfi -i "$A10" -ac 2 -c:a pcm_s16le SWEEP.WAV
$F -f lavfi -i "$A10" -ac 2 -c:a wmav2 -b:a 128k SWEEP.WMA
$F -f lavfi -i "testsrc=size=320x240:rate=25:duration=10" -f lavfi -i "$A10" -ac 2 -c:v wmv2 -b:v 900k -c:a wmav2 -b:a 128k SWEEP.WMV
$F -f lavfi -i "aevalsrc=0.3*sin(2*PI*(300*t+600*t*t)):s=22050:d=0.6" -ac 1 -c:a pcm_u8 SHORT.WAV
ls -l SWEEP.* LONG.MPG SHORT.WAV
