# Regolazioni dal telefono

Una pagina servita dal proiettore, senza HTTPS e senza librerie: trapezio con un video, la fotocamera o le foto, colore del muro, suono, messa a fuoco, posizioni salvate e film, dal telefono o da una chiavetta USB.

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

Prima di partire la pagina guarda dentro il file e rifiuta quello che il chip non legge: 10 bit o HDR, 4K, AV1, VP9, film protetti.

La pagina deve restare aperta. Senza HTTPS il browser non può chiedere di tenere acceso lo schermo: un filmino muto in ripetizione dovrebbe bastare, ma **va provato su iPhone e Galaxy veri**. Se il telefono si addormenta il film aspetta, e riparte quando torna. Dopo due minuti si chiude.

| Pezzo | Cosa fa |
|---|---|
| `pagina/formato.js` | Legge l'indice di MP4, MOV, MKV e WebM e decide se il film va |
| `pagina/video.js` | Manda i pezzi chiesti e si riattacca da solo |
| `proiettore/ponte.c` | Sta tra pagina e lettore. Non apre porte di rete e non comanda la lampada |
| `proiettore/consegna.h` | Il servizio web passa a `ponte` la connessione di `GET /video` |
| `proiettore/telefono_io.h` | Due righe nel lettore per leggere `telefono:` come se fosse un file |
| `proiettore/gira.h` | Raddrizza i video girati, come quelli fatti in verticale, prima di trapezio e colore |
| `proiettore/avvia-film` | Il programma che `ponte` lancia: controlla la lampada e passa il film al lettore |
| `proiettore/chiavetta` | Monta la chiavetta in sola lettura |

### Film dalla chiavetta

La pagina mostra fino a 300 film, cartelle comprese. Una volta partito, il film va avanti anche a pagina chiusa; riaprendola si ritrova il pulsante per fermarlo. FAT32 ed ext4, più exFAT se il kernel lo ha: **da controllare sul proiettore**. Su FAT32 un file non può superare 4 GB. NTFS no.

La presa USB è una sola e all'accensione fa da scheda di rete, che serve per rimediare col cavo. Diventa una presa per chiavette quando si apre l'elenco dei film, e torna com'era al riavvio. Se in quel momento c'è un computer collegato non cambia niente.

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

`monta.sh CARTELLA` mette pagina, `ponte`, `chiavetta` e `avvia-film` nel sistema già preparato e li fa partire da `servizi`. Restano da fare nei sorgenti del lettore e del servizio web, che non sono ancora nel repository:

1. Il lettore va in `/opt/lettore` e riceve il nome del film: `telefono:` oppure un percorso. Esce con 0 alla fine e con **11 se il chip non legge il film**. Se la lampada si spegne si comporta come con `guarda`.
2. Per `telefono:` usa `tel_ingresso()`. Se il Wi-Fi si ferma deve fermare anche l'orologio, con `tel_aspetta()`: altrimenti, quando i dati tornano, salta immagini per recuperare.
3. Se `gira_angolo()` non è 0, ogni immagine passa da `gira_parte()`, e trapezio e colore lavorano sul risultato.
4. Il servizio web consegna `GET /video` a `ponte` e serve `/opt/telefono.html.gz`.
5. I pulsanti di pausa e salti sono quelli del telecomando, mostrato sotto il film in un riquadro. Se il servizio web manda `X-Frame-Options`, deve essere `SAMEORIGIN`.

## Provare la pagina senza proiettore

```bash
python3 linux/telefono/prove/server.py --rete
```

Con `--https CERTIFICATO.pem` si prova anche la fotocamera in diretta.

Dal telefono, sullo stesso Wi-Fi, apri `http://INDIRIZZO-DEL-PC:8080/#prova`. Per avere qualcosa da fotografare apri sul PC `http://127.0.0.1:8080/griglia` a schermo intero.

## Altre prove in simulazione

Oltre a `prove/tutte.sh` ce ne sono due che vogliono un kernel arm64 e un busybox statico:

```bash
python3 linux/telefono/prove/chiavetta.py KERNEL BUSYBOX MODULI   # chiavette USB finte infilate e tolte in QEMU
python3 linux/telefono/prove/montaggio.py KERNEL BUSYBOX          # monta.sh, pacco per il Wi-Fi e avvio in QEMU
```

## Prove dal vivo

L'elenco unico, in ordine, è in [PROVE-DAL-VIVO.md](../PROVE-DAL-VIVO.md).
