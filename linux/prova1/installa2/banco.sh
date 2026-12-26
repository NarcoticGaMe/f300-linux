#!/bin/sh
# banco.sh (sul proiettore, in /tmp): velocita' del trapezio, vecchio e nuovo. Lampada spenta.
cd /tmp; read s x < /run/guardia; [ "$s" = spenta ] || { echo "lampada $s"; exit 1; }
C=/sys/devices/system/cpu/cpu0/cpufreq; echo "regolatore $(cat $C/scaling_governor) ora $(cat $C/scaling_cur_freq) massimo $(cat $C/scaling_max_freq) disponibili $(cat $C/scaling_available_frequencies)"
for a in "10 0" "0 15" "-12 9" "40 40"; do for p in tv tn; do echo "$p [$a] $(./$p "$a" "" 100 | tail -1)"; done; done; cat /run/guardia
