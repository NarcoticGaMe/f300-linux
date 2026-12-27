#!/bin/bash
# Costruisce la BASE (una volta, va messa col cavo o con aggiorna.sh) e il primo PACCO. Solo file locali, sul PC.
#   costruisci.sh [CARTELLA_VERSIONE]    predefinita: ../installa2. Prima serve il suo costruisci.sh, che lascia r-n, r-s, inst.dtb, kernel.lzma
#   costruisci.sh --solo-pacco [CARTELLA_VERSIONE]   per gli aggiornamenti successivi: la base non si tocca
set -e; cd "$(dirname "$0")"; O=$PWD; SOLO=; [ "$1" = --solo-pacco ] && { SOLO=1; shift; }; V=$(cd "${1:-../installa2}" && pwd); LAV=$V/costruzione/lav; T=$O/terzi/monocypher; D=$O/costruzione; mkdir -p $D
[ -e $LAV/r-n/init ] && [ -e $LAV/r-s/init ] || { echo "STOP: manca $LAV/r-n o r-s: prima $V/costruisci.sh"; exit 1; }
. $O/../../ambiente.sh; GM=${GCC_MUSL:-aarch64-buildroot-linux-musl-gcc}; MKI=${MKIMAGE:-$O/../../scaricati/uboot/tools/mkimage}; PATH=$PATH:$O/../../scaricati/tc-musl/bin:$O/../../scaricati/uboot/scripts/dtc
[ -s ${F300_CHIAVE:-$HOME/.config/f300/aggiornamenti.pem} ] || python3 firma.py chiave; python3 firma.py testa
$GM -Os -static -s -Wall -Wno-misleading-indentation -Wno-parentheses -I$T -o $D/ota sorgenti/ota.c $T/monocypher.c $T/monocypher-ed25519.c
# --- pacco: il sistema normale, con la conferma automatica
rm -rf $D/r-n; cp -a $LAV/r-n $D/r-n; cp $D/ota sorgenti/salute $D/r-n/bin/; chmod 755 $D/r-n/bin/{ota,salute}
grep -q 'salute' $D/r-n/bin/servizi || python3 - $D/r-n/bin/servizi <<'P'
import sys
p=sys.argv[1];s=open(p).read();a='# 4. Wi-Fi';assert s.count(a)==1,'servizi diverso dal previsto'
open(p,'w').write(s.replace(a,'[ -z "$PROVA" ] && [ -s /posto ] && { salute & }   # aggiornamenti: conferma dopo due minuti buoni\n'+a))
P
N="${NOME:-$(date +%Y%m%d-%H%M)}"; python3 firma.py pacco $D/r-n "$N" $D/$N.f300; ln -sf $N.f300 $D/ultimo.f300; [ -n "$SOLO" ] && exit
# --- base: il soccorso di sempre, piu' init-base e ota. Un solo sistema, due alberi che cambiano solo in una parola
rm -rf $D/r-b; cp -a $LAV/r-s $D/r-b; mv $D/r-b/init $D/r-b/init-soccorso; rm -f $D/r-b/soccorso; cp sorgenti/init-base $D/r-b/init; cp $D/ota $D/r-b/bin/; chmod 755 $D/r-b/{init,init-soccorso,bin/ota}
find $D/r-b -exec touch -hd @1766620800 {} +; (cd $D/r-b; find . | sort | cpio -o -H newc -R 0:0 --quiet) | gzip -9n > $D/base.gz
cp $LAV/kernel.lzma $D/; for x in n s; do cp $LAV/inst.dtb $D/$x.dtb; done; fdtput -t s $D/s.dtb /chosen bootargs "$(fdtget -t s $D/s.dtb /chosen bootargs) soccorso=1"
h='hash-1 { algo = "sha256"; };'; cd $D
{ echo "/dts-v1/; / { description = \"Base F300\"; #address-cells = <1>; images { kernel { data = /incbin/(\"kernel.lzma\"); type = \"kernel\"; arch = \"arm64\"; os = \"linux\"; compression = \"lzma\"; load = <0x280000>; entry = <0x280000>; $h };"
  for x in n s; do echo "fdt$x { data = /incbin/(\"$x.dtb\"); type = \"flat_dt\"; arch = \"arm64\"; compression = \"none\"; $h };"; done
  echo "rd { data = /incbin/(\"base.gz\"); type = \"ramdisk\"; arch = \"arm64\"; os = \"linux\"; compression = \"none\"; $h }; }; configurations { default = \"n\";"
  for x in n s; do echo "$x { kernel = \"kernel\"; fdt = \"fdt$x\"; ramdisk = \"rd\"; };"; done; echo "}; };"; } > base.its
$MKI -f base.its base.itb >/dev/null; cd $O; python3 impacchetta.py $V $D/$N.f300
