#!/bin/busybox sh
# USB: solo una scheda di rete (10.55.0.2). Nessuna shell senza chiave: si entra con SSH.
export PATH=/bin; mount -t configfs c /sys/kernel/config 2>/dev/null
G=/sys/kernel/config/usb_gadget/g; mkdir -p $G || exit; cd $G; echo 0x1d6b > idVendor; echo 0x0104 > idProduct; mkdir -p strings/0x409 configs/c.1/strings/0x409 functions/rndis.r
echo proiettore-linux > strings/0x409/product; echo prova > strings/0x409/manufacturer; echo rete > configs/c.1/strings/0x409/configuration
echo 02:55:00:00:00:01 > functions/rndis.r/host_addr; echo 02:55:00:00:00:02 > functions/rndis.r/dev_addr; ln -s functions/rndis.r configs/c.1/
echo $(ls /sys/class/udc | head -n 1) > UDC || exit; I=$(cat functions/rndis.r/ifname 2>/dev/null); case "$I" in ''|*%*) I=usb0;; esac
i=0; while [ $i -lt 40 ]; do ifconfig $I 10.55.0.2 netmask 255.255.255.252 up 2>/dev/null && break; sleep .5; i=$((i+1)); done
