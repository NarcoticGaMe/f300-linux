#!/bin/bash
# aggiorna.sh su una copia finta: nessun dispositivo
cd "$(dirname "$0")"; W=$(mktemp -d); export FINTO=$W; mkdir -p $W/{dev,tmp,run,sys/class/block/mmcblk2p7}; D=$W/sys/class/block/mmcblk2p7; printf 'DEVNAME=mmcblk2p7\nPARTNAME=recovery\n' > $D/uevent; echo 152651 > $D/start; echo 196608 > $D/size; echo "spenta 40 0" > $W/run/guardia
I=$W/dev/mmcblk2p7; cat ~/f300-linux/analisi/parti/recovery.img > $I; dd if=../installa/solo-linux/recovery-nuovo.bin of=$I conv=notrunc status=none; A=$(sha256sum < $I); n=$(stat -c %s aggiornamento/recovery-nuovo.bin); coda(){ tail -c +$((n+1)) $I | sha256sum; }; K=$(coda); ok(){ [ "$1" = "$2" ] && echo "OK  $3" || { echo "NO  $3"; E=1; }; }
bash aggiorna.sh controlla; bash aggiorna.sh scrivi; ok "$(sha256sum < $I)" "$A" "senza --si non cambia nulla"
echo "accesa 40 9" > $W/run/guardia; bash aggiorna.sh scrivi --si; ok "$(sha256sum < $I)" "$A" "lampada accesa: non scrive"; echo "spenta 40 0" > $W/run/guardia
echo 152650 > $D/start; bash aggiorna.sh scrivi --si; ok "$(sha256sum < $I)" "$A" "partizione al posto sbagliato: non scrive"; echo 152651 > $D/start
bash aggiorna.sh scrivi --si; ok "$(head -c $n $I | sha256sum)" "$(sha256sum < aggiornamento/recovery-nuovo.bin)" "scritta la nuova"; ok "$(coda)" "$K" "il resto della partizione non cambia"
bash aggiorna.sh scrivi --si; bash aggiorna.sh ripristina --si; ok "$(sha256sum < $I)" "$A" "ripristino identico"
head -c 9000000 aggiornamento/recovery-nuovo.bin | dd of=$I conv=notrunc status=none; bash aggiorna.sh scrivi --si; bash aggiorna.sh ripristina --si; ok "$(sha256sum < $I)" "$A" "ripristino dopo una scrittura a meta'"
rm -r $W; exit ${E:-0}
