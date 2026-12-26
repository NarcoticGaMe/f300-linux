#!/bin/bash
# Kernel ORIGINALE del proiettore + ramdisk della prova, in una macchina ARM finta (niente hardware Rockchip)
cd "$(dirname "$0")"; Q=../../scaricati/qemu/root/usr/bin/qemu-system-aarch64
rm -f mon ram.bin
timeout 60 $Q -L /usr/share/qemu -nic none -M virt,gic-version=2 -cpu cortex-a53 -smp 4 -m 1024 -display none -serial none -kernel ~/f300-linux/analisi/boot/kernel -initrd ../costruzione/ramdisk-${1:-A}.gz -append "nr_cpus=3 volte=4 rdinit=/init loglevel=7 panic=5 kpti=0 raff=5 durata=${2:-20}" -no-reboot -monitor unix:mon,server,nowait &
P=$!; T0=$SECONDS; sleep 14
python3 - <<'P'
import socket,time,os
s=socket.socket(socket.AF_UNIX);s.connect('mon');time.sleep(.5);s.recv(9999)
s.send(b'pmemsave 0x40000000 0x4000000 "ram.bin"\n');time.sleep(4);s.close()
P
wait $P; echo "qemu: uscita $? dopo $((SECONDS-T0)) s (riavvio chiesto da init = 0; 124 = tempo scaduto)"
strings -n 8 ram.bin | command grep -E "PROVA1|GUARDIA: |Linux version 4|Kernel panic|Unpacking|Freeing unused|Unable to handle" | sort -u | head -24; rm -f ram.bin mon
