#!/bin/bash
# Guardiano finto (/dev/null): prova solo il percorso del programma, NON il riavvio hardware
# Stesso ramdisk, kernel Alpine con scheda video finta 1024x600: serve a vedere cosa disegna 'schermo'
cd "$(dirname "$0")"; C=../costruzione; X=../../scaricati/alpine-virt/x; M=$(echo $X/lib/modules/*); D=1766620800
rm -rf v mon; cp -a $C/r-SIM v; mkdir v/m; mv v/init v/init.vero; i=0
MODS="$(command grep -E '(tiny/bochs).ko.gz:' $M/modules.dep | tr -d : | tr ' ' '\n' | tac)"
for m in $MODS; do zcat $M/$m > v/m/$(printf %02d $i).ko; i=$((i+1)); done
printf '#!/bin/busybox sh\nfor m in /m/*.ko; do /bin/busybox insmod $m; done\n/bin/busybox mount -t devtmpfs dev /dev; /bin/busybox ln -s null /dev/watchdog\nexec /init.vero\n' > v/init; chmod 755 v/init
(cd v; find . | cpio -o -H newc -R 0:0 --quiet) | gzip -1 > rd.gz
timeout 110 ../../scaricati/qemu/root/usr/bin/qemu-system-aarch64 -L /usr/share/qemu -nic none -M virt,gic-version=2 -cpu cortex-a53 -smp 4 -m 1024 -display none -serial file:console.txt -device bochs-display,edid=on,xres=1024,yres=600 -kernel $X/boot/vmlinuz-virt -initrd rd.gz -append "console=ttyAMA0 rdinit=/init durata=25" -no-reboot -monitor unix:mon,server,nowait &
P=$!; sleep ${1:-18}
python3 - <<'P'
import socket,time
s=socket.socket(socket.AF_UNIX);s.connect('mon');time.sleep(.5);s.recv(9999);s.send(b'screendump schermo.png -f png\n');time.sleep(2);print(s.recv(999)[-90:])
P
wait $P; echo "uscita $?"; command grep -E "PROVA1|insmod|reboot" console.txt | tail; rm -rf v rd.gz mon
