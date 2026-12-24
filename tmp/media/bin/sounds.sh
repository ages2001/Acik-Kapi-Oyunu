#!/bin/bash
# the sweep as WAV files of every kind the ACM knows
cd /tmp/media/films || exit 1
F="nice -n 10 ffmpeg -hide_banner -loglevel error -y -i SWEEP.WAV"
$F -c:a adpcm_ms SWMSAD.WAV; $F -c:a adpcm_ima_wav SWIMA.WAV; $F -c:a pcm_alaw SWALAW.WAV; $F -c:a pcm_mulaw SWULAW.WAV; $F -ar 8000 -ac 1 -c:a gsm_ms SWGSM.WAV; $F -c:a libmp3lame -b:a 128k SWMP3.WAV; $F -c:a wmav2 -b:a 128k SWWMA2.WAV; $F -c:a ac3 -b:a 192k SWAC3.WAV
$F -ar 22050 -ac 1 -c:a pcm_s16le SW22.WAV
ls -la SW*.WAV
