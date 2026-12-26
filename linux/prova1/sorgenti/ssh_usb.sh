#!/bin/bash
# ssh_usb.sh 'comandi': SSH verso la versione installata, dal cavo USB del Beepberry (chiave del proiettore di questa sessione in /tmp/kh-usb)
H=$(dirname "$(readlink -f "$0")")/pi.sh; exec timeout 50 ssh -F none -i ~/f300-linux/chiave-ssh/proiettore -o IdentitiesOnly=yes -o BatchMode=yes -o ConnectTimeout=8 -o UserKnownHostsFile=/tmp/kh-usb -o StrictHostKeyChecking=accept-new -o "ProxyCommand=$H sudo -n ip addr replace 10.55.0.1/30 dev usb0 \; exec timeout 3600 nc 10.55.0.2 22" root@10.55.0.2 "$@"
