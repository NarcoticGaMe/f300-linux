#!/bin/bash
# aggiorna-wifi.sh stato | manda [PACCO] | torna      Aggiornamenti senza cavo, dall'Arch, con l'SSH che c'e' gia'.
# Chiede conferma prima di scrivere e prima di riavviare. Se la versione nuova non va, al riavvio torna da sola quella di prima.
cd "$(dirname "$0")" || exit 1; H=${HOST_PROVA:-proiettore}; S(){ if [ -n "$FINTO" ]; then sh -c "$*"; else ssh -o BatchMode=yes -o ConnectTimeout=10 "$H" "$@"; fi; }
OTA=${OTA:-ota}; TMP=${TMPP:-/tmp}; chiedi(){ read -r -p "$1 Scrivi SI: " r; [ "$r" = SI ]; }; no(){ echo "STOP: $*"; exit 1; }
riavvia(){
 chiedi "Riavvio adesso? La lampada deve essere spenta." || { echo "Va bene: parte al prossimo riavvio."; exit 0; }
 S 'read s x < '${GUARDIA:-/run/guardia}'; [ "$s" = spenta ] || exit 1; sync; ( sleep 1; '${RIAVVIO:-reboot -f}' ) > /dev/null 2>&1 &' < /dev/null || no "lampada non spenta o collegamento caduto: non riavvio"
 echo "Riavvio. NON togliere la corrente per due minuti e mezzo: serve alla versione nuova per confermarsi."; [ -n "$FINTO" ] && exit 0
 sleep 30; for i in $(seq 1 30); do R=$(S "$OTA stato" < /dev/null 2>/dev/null) && case $R in *"stato confermato"*) echo "$R"; case $R in *"ultimo ritorno"*) echo "La versione nuova non andava: e' tornata quella di prima."; exit 1;; esac; echo "Fatto."; exit 0;; esac; sleep 8; done
 no "il proiettore non risponde. Togli e ridai corrente: torna la versione di prima. Se non basta, tasto premuto all'accensione (soccorso), poi Beepberry e forellino"; }
case $1 in
 stato) S "$OTA stato" < /dev/null;;
 manda) P=${2:-costruzione/ultimo.f300}; [ -f "$P" ] || no "manca $P"; I=$(sha256sum < "$P" | cut -d' ' -f1); echo "pacco: $(basename "$(readlink -f "$P")"), $(stat -Lc %s "$P") byte, sha256 $I"; echo "adesso:"; S "$OTA stato" < /dev/null || no "il proiettore non risponde, o la base non c'e' ancora"
  S 'umask 077; cat > '$TMP'/pacco' < "$P" || no "trasferimento interrotto"
  S '[ "$(sha256sum < '$TMP'/pacco | cut -d" " -f1)" = '$I' ] && '$OTA' verifica '$TMP'/pacco' < /dev/null || { S "rm -f $TMP/pacco" < /dev/null; no "pacco rifiutato"; }
  chiedi "Lo scrivo nel posto libero? La versione in uso non si tocca." || { S "rm -f $TMP/pacco" < /dev/null; no "annullato, niente scritto"; }
  S "$OTA installa $TMP/pacco; e=\$?; rm -f $TMP/pacco; exit \$e" < /dev/null || no "non installato: resta la versione di prima"; riavvia;;
 torna) S "$OTA stato" < /dev/null; chiedi "Torno all'altra versione?" || exit 0; S "$OTA torna" < /dev/null || no "non cambiato"; riavvia;;
 *) sed -n 2,3p "$0"; exit 2;; esac
