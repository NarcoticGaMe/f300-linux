#!/bin/bash
# Copia sul Pi i file indicati (da img/) e gli strumenti, poi verifica le somme
cd ~/f300-linux/linux/prova1; H=~/f300-linux/linux/prova1/sorgenti/pi.sh; D=backup-proiettore/linux-ram/giro5
for f in "$@"; do $H "cat > $D/$f" < img/$f; done; $H "cat > $D/passo.py" < sorgenti/passo.py
(cd img; sha256sum mini-c.bin mini-d0.bin mini-d7.bin lettore.bin linux-ram-B.bin linux-ram-C.bin linux-ram-D.bin linux-ram-S.bin) | $H "cd $D; cat > SOMME; sha256sum -c SOMME"
