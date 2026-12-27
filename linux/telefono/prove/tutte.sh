#!/bin/bash
# Tutte le prove, senza proiettore. Servono gcc, libdrm, node, ffmpeg (meglio con le librerie di sviluppo), python3 con numpy; con qemu e playwright se ne fanno di piu'. Uso: tutte.sh [seme]
cd "$(dirname "$0")/.."; T=$(mktemp -d); trap 'kill $SP 2>/dev/null; rm -rf "$T"' EXIT; s=${1:-1}; male=0; mkdir "$T/pc" "$T/arm"
mod(){ d=$1; shift; "$@" -Wall -Iproiettore -DTEL_RUN="\"$d/run\"" -DTEL_DATI="\"$d/dati\"" -o "$d/moduli" prove/moduli.c -lm; }
mod "$T/pc" gcc -O2 -fsanitize=address,undefined && "$T/pc/moduli" "$T/pc" || male=1
if command -v aarch64-linux-gnu-gcc >/dev/null && command -v qemu-aarch64 >/dev/null; then mod "$T/arm" aarch64-linux-gnu-gcc -O3 -mcpu=cortex-a35 -static && qemu-aarch64 "$T/arm/moduli" "$T/arm" || male=1; else echo "SALTATA: processore ARM (manca qemu)"; fi
prove/hdmi_finto.sh "$T/hdmi" & p1=$!; node prove/calcolo.js 12 & p2=$!; node prove/raccolta.js 6 & p5=$!; python3 -I prove/riprese.py "$T/pc" $s & p6=$!; python3 -I prove/riprese.py "$T/pc" $((s+1)) piedi & p7=$!
(for k in 0 1 2; do python3 -I prove/genera.py "$T/pc" 3 $((s+k)) || exit 1; done) & p3=$!; python3 -I prove/genera_audio.py "$T/pc" & p4=$!
for p in $p1 $p2 $p3 $p4 $p5 $p6 $p7; do wait $p || male=1; done
node prove/immagini.js "$T/pc" || male=1
mkdir "$T/fmt"; node prove/formati.js "$T/fmt" || male=1
if pkg-config --exists libavformat; then python3 -I prove/film.py "$T/film" || male=1; else echo "SALTATA: film dal telefono (mancano le librerie di sviluppo di FFmpeg)"; fi
python3 -I prove/gira.py "$T/gira" || male=1
export NODE_PATH=${NODE_PATH:-$(npm root -g 2>/dev/null)}; ip=$(hostname -I 2>/dev/null | awk '{print $1}')
if [ -n "$ip" ] && node -e 'require("playwright")' 2>/dev/null; then [ -f "$T/pc/scene1.json" ] || mv "$T/pc/scene$s.json" "$T/pc/scene1.json"; rm -rf "$T/pc/run" "$T/pc/dati"; CARTELLA="$T/pc" LETTORE="$T/film/lettore -tempo" python3 prove/server.py 8097 --rete >/dev/null & SP=$!; sleep 2; node prove/pagina.js "$T/pc" "http://$ip:8097" || male=1; prove/diretta.sh "$T/pc" $s $((s+1)) || male=1; [ ! -x "$T/film/lettore" ] || node prove/film-pagina.js "$T/film" "$T/fmt" "http://$ip:8097" "$T/pc" || male=1; else echo "SALTATA: pagina nel browser (manca playwright)"; fi
[ $male = 0 ] && echo "TUTTO OK" || echo "QUALCOSA NON VA"; exit $male
