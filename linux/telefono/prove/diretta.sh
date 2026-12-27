#!/bin/bash
# diretta.sh CARTELLA SEME SEME: il trapezio da un video senza HTTPS e dalla fotocamera in diretta con HTTPS, insieme. Le riprese le fa riprese.py
cd "$(dirname "$0")/.."; D=$1; ip=$(hostname -I | awk '{print $1}'); mkdir -p "$D/v" "$D/d"; trap 'kill $a $b 2>/dev/null' EXIT
openssl req -x509 -newkey ec -pkeyopt ec_paramgen_curve:prime256v1 -nodes -days 2 -subj /CN=prova -addext "subjectAltName=IP:$ip" -keyout "$D/c.pem" -out "$D/c.crt" 2>/dev/null && cat "$D/c.crt" >> "$D/c.pem" || exit 1
CARTELLA="$D/v" python3 prove/server.py 8101 --rete >/dev/null & a=$!; CARTELLA="$D/d" python3 prove/server.py 8102 --rete --https "$D/c.pem" >/dev/null 2>&1 & b=$!; sleep 2; male=0
STATO="$D/v" node prove/diretta.js "$D" "http://$ip:8101" video "$2" "$3" & x=$!; STATO="$D/d" node prove/diretta.js "$D" "https://$ip:8102" diretta "$2" & y=$!; wait $x || male=1; wait $y || male=1; exit $male
