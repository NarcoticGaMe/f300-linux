#!/bin/bash
# Prova di /bin/autonomo dentro l'immagine S: init, guardia e autonomo VERI; finti solo piedini, guardiano, tasto, ricevitore e stato USB.
# Uso: avvia_autonomo.sh NOME 'comandi sh dati a immagine pronta'   Funzioni pronte: tasto, lungo, video si|no|muori, usb STATO, dormi N, nota TESTO
set -e; cd "$(dirname "$0")"; C=../costruzione; X=../../scaricati/alpine-virt/x; M=$(echo $X/lib/modules/*); O=autonomo-$1
rm -rf v-$1; cp -a $C/r-S v-$1; cp $C/guardia-SIM v-$1/bin/guardia; rm v-$1/usb.sh; mkdir v-$1/m; i=0
for m in $(command grep -E '(tiny/bochs).ko.gz:' $M/modules.dep | tr -d : | tr ' ' '\n' | tac); do zcat $M/$m > v-$1/m/$(printf %02d $i).ko; i=$((i+1)); done
printf '#!/bin/sh\necho "ascolto"; exec tail -n 0 -f /run/tasti.sim\n' > v-$1/bin/eventi
cat > v-$1/bin/hdmi-finto <<'F'
#!/bin/sh
echo "hdmi finto: $*"; echo si > /run/schermo.lampo; n=0
while :; do v=$(cat /run/video.sim); [ "$v" = muori ] && { echo no > /run/video.sim; echo "SIM: hdmi muore" > /dev/kmsg; exit 9; }
 [ "$v" = si ] && { n=$((n+60)); echo "vivo $n" > /run/h.t; } || echo "attesa $n" > /run/h.t; mv /run/h.t /run/hdmi.stato
 [ -f /run/toni ] && { echo "SIM: toni $(cat /run/toni)" > /dev/kmsg; rm /run/toni; }; sleep .5; done
F
cat > v-$1/finto.sh <<F
for m in /m/*.ko; do insmod \$m; done
F=/finto; mkdir -p \$F/dev \$F/run \$F/sys/class/gpio/gpio4 \$F/sys/class/gpio/gpio17 \$F/sys/class/thermal/thermal_zone0
echo 0 > \$F/sys/class/gpio/gpio4/value; echo 1 > \$F/sys/class/gpio/gpio17/value; echo 34000 > \$F/sys/class/thermal/thermal_zone0/temp
for f in gpio4/direction gpio17/direction export; do : > \$F/sys/class/gpio/\$f; done
ln -s /dev/kmsg \$F/dev/kmsg; mkfifo \$F/dev/watchdog; : > /run/tasti.sim; echo no > /run/video.sim; echo configured > /run/usb.sim
( exec 9<>\$F/dev/watchdog; while read -t 5 -n 1 x <&9; do :; done; echo "SIM: GUARDIANO SCATTATO lampada=\$(cat \$F/sys/class/gpio/gpio4/value)" > /dev/kmsg; sleep 1; echo b > /proc/sysrq-trigger ) &
( p=; while :; do l=\$(cat \$F/sys/class/gpio/gpio4/value); [ "\$l" != "\$p" ] && echo "SIM: lampada=\$l" > /dev/kmsg; p=\$l; sleep 0.2; done ) &
nota(){ echo "SIM: >>> \$*" > /dev/kmsg; }
ev(){ echo "rk29-keypad: tasto 116 \$1" >> /run/tasti.sim; }
tasto(){ nota "tasto breve"; ev premuto; sleep .3; ev lasciato; }
lungo(){ nota "tasto lungo"; ev premuto; sleep 4; ev lasciato; }
video(){ nota "video \$1"; echo \$1 > /run/video.sim; }
usb(){ nota "usb \$1"; echo \$1 > /run/usb.sim; }
dormi(){ sleep \$1; }
( until grep -q "ACCESO" /finto/run/schermo.log 2>/dev/null; do sleep 1; done; sleep 13; STATOUSB=/run/usb.sim HDMI=/bin/hdmi-finto setsid autonomo 15 </dev/null >/run/autonomo.err 2>&1 & sleep 1
  until [ -f /run/hdmi.stato ]; do sleep 1; done; sleep 2
  $2
  nota fine; cat /run/autonomo.err | sed 's/^/SIM: ERR /' > /dev/kmsg; echo x > /finto/run/fine ) &
F
chmod 755 v-$1/finto.sh v-$1/bin/*; (cd v-$1; find . | cpio -o -H newc -R 0:0 --quiet) | gzip -1 > rd-$1.gz; rm -rf v-$1
set +e; timeout ${TETTO:-100} ../../scaricati/qemu/root/usr/bin/qemu-system-aarch64 -L /usr/share/qemu -nic none -M virt,gic-version=2 -cpu cortex-a53 -smp 4 -m 512 -display none -serial file:$O.txt -device bochs-display,edid=on,xres=1024,yres=600 -kernel $X/boot/vmlinuz-virt -initrd rd-$1.gz -append "console=ttyAMA0 loglevel=8 rdinit=/init radice=/finto durata=900 raff=${RAFF:-10} lampmax=20 volte=6 nr_cpus=3 panic=0" -no-reboot
echo "== $1: uscita $? (0 = riavvio regolare)"; command grep -aE "GUARDIA|PROVA1|SIM:|AUTONOMO|riserva" $O.txt | command grep -vE "gradi 34|accesa, gradi|resta s"; rm -f rd-$1.gz
