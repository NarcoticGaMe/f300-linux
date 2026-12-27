# f300-linux

*[Read in English](README.md)*

Un piccolo Linux su misura che prende il posto di Android nell'uso quotidiano di
un proiettore cinese da pochi soldi: etichetta **F300**, nome Android **HY300**,
chip **Rockchip RK3326**.

È nato da una paura semplice, "questo coso sulla Wi-Fi di casa non ce lo voglio",
e la copia completa della memoria ha mostrato che era fondata. Oggi il proiettore
si accende, avvia Linux dalla sua memoria, mostra l'ingresso HDMI con l'audio e si
gestisce via SSH.

> [!WARNING]
> È un esperimento documentato su **un solo esemplare**, non un firmware pronto da
> installare. I proiettori venduti come HY300 o F300 hanno schede diverse e
> perfino chip diversi (Allwinner H713 oppure Rockchip RK3326). Scrivere la cosa
> sbagliata può renderlo inutilizzabile. Prima di tutto leggi
> [Sicurezza](docs/safety.md) (in inglese): la lampada scalda e non ha un sensore.

## Cosa funziona

| Parte | Stato |
|---|---|
| Avvio dalla memoria interna, sistema normale e di soccorso | Funziona |
| Pannello (1024×600) e lampada | Funziona |
| Ingresso HDMI da un PC, 720p e 1080p, circa 59 immagini al secondo | Funziona |
| Audio HDMI a 44,1 e 48 kHz, altoparlante interno | Funziona |
| Wi-Fi (viste reti a 2,4 e 5 GHz), SSH solo con chiave | Funziona |
| Correzione del trapezio, orizzontale e verticale | Funziona, ma scalda di più il chip |
| Decodifica video del chip | 720p e 1080p fino a 30 fps nelle prove; 1080p60 è troppo |
| Film mandati dal PC via Wi-Fi | Funziona: 1 e 2 immagini saltate in due film. Sorgenti non ancora qui |
| Telecomando dal telefono: volume, trapezio, pausa, salti | Funziona sul Wi-Fi di casa, senza password. Sorgenti non ancora qui |
| Ventola che si ferma da sola a riposo | Funziona. Sorgenti non ancora qui |
| Fuoco | Ghiera manuale |
| HDMI da una Fire TV Stick | Il segnale arriva, ma immagine nera e niente audio. Il sospetto principale è la protezione anticopia, che questo progetto non aggira |
| Rimozione di Android | **Non ancora fatta.** Non si avvia più, ma è ancora in memoria |

## Come si usa

1. Accendi e collega l'HDMI. Due toni: è arrivata l'immagine.
2. Premi il tasto una volta: un tono, 6 secondi per controllare che la ventola si
   senta, poi tre toni e la lampada. Se non la senti, ripremi.
3. Ripremi per spegnere. Aspetta un minuto prima di riaccendere.

Via SSH: `stato`, `volume 40`, `trapezio 8 5`, `trapezio via`, `altoparlante`.

Hardware, storia completa e dettagli sono nel [README inglese](README.md).

## I programmi

Sono nella cartella [`linux/`](linux), con i commenti in italiano. La versione
installata è in `linux/prova1/installa2/`, ma è quella precedente: film,
telecomando e ventola arriveranno a gennaio 2027. Le guide sono in inglese:

- [Uso quotidiano](docs/daily-use.md): film dal PC, telecomando, ventola
- [Regolazioni dal telefono](docs/phone-adjustments.md): in sviluppo, provate solo in simulazione
- [Aggiornamenti via Wi-Fi](https://github.com/NarcoticGaMe/f300-linux/blob/claude/aggiornamenti-wifi/docs/wifi-updates.md): progetto provato solo in simulazione, su un ramo a parte
- [Cartelle e costruzione](docs/building.md)
- [Note tecniche](docs/technical-notes.md): partizioni, piedini, registri
- [Componenti](docs/components.md): provenienza e licenze

La costruzione completa partendo solo da qui non è stata riprovata.

## Cosa non c'è qui

Immagini delle partizioni, kernel, driver e firmware del produttore, loader
Rockchip: non sono nostri da ridistribuire e vanno presi dalla copia del proprio
proiettore. Non ci sono nemmeno chiavi, nomi di rete o password.

## Licenza

GPL-2.0 o successiva, vedi [LICENSE](LICENSE). Alcune parti derivano da U-Boot e
rkdeveloptool, che usano la stessa licenza. Puoi usare, modificare e condividere
il progetto; se distribuisci una versione modificata, condividi anche i sorgenti.

## Crediti

Un progetto di [NarcoticGaMe](https://github.com/NarcoticGaMe). Gran parte del
codice e della documentazione è scritta da Claude (Anthropic) e provata sul
proiettore vero dal suo proprietario.
