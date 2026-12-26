#!/bin/bash
exec ssh -i ~/.ssh/pi_proiettore -o IdentitiesOnly=yes -o BatchMode=yes -o ConnectTimeout=8 -o ServerAliveInterval=5 -o ServerAliveCountMax=4 UTENTE@INDIRIZZO_DEL_PI "$@"
