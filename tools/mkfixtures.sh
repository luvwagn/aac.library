#!/bin/sh
# The test files: 3 s of gliding tones and pink noise (nothing copyrighted),
# made with FFmpeg's own AAC encoder (AAC-LC; it makes no HE-AAC).
set -eu
cd "$(dirname "$0")/../tests/fixtures"
FF="ffmpeg -hide_banner -loglevel error -y"
$FF -f lavfi -i "aevalsrc=0.3*sin(2*PI*(220+40*sin(2*PI*0.25*t))*t)+0.2*sin(2*PI*660*t)*sin(2*PI*0.5*t)|0.3*sin(2*PI*330*t)+0.15*sin(2*PI*(880+200*sin(2*PI*0.1*t))*t):s=44100:d=3" \
    -f lavfi -i "anoisesrc=c=pink:a=0.08:d=3:r=44100:seed=7" \
    -filter_complex "[0][1]amix=inputs=2:normalize=0,aformat=channel_layouts=stereo" /tmp/aac68k-src.wav
PAN="pan=5.1|FL=c0|FR=c1|FC=0.5*c0+0.5*c1|LFE=0.1*c0|BL=c0|BR=c1"
$FF -i /tmp/aac68k-src.wav -c:a aac -aac_pns 0 -b:a 128k -fflags +bitexact -map_metadata -1 lc44s.m4a
$FF -i /tmp/aac68k-src.wav -c:a aac -aac_pns 0 -b:a 128k -movflags +faststart -fflags +bitexact -map_metadata -1 lc44fast.m4a
$FF -i /tmp/aac68k-src.wav -ar 48000 -c:a aac -aac_pns 0 -b:a 160k -f adts lc48s.aac
$FF -i /tmp/aac68k-src.wav -c:a aac -b:a 128k -f adts lc44s.aac
$FF -i /tmp/aac68k-src.wav -ac 1 -ar 22050 -c:a aac -aac_pns 0 -b:a 64k -fflags +bitexact -map_metadata -1 lc22m.m4a
$FF -i /tmp/aac68k-src.wav -af "$PAN" -ar 48000 -c:a aac -aac_pns 0 -b:a 256k -fflags +bitexact -map_metadata -1 mc51.m4a
rm -f /tmp/aac68k-src.wav
