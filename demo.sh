#!/usr/bin/env bash
set -euo pipefail
target=${1:?pass a fresh output directory}
mkdir "$target"
cd "$target"
function lettering() {
    magick -background black -fill white -font DejaVu-Serif-Italic \
        -pointsize "$2" label:"  $3  " -trim +repage -bordercolor black \
        -border 3 -alpha off -strip -depth 8 "$1.pgm"
}
lettering title 104 "Herbier"
lettering line1 76 "La feuille se déplie."
lettering line2 76 "Le vent se lève."
lettering sign 59 "Atelier"
magick -size 288x44 xc:black -fill white -draw 'ellipse 145,23 137,6 -4,356' \
    -strip -depth 8 stroke.pgm
magick -size 188x53 xc:black -fill white -draw 'circle 94,26 94,12' -depth 8 rgb:logo.rgb
magick -size 1920x1080 gradient:'#ffedd1-#f8f3e0' -fill '#b6ceba' \
    -draw 'ellipse 480,520 266,380 0,360' -depth 8 rgb:leaf.rgb
magick -size 1920x1080 gradient:'#f9edda-#e2dfda' -fill '#d0b2a4' \
    -draw 'circle 1450,540 1450,210' -depth 8 rgb:wind.rgb
cat > story <<'EOF'
leaf.rgb 1340 1340 24394B 9D3437 FBE3C1 0.2 sign.pgm line1.pgm
wind.rgb 530 530 223631 A3363C A6D2CB 0.4 - line2.pgm
EOF
