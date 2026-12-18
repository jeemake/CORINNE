#!/usr/bin/env bash
set -euo pipefail
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
bash demo.sh "$tmp/assets"
./film "$tmp/assets" 12 0 > "$tmp/start"
./film "$tmp/assets" 12 360 > "$tmp/end"
cmp "$tmp/start" "$tmp/end"
test "$(wc -c < "$tmp/start")" -eq 6220800
./film "$tmp/assets" 12 130 > "$tmp/middle"
if cmp -s "$tmp/middle" "$tmp/start"; then exit 1; fi
bash render.sh "$tmp/assets" 12 "$tmp/test.mp4"
probe=$(ffprobe -v error -show_entries stream=codec_name,width,height,pix_fmt,r_frame_rate,nb_frames \
    -of csv=p=0 "$tmp/test.mp4")
test "$probe" = 'h264,1920,1080,yuv420p,30/1,360'
ffmpeg -v error -xerror -i "$tmp/test.mp4" -f null -
if ./film "$tmp/assets" 11 0 >/dev/null; then exit 1; fi
truncate -s 99 "$tmp/assets/leaf.rgb"
if ./film "$tmp/assets" 12 0 >/dev/null; then exit 1; fi
echo "PASS  $probe | loop, motion, full decode and invalid input"
