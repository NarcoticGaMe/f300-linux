#!/bin/sh
# scelta-trapezio [SECONDI]: 1-5 stringono sempre di piu' il lato alto; 6-9 (col lato alto a 10) provano sinistra e destra. Poi torna senza correzione.
s=${1:-6}; for p in "0 0 1" "0 5 2" "0 10 3" "0 15 4" "0 20 5" "20 10 6" "10 10 7" "-10 10 8" "-20 10 9"; do trapezio $p; sleep $s; done; trapezio via
