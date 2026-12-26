#!/bin/sh
# trapezio O V  (da -40 a 40; O>0 stringe il lato sinistro, O<0 il destro; V>0 il lato alto, V<0 il basso) | trapezio x1 y1 .. x4 y4 | trapezio via
# Cambia l'immagine HDMI al volo. Il primo uso con "isp" (trapezio isp) fa rimpicciolire dall'ISP: vale dal prossimo aggancio del segnale.
case $1 in via) rm -f /run/trapezio;; isp) : > /run/isp;; '') cat /run/trapezio 2>/dev/null || echo "nessuna correzione";; *) echo "$@" > /run/trapezio.t && mv /run/trapezio.t /run/trapezio;; esac
