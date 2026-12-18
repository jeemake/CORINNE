#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "$0")"
if [[ $# != 3 || "$3" != *.mp4 ]]; then
    echo 'Usage: ./render.sh ASSET_DIR SECONDS OUTPUT.mp4 (paths relative to engine)' >&2
    exit 2
fi
./film "$1" "$2" | ffmpeg -nostdin -hide_banner -loglevel warning -n \
    -f rawvideo -pix_fmt rgb24 -video_size 1920x1080 -framerate 30 -i pipe:0 \
    -vf 'scale=out_color_matrix=bt709:out_range=tv,format=yuv420p,setsar=1,setparams=colorspace=bt709:color_primaries=bt709:color_trc=bt709' \
    -an -c:v libx264 -profile:v high -level:v 4.1 -crf 16 -preset veryfast \
    -g 60 -maxrate 18M -bufsize 30M -movflags +faststart \
    -colorspace bt709 -color_primaries bt709 -color_trc bt709 "$3"
