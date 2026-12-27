#!/bin/bash
# hdmi.c con gli agganci, su hardware finto: griglia, trapezio a 8 angoli, colore e suono cambiati mentre gira. Uso: hdmi_finto.sh [cartella]
set -e; cd "$(dirname "$0")/.."; T=${1:-$(mktemp -d)}; S=../prova1/installa2/sorgenti; mkdir -p "$T/src" "$T/run" "$T/v4l"
python3 -I proiettore/integra.py $S "$T/src"; cp $S/trap_neon.h "$T/src/"
gcc -O1 -Wall -Wno-misleading-indentation -Wno-parentheses -Wno-format-truncation -DRUN="\"$T/run\"" -I"$T/src" -Iproiettore -o "$T/hdmi" "$T/src/hdmi.c" $(pkg-config --cflags --libs libdrm) -lpthread -lm
gcc -O1 -w -D_GNU_SOURCE -shared -fPIC -o "$T/f.so" $S/finto_hdmi.c $(pkg-config --cflags libdrm) -ldl
while read d n; do mkdir -p "$T/v4l/$d"; echo "$n" > "$T/v4l/$d/name"; done <<Z
v4l-subdev0 rkisp1-isp-subdev
v4l-subdev1 rockchip-mipi-dphy-rx
v4l-subdev2 m00_b_rk628-csi 1-0050
video0 rkisp1_mainpath
video1 rkisp1_selfpath
Z
( sleep 3.5; echo griglia > "$T/run/schermata"; sleep 1.5; rm "$T/run/schermata"; echo "100 90 80 100 100 0" > "$T/run/colore"; sleep 1.5; echo "60 40 960 20 980 560 40 580" > "$T/run/trapezio"; echo "A 150;P 2800 3 0.8" > "$T/run/suono"; sleep 1.5; rm "$T/run/colore"; : > "$T/run/hdmi.rumore"; sleep 1; echo "P 5 5" > "$T/run/suono"; rm "$T/run/trapezio" ) &
SCENA=${SCENA:-normale} FINTI=$T LD_PRELOAD=$T/f.so timeout 25 "$T/hdmi" -t 11 -trapezio "$T/run/trapezio" > "$T/log" 2>&1 || true; wait
for a in "colore: luce 100 90 80" "trapezio: angoli 60,40 960,20 980,560 40,580" "colore: nessuna correzione" "suono: 2 filtri" "rumore di prova" "suono: filtri non validi" "trapezio tolto" "schermata fissa accesa" "schermata fissa spenta"; do grep -qF "$a" "$T/log" || { cat "$T/log"; echo "MANCA: $a"; exit 1; }; done
grep FINE "$T/log"; echo "OK hdmi finto"
