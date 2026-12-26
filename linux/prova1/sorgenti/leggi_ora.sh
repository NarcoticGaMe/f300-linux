#!/bin/bash
H=~/f300-linux/linux/prova1/sorgenti/pi.sh; D=backup-proiettore/linux-ram/${GIRO:-giro5}; cd ~/f300-linux/linux/prova1
$H "cd $D; sudo -n ASCOLTA=1 python3 -u passo.py lettore.bin 250" 2>&1 | tee esiti/giro5-lettore-$(date -u +%H%M%S).log; A=$($H "ls -t $D/ascolto-*.txt | head -1"); $H "cat $A" > esiti/$(basename $A); python3 sorgenti/decodifica.py esiti/$(basename $A) 400 1000 2000 | tee esiti/$(basename $A .txt)-testo.txt
