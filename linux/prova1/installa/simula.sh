#!/bin/bash
# Installazione e ripristino su una COPIA dell'inizio della memoria (fino a `backup` compresa, 246 MB). L'originale si legge soltanto.
cd "$(dirname "$0")/solo-linux" && cp ../installa.py . || exit 1; O=~/f300-linux/backup-rk/f300-completo/emmc.img; W=$(mktemp -d); export FINTA=$W/i RK_FINTO="python3 $HOME/proiettore/pulita/finto_rk.py"
head -c $((480400*512)) $O > $W/i; A=$(sha256sum < $W/i); ok(){ [ "$1" = "$2" ] && echo "OK  $3" || { echo "NO  $3"; E=1; }; }; s(){ sha256sum < $W/i; }; I="python3 installa.py"
fuori(){ python3 - $W/i <<'P'
import sys,json,hashlib
d=bytearray(open(sys.argv[1],'rb').read())
for x in json.load(open('piano.json'))['pezzi']: d[x['settore']*512:(x['settore']+x['settori'])*512]=bytes(x['settori']*512)
print(hashlib.sha256(d).hexdigest())
P
}; F=$(fuori)
$I installa | tail -3; ok "$(s)" "$A" "senza --si non cambia nulla"
$I installa --parti misc --si 2>&1 | tail -1; ok "$(s)" "$A" "misc prima delle altre: rifiutata"
$I installa --parti recovery --si | tail -1; $I controlla; $I installa --parti backup --si | tail -1; $I installa --parti misc --si | tail -1; ok "$(fuori)" "$F" "installa: fuori dalle tre zone nessun byte cambiato"; $I controlla
$I ripristina --si | tail -1; ok "$(s)" "$A" "ripristina: identico all'originale, byte per byte"
head -c 5000000 recovery-nuovo.bin | dd of=$W/i bs=1M oflag=seek_bytes seek=$((152651*512)) conv=notrunc status=none; $I installa --si 2>&1 | tail -1; $I ripristina --si | tail -1; ok "$(s)" "$A" "ripristina dopo una scrittura interrotta"
head -c 19136512 recovery-nuovo.bin | dd of=$W/i bs=1M oflag=seek_bytes seek=$((152651*512)) conv=notrunc status=none; $I installa --si 2>&1 | tail -1; : > /dev/shm/scritture.log; $I installa --riprendi --parti recovery --si | tail -2; echo "pezzi scritti nella ripresa: $(wc -l < /dev/shm/scritture.log)"; $I controlla; $I installa --si | tail -1; ok "$(fuori)" "$F" "ripresa e poi le altre: fuori dalle tre zone nulla"; $I ripristina --si | tail -1; ok "$(s)" "$A" "ripristina dopo la ripresa"
printf 'xx' | dd of=$W/i bs=1 seek=$((32768*512)) conv=notrunc status=none; B=$(s); $I installa --si 2>&1 | tail -1; ok "$(s)" "$B" "misc inattesa: rifiuta e non scrive"
rm -f trovato-*; rm -r $W; exit ${E:-0}
