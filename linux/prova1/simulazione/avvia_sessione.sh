#!/bin/bash
# Prova dell'immagine su kernel Alpine con scheda video finta 1024x600, piedini e sensori finti, guardiano finto
# che riavvia dopo 5 s senza cibo. Uso: avvia_immagine.sh NOME 'comandi sh dati a t=28 s' [lampmax]
set -e; cd "$(dirname "$0")"; C=../costruzione; X=../../scaricati/alpine-virt/x; M=$(echo $X/lib/modules/*); O=immagine-$1
rm -rf v-$1; cp -a $C/${RD:-r-C} v-$1; cp $C/guardia-SIM v-$1/bin/guardia; rm v-$1/usb.sh; [ -z "$EXTRA" ] || { mkdir -p v-$1/opt; cp $EXTRA v-$1/opt/; }; mkdir v-$1/m; i=0
for m in $(command grep -E '(tiny/bochs).ko.gz:' $M/modules.dep | tr -d : | tr ' ' '\n' | tac); do zcat $M/$m > v-$1/m/$(printf %02d $i).ko; i=$((i+1)); done
cat > v-$1/finto.sh <<F
for m in /m/*.ko; do insmod \$m; done
F=/finto; mkdir -p \$F/dev \$F/run \$F/sys/class/gpio/gpio4 \$F/sys/class/gpio/gpio17 \$F/sys/class/thermal/thermal_zone0
echo 0 > \$F/sys/class/gpio/gpio4/value; echo 1 > \$F/sys/class/gpio/gpio17/value; echo 34000 > \$F/sys/class/thermal/thermal_zone0/temp
for f in gpio4/direction gpio17/direction export; do : > \$F/sys/class/gpio/\$f; done
ln -s /dev/kmsg \$F/dev/kmsg; mkfifo \$F/dev/watchdog
( exec 9<>\$F/dev/watchdog; while read -t 5 -n 1 x <&9; do :; done; echo "SIM: GUARDIANO SCATTATO lampada=\$(cat \$F/sys/class/gpio/gpio4/value)" > /dev/kmsg; sleep 1; echo b > /proc/sysrq-trigger ) &
( p=; while :; do l=\$(cat \$F/sys/class/gpio/gpio4/value); [ "\$l" != "\$p" ] && echo "SIM: lampada=\$l" > /dev/kmsg; p=\$l; sleep 0.2; done ) &
( sleep 28; $2 ) &
F
chmod 755 v-$1/finto.sh; (cd v-$1; find . | cpio -o -H newc -R 0:0 --quiet) | gzip -1 > rd-$1.gz
timeout 200 ../../scaricati/qemu/root/usr/bin/qemu-system-aarch64 -L /usr/share/qemu -nic none -M virt,gic-version=2 -cpu cortex-a53 -smp 4 -m 1024 -display none -serial file:$O.txt -device bochs-display,edid=on,xres=1024,yres=600 -kernel $X/boot/vmlinuz-virt -initrd rd-$1.gz -append "console=ttyAMA0 loglevel=8 rdinit=/init radice=/finto durata=100 raff=6 lampmax=${3:-15} volte=${VOLTE:-1} nr_cpus=3 panic=0" -no-reboot -monitor unix:mon-$1,server,nowait & P=$!
set +e; sleep ${FOTO:-36}; python3 - "$1" <<'P'
import socket,time,sys
s=socket.socket(socket.AF_UNIX);s.connect('mon-'+sys.argv[1]);time.sleep(.5);s.recv(9999);s.send(f'screendump {"immagine-"+sys.argv[1]}.png -f png\n'.encode());time.sleep(2)
P
wait $P; echo "== $1: uscita $? (0 = riavvio)"; command grep -aE "GUARDIA|PROVA1|SIM:|riserva" $O.txt | command grep -v "gradi 34" ; rm -rf v-$1 rd-$1.gz mon-$1
