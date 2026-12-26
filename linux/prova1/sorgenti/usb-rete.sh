#!/bin/busybox sh
# USB verso il Pi: scheda di rete (10.55.0.2, solo questo cavo) + shell seriale. Comandi: porta 23, solo su questo indirizzo (mai sul Wi-Fi). File: porta 9000 -> /run/alp
export PATH=/bin
mount -t configfs c /sys/kernel/config 2>/dev/null
G=/sys/kernel/config/usb_gadget/g; mkdir -p $G || exit
cd $G; echo 0x1d6b > idVendor; echo 0x0104 > idProduct; mkdir -p strings/0x409 configs/c.1/strings/0x409 functions/rndis.r functions/acm.0
echo proiettore-linux > strings/0x409/product; echo prova > strings/0x409/manufacturer; echo rete > configs/c.1/strings/0x409/configuration
echo 02:55:00:00:00:01 > functions/rndis.r/host_addr; echo 02:55:00:00:00:02 > functions/rndis.r/dev_addr
ln -s functions/rndis.r configs/c.1/ || echo "rndis assente" > /run/usb
ln -s functions/acm.0 configs/c.1/
U=$(ls /sys/class/udc | head -1); echo $U > UDC || { echo "controller occupato" > /run/usb; exit; }
( while :; do echo "rete, $(cat /sys/class/udc/$U/state)" > /run/usb; sleep 2; done ) &
( while :; do setsid sh -c 'exec sh -i </dev/ttyGS0 >/dev/ttyGS0 2>&1'; sleep 1; done ) &
I=$(cat functions/rndis.r/ifname 2>/dev/null); case "$I" in ''|*%*) I=usb0;; esac
i=0; while [ $i -lt 20 ]; do ifconfig $I 10.55.0.2 netmask 255.255.255.252 up 2>/dev/null && break; I=$(ls /sys/class/net | grep -E 'usb|rndis' | head -1); sleep .5; i=$((i+1)); done
nc -ll -s 10.55.0.2 -p 23 -e /bin/sh &
mkdir -p /run/alp; mount -t tmpfs -o size=400m alp /run/alp
while :; do nc -l -s 10.55.0.2 -p 9000 | tar xz -C /run/alp && touch /run/alp/.arrivato; sleep 1; done
