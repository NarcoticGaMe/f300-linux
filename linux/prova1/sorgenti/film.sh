#!/bin/busybox sh
# film.sh FILE SECONDI VOLUME [ok-lampada]: video a schermo intero; con ok-lampada accende insieme al video e spegne appena finisce.
export PATH=/bin; A=/run/alp/opt; killall schermo cinema cinema2 2>/dev/null
if [ "$4" = ok-lampada ]; then echo $2 > /run/accendi; i=0; while ! grep -q accesa /run/guardia; do i=$((i+1)); [ $i -gt 30 ] && { echo x > /run/spegni; echo "lampada non accesa"; exit 1; }; sleep .1; done; echo "lampada accesa"; fi
$A/cinema -vol $3 $A/$1 > /run/film.log 2>&1; echo "esito $?"; [ "$4" = ok-lampada ] && echo x > /run/spegni
grep cinema: /run/film.log | tail -2
