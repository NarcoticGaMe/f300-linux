# Regolazioni dal telefono

Una pagina servita dal proiettore, senza HTTPS e senza librerie: trapezio con le foto, colore del muro, suono, messa a fuoco e posizioni salvate.

> **Stato: provato solo in simulazione.** Niente di questa cartella è ancora girato sul proiettore o su un telefono vero.

## Com'è fatta

| Cartella | Contenuto |
|---|---|
| `pagina/` | La pagina e i suoi tre moduli. `costruisci.py` li unisce in un file solo (circa 19 kB compressi) |
| `proiettore/` | Moduli in C, da agganciare a `hdmi.c` e al servizio web |
| `prove/` | `tutte.sh` lancia tutto; `server.py` fa provare la pagina senza proiettore |

Foto e video restano nel telefono: al proiettore arrivano solo numeri.

### Trapezio

Il proiettore mostra 84 punti. Il telefono li trova in due o più foto e calcola come è inclinato il muro, trattando il proiettore come una seconda macchina fotografica. Di solito bastano 3 foto, senza fogli o righelli. Le ottiche si ricavano da sole e restano nel telefono: dalla volta dopo possono bastarne 2. Se le ottiche salvate non vanno d'accordo con le foto, vengono scartate.

La correzione vale per immagini 16:9; per le altre forme `angoli.h` ricava il riquadro interno.

### Colore

Con un foglio bianco sul muro e una foto si trova quanto togliere a rosso, verde e blu, al massimo il 25%. `colore.h` lo applica via software. **Prima va lanciato `proprieta-schermo`**, che legge soltanto: se il kernel espone quelle regolazioni, conviene farle fare al chip.

### Suono

Tre preset e una misura: 12 secondi di silenzio, 10 di rumore rosa, e la pagina calcola i filtri dall'audio del video. I filtri tolgono fino a 9 dB e aggiungono al massimo 3.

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
- `POST /telefono/AZIONE`: passa azione e corpo (al massimo 600 byte) a `tel_comando()` di `comandi.h`, che restituisce il codice HTTP e il testo.

Servono gli stessi controlli su `Host` e `Origin` del telecomando. **Non esiste un comando per accendere la lampada, e non va aggiunto.** Le schermate sostituiscono l'immagine HDMI solo quando c'è: le protezioni della lampada non cambiano.

## Provare la pagina senza proiettore

```bash
python3 linux/telefono/prove/server.py --rete
```

Dal telefono, sullo stesso Wi-Fi, apri `http://INDIRIZZO-DEL-PC:8080/#prova`. Per avere qualcosa da fotografare apri sul PC `http://127.0.0.1:8080/griglia` a schermo intero.

## Prove dal vivo, in ordine

Le prime due non richiedono il proiettore.

1. **Foto e video** da iPhone e Galaxy con `server.py`: devono uscire "FOTO OK" e "VIDEO OK".
2. **Griglia sul monitor**: la foto deve dare circa 84 punti su 84.
3. **`proprieta-schermo`** sul proiettore, a lampada spenta: sola lettura.
4. **Versione nuova in RAM**: tempo per immagine e temperatura con trapezio e colore insieme. A 60 immagini al secondo ogni immagine ha 16,7 ms, e il solo trapezio ne usa circa 12.
5. **Trapezio sul muro**, poi verifica con un metro: le due diagonali devono essere uguali.
6. **Colore e suono**, a orecchio e a occhio, prima e dopo.
