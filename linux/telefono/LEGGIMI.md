# Regolazioni dal telefono

Una pagina servita dal proiettore, senza HTTPS e senza librerie: trapezio con un video, la fotocamera o le foto, colore del muro, suono, messa a fuoco, posizioni salvate e film che stanno nel telefono.

> **Stato: provato solo in simulazione.** Niente di questa cartella è ancora girato sul proiettore o su un telefono vero.

## Com'è fatta

| Cartella | Contenuto |
|---|---|
| `pagina/` | La pagina e i suoi moduli. `costruisci.py` li unisce in un file solo (circa 26 kB compressi) |
| `proiettore/` | Moduli in C, da agganciare a `hdmi.c` e al servizio web |
| `prove/` | `tutte.sh` lancia tutto; `server.py` fa provare la pagina senza proiettore |

Le foto e i video delle misure restano nel telefono: al proiettore arrivano solo numeri. Fa eccezione la scheda Film, che serve proprio a mandare un video.

### Trapezio

Il proiettore mostra 84 punti. Il telefono li trova da punti di vista diversi e calcola come è inclinato il muro, trattando il proiettore come una seconda macchina fotografica. **Riconoscimento e calcolo girano tutti nel browser del telefono**: al proiettore arrivano solo i quattro angoli, e il suo lavoro resta quello che fa già per raddrizzare. Ci sono tre modi:

| Modo | Serve HTTPS | Come va |
|---|---|---|
| Video | No | Si gira un video di circa 10 secondi muovendosi davanti al muro. `raccolta.js` sceglie i fotogrammi utili |
| Fotocamera in diretta | Sì | Si inquadra e basta: la pagina dà i consigli e si ferma da sola. Il pulsante compare al posto di quello del video quando il browser lo permette |
| Foto | No | Come prima, una alla volta |

Dei video si usano solo i momenti in cui il telefono è quasi fermo e le viste diverse fra loro. La focale di un video non è quella delle foto, e la stabilizzazione sposta il centro dell'immagine: il calcolo ne tiene conto e le ottiche dei video non si salvano.

**HTTPS.** Su Chrome la diretta è provata con un certificato fatto in casa. Per iPhone un certificato accettato solo dall'avviso potrebbe non bastare: [un progetto simile](https://github.com/zyads/eyes) scrive che non basta e fa installare un'autorità locale sul telefono, una volta sola. Quell'autorità andrebbe creata nel proiettore e mai pubblicata. Per questo la strada principale resta il video.

Con le foto di solito ne bastano 3, senza fogli o righelli. Le ottiche si ricavano da sole e restano nel telefono: dalla volta dopo possono bastarne 2. Se le ottiche salvate non vanno d'accordo con le foto, vengono scartate.

La correzione vale per immagini 16:9; per le altre forme `angoli.h` ricava il riquadro interno.

### Colore

Con un foglio bianco sul muro e una foto si trova quanto togliere a rosso, verde e blu, al massimo il 25%. `colore.h` lo applica via software. **Prima va lanciato `proprieta-schermo`**, che legge soltanto: se il kernel espone quelle regolazioni, conviene farle fare al chip.

### Suono

Tre preset e una misura: 12 secondi di silenzio, 10 di rumore rosa, e la pagina calcola i filtri dall'audio del video. I filtri tolgono fino a 9 dB e aggiungono al massimo 3.

### Film dal telefono

Il telefono fa da disco. Il lettore chiede un punto del film, `ponte` lo chiede alla pagina, e la pagina legge solo quel pezzo del file. Sul proiettore non si salva niente: in memoria restano al massimo 32 MB vicino al punto che si sta guardando. Così vanno anche i film più grandi della memoria, quelli con l'indice in fondo (come li registrano i telefoni) e i salti avanti e indietro.

Prima di partire la pagina guarda dentro il file e rifiuta quello che il chip non legge: 10 bit o HDR, 4K, AV1, VP9, film protetti. Avvisa se il video è girato, perché per ora uscirebbe sdraiato.

La pagina deve restare aperta. Senza HTTPS il browser non può chiedere di tenere acceso lo schermo: un filmino muto in ripetizione dovrebbe bastare, ma **va provato su iPhone e Galaxy veri**. Se il telefono si addormenta il film aspetta, e riparte quando torna. Dopo due minuti si chiude.

| Pezzo | Cosa fa |
|---|---|
| `pagina/formato.js` | Legge l'indice di MP4, MOV, MKV e WebM e decide se il film va |
| `pagina/video.js` | Manda i pezzi chiesti e si riattacca da solo |
| `proiettore/ponte.c` | Sta tra pagina e lettore. Non apre porte di rete e non comanda la lampada |
| `proiettore/consegna.h` | Il servizio web passa a `ponte` la connessione di `GET /video` |
| `proiettore/telefono_io.h` | Due righe nel lettore per leggere `telefono:` come se fosse un file |

## Aggancio a hdmi.c

`proiettore/integra.py ORIGINE DESTINAZIONE` scrive copie modificate di `hdmi.c` e `trapezio.h`, senza toccare gli originali. Se `hdmi.c` è cambiato e un punto non si trova, si ferma e dice quale. I film mandati dal PC passano da un altro programma: lì trapezio, colore e suono vanno collegati a parte.

| File in `/run` | Contenuto |
|---|---|
| `trapezio` | Due numeri come prima, oppure quattro angoli `x y` |
| `colore` | `R G B contrasto saturazione luminosità` |
| `suono` | Filtri, per esempio `A 150;P 2800 3 0.8` |
| `schermata` | `griglia`, `fuoco` o `bianco` |
| `hdmi.rumore` | Avvia il rumore di prova |

All'avvio vanno copiati da `/dati` a `/run` anche `colore` e `suono`, come già si fa per `trapezio`.

## Servizio web

- `GET /telefono`: la pagina, da `costruisci.py`.
- `GET /video`: si passa a `ponte` con `consegna()`. Host e Origin li controlla lui, e accetta solo un indirizzo numerico.
- `POST /telefono/AZIONE`: passa azione e corpo (al massimo 600 byte) a `tel_comando()` di `comandi.h`, che restituisce il codice HTTP e il testo.

Servono gli stessi controlli su `Host` e `Origin` del telecomando. **Non esiste un comando per accendere la lampada, e non va aggiunto.** Le schermate sostituiscono l'immagine HDMI solo quando c'è: le protezioni della lampada non cambiano.

### Aggancio dei film

1. `ponte -- PROGRAMMA` parte all'avvio. `PROGRAMMA` è fisso e deve fare quello che fa già `guarda`: stesse protezioni, film che parte solo a lampada accesa. **Deve uscire con 10 se la lampada è spenta**: la pagina lo dice e chiede di usare il tasto.
2. Il lettore prende `telefono:` come nome del film e usa `tel_ingresso()`.
3. Se il Wi-Fi si ferma il lettore deve fermare anche l'orologio, con `tel_aspetta()`. Altrimenti, quando i dati tornano, salta immagini per recuperare.
4. I pulsanti di pausa e salti sono quelli del telecomando, mostrato sotto il film in un riquadro. Se il servizio web manda `X-Frame-Options`, deve essere `SAMEORIGIN`.
5. I video girati in verticale: c'è l'angolo nel file, il lettore deve ancora usarlo.

## Provare la pagina senza proiettore

```bash
python3 linux/telefono/prove/server.py --rete
```

Con `--https CERTIFICATO.pem` si prova anche la fotocamera in diretta.

Dal telefono, sullo stesso Wi-Fi, apri `http://INDIRIZZO-DEL-PC:8080/#prova`. Per avere qualcosa da fotografare apri sul PC `http://127.0.0.1:8080/griglia` a schermo intero.

## Prove dal vivo, in ordine

Le prime due non richiedono il proiettore.

1. **Foto e video** da iPhone e Galaxy con `server.py`: devono uscire "FOTO OK" e "VIDEO OK".
2. **Griglia sul monitor**: la foto deve dare circa 84 punti su 84. Poi, nella scheda Trapezio, un video girando davanti al monitor: le viste buone devono salire ad almeno 4. Qui conta che il video si legga: gli angoli non dicono niente, perché un monitor non ha un'ottica. Può anche rispondere "Non torna".
3. **`proprieta-schermo`** sul proiettore, a lampada spenta: sola lettura.
4. **Versione nuova in RAM**: tempo per immagine e temperatura con trapezio e colore insieme. A 60 immagini al secondo ogni immagine ha 16,7 ms, e il solo trapezio ne usa circa 12.
5. **Trapezio sul muro**, prima col video, poi con le foto per confronto; poi verifica con un metro: le due diagonali devono essere uguali.
6. **Colore e suono**, a orecchio e a occhio, prima e dopo.
7. **Film dal telefono**: prima la velocità vera del Wi-Fi (la pagina la scrive sotto "Il film va"), poi dieci minuti di film su iPhone e su Galaxy senza toccare lo schermo, poi un salto, poi il telefono bloccato e sbloccato. Guardare la memoria libera con un film a 1080p.
