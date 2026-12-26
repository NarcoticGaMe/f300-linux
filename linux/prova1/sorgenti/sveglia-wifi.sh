#!/bin/sh
# sveglia-wifi VICINO: il Wi-Fi si addormenta dopo ~0,3 s senza traffico (lo decide il suo programma interno, il driver ignora il comando) e ogni risposta ritarda fino a 0,2 s.
# Finche' c'e' un collegamento SSH aperto manda 5 piccoli ping al secondo al VICINO (router o Beepberry). Senza SSH non fa nulla.
[ -n "$1" ] || exit 1
while :; do if netstat -tn 2>/dev/null | grep -qE ":22 .*ESTABLISHED"; then ping -q -c 25 -i 0.2 -s 8 $1 >/dev/null 2>&1; else sleep 2; fi; done
