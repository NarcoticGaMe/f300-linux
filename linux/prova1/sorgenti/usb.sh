#!/bin/busybox sh
# Solo variante B: il proiettore si presenta come porta seriale USB con una shell
export PATH=/bin
mount -t configfs c /sys/kernel/config 2>/dev/null
G=/sys/kernel/config/usb_gadget/g; mkdir -p $G || { echo "gadget assente" > /run/usb; exit; }
cd $G; echo 0x1d6b > idVendor; echo 0x0104 > idProduct
mkdir -p strings/0x409 configs/c.1/strings/0x409 functions/acm.0
echo "proiettore-linux" > strings/0x409/product; echo "prova" > strings/0x409/manufacturer
echo shell > configs/c.1/strings/0x409/configuration
ln -s functions/acm.0 configs/c.1/
U=$(ls /sys/class/udc | head -1); [ -z "$U" ] && { echo "nessun controller" > /run/usb; exit; }
echo $U > UDC || { echo "controller occupato" > /run/usb; exit; }
( while :; do echo "seriale, $(cat /sys/class/udc/$U/state)" > /run/usb; sleep 2; done ) &
while :; do setsid sh -c 'exec sh -i </dev/ttyGS0 >/dev/ttyGS0 2>&1'; sleep 1; done
