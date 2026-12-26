#!/bin/busybox sh
# prova NOME: prove isolate, ognuna con un tempo massimo. La lampada NON si tocca da qui.
export PATH=/bin; A=/run/alp
vivo(){ cat /run/guardia; }
case $1 in
suono) # due toni bassi da 0,6 s, col piedino dell'amplificatore (GPIO3_C4, ipotesi) nei due stati
  G=/sys/class/gpio/gpio116; [ -d $G ] || echo 116 > /sys/class/gpio/export
  for l in high low; do echo $l > $G/direction && echo "amplificatore $l"; sleep .3; timeout 5 suono 0 0 ${2:-700}; sleep 1; done;;
fuoco) # fuoco N: passi (max 60 per volta, 200 in tutto dal punto di partenza). Il driver si ferma da solo ai fine corsa (0 = toccato)
  M=/sys/class/motor/stepper_motor; N=${2:-0}; a=${N#-}; case $a in ''|*[!0-9]*) exit 2;; esac
  [ $a -gt 60 ] && { echo "massimo 60 passi"; exit 2; }
  T=$(cat /run/fuoco 2>/dev/null || echo 0); D=$((T+N)); [ ${D#-} -gt 200 ] && { echo "oltre 200 passi dalla partenza: no"; exit 2; }
  m=$(cat $M/motorMin) x=$(cat $M/motorMax); echo "fine corsa min=$m max=$x (0 = toccato) posizione $(cat $M/step)"
  case $m$x in 01|10|11|00) ;; *) echo "fine corsa illeggibili: non muovo"; exit 3;; esac
  [ $m = 0 ] && [ $x = 0 ] && { echo "tutti e due toccati: sensori non credibili, non muovo"; exit 3; }
  P=$(cat $M/step); echo $N > $M/trip; i=0; while [ $i -lt 20 ]; do sleep .1; i=$((i+1)); [ "$(cat $M/step)" = $((P+N)) ] && break; done
  F=$(cat $M/step); echo $((T+F-P)) > /run/fuoco; echo "mossi $((F-P)) passi su $N, dalla partenza $((T+F-P)), min=$(cat $M/motorMin) max=$(cat $M/motorMax)";;
tasti) timeout $((${2:-20}+3)) eventi ${2:-20};;
video) # video FILE SECONDI [opzioni]: anche a lampada spenta, conta i fotogrammi
  killall schermo 2>/dev/null; sleep .3; f=$2; s=${3:-10}; shift 3; vivo; timeout $((s+8)) $A/opt/cinema -t $s "$@" $A/opt/$f 2>&1 | tail -4; vivo;;
fermi) # immagine fissa di nuovo sul pannello
  /bin/schermo /run/testo prova > /run/schermo2.log 2>&1 & ;;
wifi) # solo ricerca della rete di prova; non si collega e non mostra le altre reti
  echo -n $A/lib/firmware > /sys/module/firmware_class/parameters/path
  lsmod | grep -q skw_sdio || insmod $A/opt/skw_sdio_lite.ko; sleep 4; lsmod | grep -q "^skw6316 " || insmod $A/opt/skw6316.ko; sleep 4
  W=$(ls /sys/class/net | grep wlan | head -1); echo "interfaccia: ${W:-nessuna}"; dmesg | grep -iE "skw|sdio" | tail -${2:-15}
  [ -z "$W" ] && exit 4; for d in dev proc sys; do mount --bind /$d $A/$d 2>/dev/null; done; ifconfig $W up; sleep 2
  timeout 20 chroot $A /usr/sbin/iw dev $W scan > /tmp/s 2>/tmp/e; echo "reti viste: $(grep -c '^BSS' /tmp/s)"; tail -2 /tmp/e; grep -B30 "SSID: RETE_DI_PROVA" /tmp/s | grep -E "freq|signal|SSID: RETE_DI_PROVA" | tail -3; rm -f /tmp/s;;
hdmi) # ingresso HDMI: sorgente collegata? che segnale manda?
  for d in dev proc sys; do mount --bind /$d $A/$d 2>/dev/null; done
  for s in /sys/class/video4linux/v4l-subdev*; do grep -q rk628 $s/name && S=/dev/${s##*/}; done; echo "ricevitore: ${S:-assente}"; [ -z "$S" ] && exit 4
  timeout 10 chroot $A /usr/bin/v4l2-ctl -d $S --query-dv-timings; for v in /sys/class/video4linux/video*; do echo "${v##*/} $(cat $v/name)"; done; dmesg | grep rk628 | tail -${2:-6};;
autonomo) # prova HDMI senza cavo: sopravvive allo stacco (sessione propria, nessun terminale)
  [ -x /opt/hdmi ] && [ -f /opt/hdmi.edid ] || { echo "manca hdmi"; exit 4; }
  setsid autonomo ${2:-100} < /dev/null > /run/autonomo.err 2>&1 &
  sleep 4; cat /run/autonomo.log /run/autonomo.err; tail -3 /run/hdmi.log;;
registri) cat /run/autonomo.log /run/autonomo.err; echo "--- hdmi"; tail -60 /run/hdmi.log; echo "--- gradi"; tail -40 /run/gradi.txt; echo "--- rk628"; dmesg | grep -iE "rk628|hdcp|rkisp|dwc2|GUARDIA: (LAMP|GUAS|lamp)" | tail -80; cat /dbg/ff300000.usb/params 2>/dev/null | grep power_down;;
stato) vivo; cat /sys/class/thermal/thermal_zone*/temp; free -m | head -2; dmesg | grep GUARDIA | tail -4;;
*) echo "suono | fuoco N | tasti S | video FILE S | fermi | wifi | hdmi | stato"; exit 1;; esac
