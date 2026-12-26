#!/bin/bash
# Prova hdmi.c sul PC con hardware finto. Uso: prova_hdmi.sh SCENA SECONDI [opzioni]
cd "$(dirname "$0")"; F=${TMPDIR:-/tmp}/finti-hdmi2; mkdir -p $F/v4l; while read d n; do mkdir -p $F/v4l/$d; echo "$n" > $F/v4l/$d/name; done <<Z
v4l-subdev0 rkisp1-isp-subdev
v4l-subdev1 rockchip-mipi-dphy-rx
v4l-subdev2 m00_b_rk628-csi 1-0050
video0 rkisp1_mainpath
video1 rkisp1_selfpath
Z
[ hdmi.c -nt $F/hdmi -o finto_hdmi.c -nt $F/f.so ] && { gcc -O1 -w -o $F/hdmi hdmi.c $(pkg-config --cflags --libs libdrm) -lpthread -lm && gcc -O1 -w -D_GNU_SOURCE -shared -fPIC -o $F/f.so finto_hdmi.c $(pkg-config --cflags libdrm) -ldl || exit 1; }
s=$1; t=$2; shift 2; echo "== $s"; SCENA=$s FINTI=$F LD_PRELOAD=$F/f.so timeout $((t+15)) $F/hdmi -t $t "$@" 2>&1; echo "uscita $?"
