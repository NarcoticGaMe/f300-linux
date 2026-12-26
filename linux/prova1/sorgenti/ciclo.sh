#!/bin/bash
# Un ciclo completo dalla Maskrom: Linux in RAM; se appare la shell la legge; se si blocca rilegge subito il registro.
cd ~/f300-linux/linux/prova1; H=~/f300-linux/linux/prova1/sorgenti/pi.sh; D=backup-proiettore/linux-ram/giro5; N=$(date -u +%H%M%S); L=esiti/ciclo-$N.log
$H "cd $D; sudo -n python3 -u passo.py linux-ram-B.bin 240 1.5" 2>&1 | tee $L
if grep -q "ESITO: SHELL" $L; then $H "cd $D; sudo -n python3 -u leggi_shell.py" > esiti/ciclo-$N-shell.txt 2>&1; echo "shell: $(wc -c < esiti/ciclo-$N-shell.txt) byte in esiti/ciclo-$N-shell.txt"
elif grep -q "ESITO: Maskrom" $L; then sorgenti/leggi_ora.sh; fi
