#!/bin/bash
# U-Boot (stessa versione) che copia e avvia un linux.itb gia' in RAM, come nel piano vero.
# Cambia solo l'indirizzo base della RAM (macchina finta: 0x40000000).
cd "$(dirname "$0")"; C=../costruzione; . ../../ambiente.sh
fdtput -t s $C/f300-SIM.dtb /chosen bootargs "rdinit=/init loglevel=7 panic=5 kpti=0" # kpti=0 come sul vero
fdtput -t s $C/f300-SIM.dtb /pl061@9030000 status disabled # periferica finta del simulatore, assente sul proiettore
fdtput -t s $C/f300-SIM.dtb /pl031@9010000 status disabled # periferica finta del simulatore, assente sul proiettore
fdtput -t s $C/f300-SIM.dtb /pl011@9000000 status disabled # periferica finta del simulatore, assente sul proiettore
sed "s/@V@/SIM/g;s/<0x280000>/<0x40280000>/g" ../sorgenti/linux.its > $C/linux-SIM.its
(cd $C; PATH=$PATH:../../scaricati/uboot/scripts/dtc ../../scaricati/uboot/tools/mkimage -f linux-SIM.its linux-SIM.itb >/dev/null)
rm -f mon ram.bin
timeout 110 ../../scaricati/qemu/root/usr/bin/qemu-system-aarch64 -L /usr/share/qemu -nic none -M virt,gic-version=2 -cpu cortex-a53 -smp 4 -m 1024 -display none -serial file:uboot.txt -bios $C/ub-qemu/u-boot.bin -device loader,file=$C/linux-SIM.itb,addr=0x44000000,force-raw=on -no-reboot -monitor unix:mon,server,nowait &
P=$!; sleep ${1:-60}
python3 - <<'P'
import socket,time
s=socket.socket(socket.AF_UNIX);s.connect('mon');time.sleep(.5);s.recv(9999);s.send(b'pmemsave 0x40000000 0x4000000 "ram.bin"\n');time.sleep(4)
P
python3 leggi_log.py ram.bin 0x40280000 | command grep -E "PROVA1|Linux version|Kernel panic"
