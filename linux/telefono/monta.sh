#!/bin/bash
# monta.sh CARTELLA: mette pagina, ponte e chiavetta in un sistema gia' preparato (r-n), prima di impacchettarlo con ota/costruisci.sh.
# Non tocca il soccorso, il firewall ne' la guardia della lampada. Se `servizi` e' diverso dal previsto si ferma e non cambia niente.
set -e; Q=$(cd "$(dirname "$0")" && pwd); [ -x "$1/init" ] && [ -f "$1/bin/servizi" ] || { echo "Uso: monta.sh CARTELLA (con init e bin/servizi)"; exit 1; }; R=$(cd "$1" && pwd)
[ -e $R/soccorso ] && { echo "STOP: questo e' il sistema di soccorso"; exit 1; }
T=$(mktemp -d); trap 'rm -rf $T' EXIT
python3 -I - $R/bin/servizi $T/servizi <<'P'
import sys
s = open(sys.argv[1]).read()
if 'ponte' in s: sys.exit("STOP: gia' montato")
def dopo(a, b):
    global s
    if s.count(a) != 1: sys.exit(f"STOP: servizi diverso dal previsto, manca: {a}")
    s = s.replace(a, a + b)
dopo('[ -s /dati/trapezio ] && cp /dati/trapezio /run/trapezio', '\nfor x in colore suono; do [ -s /dati/$x ] && cp /dati/$x /run/$x; done')
dopo('d "SSH avviato, impronta $(cat /run/impronta)"', '''
# 3b. film dal telefono e dalla chiavetta. Nessuna porta nuova: ponte riceve le connessioni dal servizio web
[ -z "$SOC" ] && { while :; do nice -n 5 ponte -- /bin/avvia-film 2>>/run/ponte.log; [ "$(wc -c < /run/ponte.log)" -gt 200000 ] && : > /run/ponte.log; sleep 2; done & chiavetta & }''')
open(sys.argv[2], 'w').write(s)
P
sh -n $T/servizi; ${GCC_MUSL:-aarch64-buildroot-linux-musl-gcc} -O2 -mcpu=cortex-a35 -static -s -Wall -o $T/ponte $Q/proiettore/ponte.c; python3 $Q/pagina/costruisci.py $T/p.html $T/p.h >/dev/null; gzip -9nc $T/p.html > $T/telefono.html.gz
mkdir -p $R/opt; install -m 755 $T/ponte $Q/proiettore/chiavetta $Q/proiettore/avvia-film $R/bin/; install -m 644 $T/telefono.html.gz $R/opt/; cat $T/servizi > $R/bin/servizi
echo "montato in $R: ponte $(stat -c %s $T/ponte) byte, pagina $(stat -c %s $T/telefono.html.gz)"
[ -x $R/opt/lettore ] || echo "Manca ancora il lettore in opt/lettore"
