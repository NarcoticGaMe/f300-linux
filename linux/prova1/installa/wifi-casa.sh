#!/bin/bash
# wifi-casa.sh: lo esegue il proprietario sul PC, a Linux gia' avviato sul proiettore e cavo USB verso il Beepberry collegato.
# Chiede nome e password del Wi-Fi (la password non si vede). Dalla password calcola la chiave di rete e manda solo quella al proiettore, cifrata con SSH.
# Non salva nulla su Arch o sul Beepberry, non usa le reti gia' salvate. Uso: bash wifi-casa.sh
set +x; set -u; umask 077; cd "$(dirname "$0")"; Q=$PWD; K=~/f300-linux/chiave-ssh; KH=$K/known_hosts
[ -t 0 ] || { echo "Va eseguito da te, in un terminale."; exit 1; }
O=(-F none -i "$K/proiettore" -o IdentitiesOnly=yes -o BatchMode=yes -o ConnectTimeout=10 -o UserKnownHostsFile="$KH" -o HostKeyAlias=proiettore)
usb(){ ssh "${O[@]}" -o "ProxyCommand=$Q/../sorgenti/pi.sh sudo -n ip addr replace 10.55.0.1/30 dev usb0 \; exec timeout 3600 nc 10.55.0.2 22" root@10.55.0.2 "$@"; }
"$Q/../sorgenti/pi.sh" 'sudo -n ip link set usb0 up; sudo -n ip addr replace 10.55.0.1/30 dev usb0' </dev/null || { echo "Beepberry non raggiungibile, o cavo USB scollegato."; exit 1; }
# la prima volta la chiave del proiettore si impara sul cavo, mai via Wi-Fi; poi deve restare quella
[ -s "$KH" ] || ssh "${O[@]}" -o StrictHostKeyChecking=accept-new -o "ProxyCommand=$Q/../sorgenti/pi.sh sudo -n ip addr replace 10.55.0.1/30 dev usb0 \; exec timeout 3600 nc 10.55.0.2 22" root@10.55.0.2 true 2>/dev/null
usb 'cat /run/dati' </dev/null || { echo "Il proiettore non risponde via SSH sul cavo."; exit 1; }
read -r -p "Nome del Wi-Fi: " N; read -r -s -p "Password (non si vede): " A; echo; read -r -s -p "Ripeti la password: " B; echo
[ -n "$N" ] && [ "$A" = "$B" ] && [ ${#A} -ge 8 ] && [ ${#A} -le 63 ] || { unset A B; echo "Le password non coincidono, o non hanno tra 8 e 63 caratteri. Non ho mandato nulla."; exit 1; }
R=$(printf '%s\n%s\n' "$N" "$A" | python3 -I -c '
import sys,hashlib
n,p=[x.rstrip(b"\n") for x in sys.stdin.buffer.readlines()]
assert 1<=len(n)<=32
print(n.hex());print(hashlib.pbkdf2_hmac("sha1",p,n,4096,32).hex())' | usb wifi-salva); unset A B N; echo "$R"
IP=$(sed -n 's/^COLLEGATO //p' <<<"$R"); [ -n "$IP" ] || exit 1
echo "Provo SSH direttamente dal Wi-Fi..."; if ssh "${O[@]}" -o StrictHostKeyChecking=yes root@"$IP" stato </dev/null; then
printf 'Host proiettore\n HostName %s\n User root\n IdentityFile %s/proiettore\n IdentitiesOnly yes\n UserKnownHostsFile %s\n HostKeyAlias proiettore\n' "$(getent ahostsv4 proiettore.lan | grep -q "^$IP " && echo proiettore.lan || echo "$IP")" "$K" "$KH" > "$K/config"; echo; echo "Fatto. Da ora:  ssh -F ~/f300-linux/chiave-ssh/config proiettore"
else echo "Collegato al Wi-Fi, ma da qui non lo raggiungo: Arch e' sulla stessa rete?"; fi
