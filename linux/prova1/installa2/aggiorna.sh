#!/bin/bash
# aggiorna.sh controlla|scrivi|ripristina : aggiorna via SSH la SOLA partizione `recovery` del proiettore. Gira da RAM: il Linux in funzione non usa quella partizione.
# scrivi e ripristina vogliono un ok del proprietario che nomini recovery. Dopo la scrittura rilegge tutto dalla memoria; se non torna, rimette la versione di prima.
cd "$(dirname "$0")/aggiornamento" || exit 1; H=${HOST_PROVA:-proiettore}; C=$1; S(){ if [ -n "$FINTO" ]; then sh -c "$*"; else ssh -o BatchMode=yes -o ConnectTimeout=10 -o ConnectionAttempts=5 $H "$@"; fi; }
j(){ python3 -c "import json;print(json.load(open('piano.json'))['pezzi'][0]['$1'])"; }; SET=$(j settori); INI=$(j settore); NU=$(j nuovo); VE=$(j vecchio); [ $INI = 152651 ] && [ $SET -le 196608 ] && [ $((SET%8)) = 0 ] || { echo "STOP: piano sbagliato"; exit 1; }
for f in nuovo vecchio; do [ "$(sha256sum < recovery-$f.bin | cut -d' ' -f1)" = "$(j $f)" ] || { echo "STOP: file $f rovinato"; exit 1; }; done
# sul proiettore: trova la partizione per nome e controlla inizio e grandezza
TR='P=; for u in '${FINTO:-}'/sys/class/block/mmcblk*p*/uevent; do grep -qx PARTNAME=recovery $u && P=$(sed -n s/^DEVNAME=//p $u); done; D='${FINTO:-}'/sys/class/block/$P; [ -n "$P" ] && [ "$(cat $D/start)" = '$INI' ] && [ "$(cat $D/size)" = 196608 ] || { echo "STOP: partizione recovery non trovata o diversa"; exit 1; }; B='${FINTO:-}'/dev/$P; grep -q "^$B " /proc/mounts && { echo "STOP: montata"; exit 1; };'
imp(){ S "$TR"' sync; echo 3 > /proc/sys/vm/drop_caches 2>/dev/null; dd if=$B bs=4096 count='$((SET/8))' 2>/dev/null | sha256sum | cut -d" " -f1' </dev/null; }
A=$(imp); case $A in $NU) ST=nuova;; $VE) ST=installata;; *) ST="DIVERSA ($A)";; esac; echo "recovery settore $INI, $SET settori: versione $ST"
case $C in controlla) exit;; scrivi) F=nuovo; [ "$ST" = installata ] || { echo "STOP: non parto dalla versione installata"; exit 1; };; ripristina) F=vecchio;; *) sed -n 2,3p "$0"; exit 1;; esac
[ "$2" = --si ] || { echo "scriverei recovery-$F.bin. Per farlo: --si"; exit; }
metti(){ # il file arriva prima intero in RAM e viene controllato; solo dopo si scrive
 S 'rm -f '${FINTO:-}'/tmp/r.bin; cat > '${FINTO:-}'/tmp/r.bin' < recovery-$1.bin && S "$TR"' R='${FINTO:-}'/tmp/r.bin; read s x < '${FINTO:-}'/run/guardia; [ "$s" = spenta ] || { echo "STOP: lampada $s"; exit 1; }; [ "$(sha256sum < $R | cut -d" " -f1)" = '$(j $1)' ] || { echo "STOP: trasferimento rovinato"; exit 1; }; dd if=$R of=$B bs=4096 conv=notrunc,fsync 2>&1 | tail -n 1; sync; rm -f $R' </dev/null; }
metti $F || { echo "non scritto o scrittura interrotta: ricontrollo"; }
A=$(imp); [ "$A" = "$(j $F)" ] && { echo "SCRITTO e riletto uguale: recovery-$F"; exit 0; }
[ "$A" = "$VE" ] && { echo "STOP: nulla e' cambiato"; exit 1; }
echo "riletto diverso ($A): rimetto la versione di prima. NON spegnere"; metti vecchio; A=$(imp); [ "$A" = "$VE" ] && echo "versione di prima rimessa e riletta" || echo "ATTENZIONE: NON spegnere il proiettore e riferire"; exit 1
