#!/bin/sh
# ssh-avvia INDIRIZZO [CARTELLA_CHIAVI]: SSH solo su quell'indirizzo, solo con la chiave di Arch (/etc/ssh/authorized_keys). Nessuna password, nessun inoltro.
# La chiave del proiettore nasce qui al primo avvio; oggi sta in RAM (/run/ssh), dopo l'installazione in `backup`.
# ssh-avvia ferma
D=${2:-/run/ssh}; P=/run/ssh.pid
[ "$1" = ferma ] && { [ -e $P ] && kill $(cat $P); exit; }
case $1 in 0.0.0.0|'') echo "serve un indirizzo preciso"; exit 1;; esac
mkdir -p /dev/pts; grep -q " /dev/pts " /proc/mounts || mount -t devpts -o mode=600,ptmxmode=666 devpts /dev/pts; umask 077; mkdir -p $D; [ -s /etc/ssh/authorized_keys ] || { echo "manca la chiave di Arch"; exit 1; }
[ -s $D/ed25519 ] || dropbearkey -t ed25519 -f $D/ed25519 > /dev/null 2>&1 || { echo "chiave del proiettore non creata"; exit 1; }
dropbear -T 3 -I 900 -K 30 -r $D/ed25519 -D /etc/ssh -p $1:22 -P $P 2>/run/ssh.err && echo "SSH su $1, impronta: $(dropbearkey -y -f $D/ed25519 | sed -n 's/^Fingerprint: //p')"
