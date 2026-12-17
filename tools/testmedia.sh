#!/bin/sh
# build/testmedia: a made-up broadcast for the video tests, 2 s pieces of MPEG-TS: live0..19.ts (a moving test picture,
# a tone) and ad0..3.ts (plain red). Needs ffmpeg.
set -e
cd "$(dirname "$0")/.."; D=build/testmedia; rm -rf $D; mkdir -p $D
enc="-c:v libx264 -profile:v main -preset veryfast -g 60 -keyint_min 60 -sc_threshold 0 -b:v 500k -pix_fmt yuv420p -c:a aac -ar 48000 -ac 2 -b:a 96k -f segment -segment_time 2 -segment_format mpegts"
ffmpeg -v error -f lavfi -i "testsrc2=s=640x360:r=30" -f lavfi -i "sine=440:r=48000" -t 40 -vf "eq=brightness=-0.05,colorchannelmixer=rr=0.2:bb=1" -output_ts_offset 5000 $enc $D/live%d.ts
ffmpeg -v error -f lavfi -i "color=red:s=640x360:r=30" -f lavfi -i "sine=880:r=48000" -t 8 -output_ts_offset 10 $enc $D/ad%d.ts
ls $D | wc -l
