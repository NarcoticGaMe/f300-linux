#!/bin/bash
# simula_uso.sh: autonomo vero + guardia vera (tempi accorciati: filo 9 s, segnale perso 6 s) con piedini e HDMI finti, sul PC. Un caso per argomento, tutti insieme.
cd "$(dirname "$0")"; G=$(mktemp -d); gcc -DPC -DTETTO=1800 -DFILO=9000 -DLUNGA=4 -w -O1 -o $G/guardia sorgenti/guardia.c || exit 1
cat > $G/hdmi <<'E'
#!/bin/bash
echo $$ >> /run/hdmi.pids; n=300; while :; do [ -e /run/f.muori ] && { rm /run/f.muori; exit 1; }; if [ -e /run/f.perso ]; then echo "attesa $n -"; else n=$((n+20)); echo "vivo $n luce"; fi > /run/hs.t; mv /run/hs.t /run/hdmi.stato; [ -e /run/toni ] && { cat /run/toni >> /run/toni.log; rm -f /run/toni; }; sleep .3; done
E
cat > $G/eventi <<'E'
#!/bin/bash
while :; do [ -e /run/f.tasto ] && { rm /run/f.tasto; echo "tasto 116 premuto"; sleep .2; echo "tasto 116 lasciato"; }; sleep .1; done
E
chmod 755 $G/*; caso(){ # nome, comandi
unshare -Urmpf --mount-proc bash -c 'G=$1; export PATH=$G:$PATH; mount -t tmpfs t /run; R=/run/r; mkdir -p $R/{run,dev,sys/class/gpio/gpio4,sys/class/gpio/gpio17,sys/class/thermal/thermal_zone0}; echo -n 0 > $R/sys/class/gpio/gpio4/value; echo -n 1 > $R/sys/class/gpio/gpio17/value; echo 34000 > $R/sys/class/thermal/thermal_zone0/temp; for f in run/guardia dev/kmsg dev/watchdog sys/class/gpio/gpio4/direction sys/class/gpio/gpio17/direction sys/class/gpio/export; do : > $R/$f; done; echo "ACCESO" > $R/run/schermo.log
echo $R > /run/radice; guardia $R 1800 3 99999 65 1000 & sed "s#^export PATH=/bin;#export PATH=$G:$PATH;#" sorgenti/autonomo > /run/autonomo.sh; L=$R/sys/class/gpio/gpio4/value; HDMI=$G/hdmi EVENTI=$G/eventi PERSO=6 setsid bash /run/autonomo.sh $4 2>/dev/null & 
sleep 13; k(){ grep -hE "LAMPADA|RIFIUTATA|filo|GUASTO" $R/dev/kmsg | tr "\n" ";"; }; quando(){ s=$(date +%s%N); while [ "$(cut -c1 $L)" = $1 ]; do sleep .05; [ $(( ($(date +%s%N)-s)/1000000000 )) -ge 20 ] && break; done; echo -n " [$(( ($(date +%s%N)-s)/1000000 )) ms]"; }; l(){ echo -n " lampada=$(cut -c1 $L)"; }
echo "$2: $(eval "$3"; echo) | $(k) | toni $(tr "\n" " " < /run/toni.log)"' _ $G "$1" "$2" ${3:-10800}; }
caso "uso normale: 12 s accesa, poi tasto" ': > /run/f.tasto; quando 0; sleep 12; l; : > /run/f.tasto; quando 1; l' &
caso "segnale perso per 3 s: resta accesa" ': > /run/f.tasto; quando 0; sleep 4; : > /run/f.perso; sleep 3; rm /run/f.perso; sleep 5; l' &
caso "segnale perso: si spegne" ': > /run/f.tasto; quando 0; sleep 4; : > /run/f.perso; quando 1; l' &
caso "autonomo bloccato: filo perso" ': > /run/f.tasto; quando 0; sleep 4; kill -STOP $(cat /run/autonomo.d/pid); quando 1; l' &
caso "programma video morto" ': > /run/f.tasto; quando 0; sleep 4; : > /run/f.muori; quando 1; l; sleep 4; echo -n " programmi partiti $(wc -l < /run/hdmi.pids)"' &
caso "tasto senza immagine: negata" ': > /run/f.perso; sleep 7; : > /run/f.tasto; sleep 6; l' &
caso "riaccensione dopo la pausa" ': > /run/f.tasto; quando 0; sleep 2; : > /run/f.tasto; quando 1; sleep 7; : > /run/f.tasto; quando 0; sleep 2; l' &
caso "limite di tempo raggiunto (15 s)" ': > /run/f.tasto; quando 0; quando 1; l' 15 &
wait; rm -r $G
