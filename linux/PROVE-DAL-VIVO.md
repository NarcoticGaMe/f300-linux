# Prove dal vivo

L'elenco unico delle prove rimaste, nell'ordine in cui conviene farle. Finora è tutto provato **solo in simulazione**.

Regole che valgono sempre:

- La lampada si accende solo con il tasto, sentendo prima la ventola. Se la ventola si ferma o c'è odore di bruciato, si stacca la spina.
- Prima si prova in RAM, che sparisce allo spegnimento. **Ogni scrittura nella memoria interna vuole un sì a parte**, dopo aver visto cosa si scrive e dove.
- Android non si avvia: riscriverebbe `recovery` e cancellerebbe il nostro Linux.

## 1. Solo il PC

| Cosa | Va bene se |
|---|---|
| Caricare nel repository i sorgenti del 26 dicembre, dopo `tools/check-repo.sh` | Il controllo dice OK |
| Copiare `emmc.img` su un disco esterno | L'impronta della copia è uguale |
| Copiare la chiave privata degli aggiornamenti, dopo averla creata | Senza, per aggiornare serve di nuovo il cavo |
| Aprire la pagina con `telefono/prove/server.py` da iPhone e Galaxy | "FOTO OK" e "VIDEO OK" |
| Fotografare la griglia sul monitor | Circa 84 punti su 84 |
| Nella scheda Trapezio, un video girando davanti al monitor | Almeno 4 viste buone. "Non torna" qui è normale: un monitor non ha un'ottica |

## 2. Lavoro sui sorgenti, senza toccare il proiettore

Dipende da quello che è rimasto sul PC, quindi in simulazione non si poteva fare.

- Finire la versione iniziata il 26 sera: registro dei suoni con il motivo, temperatura sul telecomando, lampada spenta dal telefono, film legato alla lampada, ventola in base alla temperatura.
- Agganciare al lettore e al servizio web i punti di [telefono/LEGGIMI.md](telefono/LEGGIMI.md).
- Rilanciare `integra.py`, `monta.sh` e tutte le prove sui sorgenti nuovi.

## 3. Proiettore acceso, lampada spenta, sola lettura

| Cosa | Va bene se |
|---|---|
| Kernel: `USB_STORAGE`, `VFAT_FS`, `EXFAT_FS`, `NLS_*` in `/proc/config.gz` | Ci sono i primi due; senza exFAT restano FAT32 ed ext4 |
| Presa USB: `otg_mode` esiste e accetta `host` | La chiavetta compare in `/sys/class/block` e prende corrente |
| `proprieta-schermo` | Se il chip regola già i colori, li si fa fare a lui |
| `ota verifica` su un pacco copiato in `/tmp` | Tempo ben sotto i 26 secondi che concede il guardiano |

## 4. Versione nuova in RAM, lampada spenta

| Cosa | Va bene se |
|---|---|
| La base degli aggiornamenti in RAM | Arriva al Linux di soccorso, perché i posti A e B non esistono ancora |
| Tempo per immagine con trapezio e colore, HDMI a 60 | Sotto 16,7 ms, chip sotto 60 °C |
| Lo stesso con un film 1080p e con un video girato in verticale | Sotto il tempo di un'immagine del film |
| Velocità del Wi-Fi, scritta sotto "Il film va" | Almeno il doppio di quella del film |
| Memoria libera durante un film dal telefono | Almeno 150 MB |
| Film legato alla lampada | Con la lampada spenta non parte, e la pagina lo dice |

## 5. Lampada accesa, sempre in RAM

1. Trapezio con il video, poi con le foto per confronto: sul muro le due diagonali devono essere uguali.
2. Colore e suono, prima e dopo.
3. Dieci minuti di film da iPhone senza toccare lo schermo, poi un salto, poi telefono bloccato e sbloccato. Lo stesso con il Galaxy.
4. Un video girato in verticale: dritto, e con la testa in su.
5. Un film dalla chiavetta: chiudere la pagina, riaprirla, fermarlo. Poi togliere la chiavetta a film in corso.
6. Ventola in base alla temperatura, ascoltandola.
7. Lampada spenta con il tasto a film in corso.

## 6. Installazione, con un sì a parte

Servono cavo, forellino e copia di ritorno pronti. Si riscrive l'inizio di `recovery` una volta sola: da lì in poi si aggiorna via Wi-Fi.

1. Mostrare zona, settori e impronta. Aspettare il sì.
2. Scrivere, rileggere, avviare due volte.
3. Aggiornare via Wi-Fi alla stessa versione con un altro nome.
4. Togliere corrente un minuto dopo l'aggiornamento: deve tornare la versione di prima.
5. Avviare con il tasto premuto: Linux di soccorso.

## 7. Dopo qualche film senza problemi

- Togliere Android, con un sì a parte e la copia esterna già fatta.
- Rimettere a posto le impostazioni del Beepberry.

## Da decidere

- **AirPlay**: serve un pezzo, PlayFair, con una situazione legale poco chiara.
- **Accendere la lampada dal telefono**: per ora solo spegnere. Per accendere servirebbero almeno un PIN e qualcuno che sente la ventola.
