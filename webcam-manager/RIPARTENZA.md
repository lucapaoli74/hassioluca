# Webcam Manager — documento di ripartenza

Questo file serve a riprendere il progetto in una nuova conversazione Claude
(o con un altro account) esattamente da dove è stato lasciato. Leggilo tutto
prima di modificare il codice.

## Chi e cosa

- Autore/committente: **Paoli Luca** (credito nel software: "made by Paoli Luca
  2026 · paoli.lu@gmail.com", richiesto espressamente: lasciarlo nel pannello,
  nel mini-sito e nella pagina meteo).
- Lingua: tutto in **italiano** (interfaccia, messaggi, documentazione,
  risposte all'utente). L'utente non è un programmatore: istruzioni passo
  passo, brevi, concrete.
- Preferenze dell'utente: vuole risultati, non tentativi. Ha detto chiaramente
  "mi stai facendo perdere un sacco di tempo / e di token": fare una correzione
  completa, provarla, poi consegnare. Guardare i dati veri (pagine, rapporti)
  prima di ipotizzare.
- Sicurezza: non chiedere mai password/chiavi in chat; si inseriscono solo nel
  pannello. Il repository GitHub è **pubblico**: niente segreti nel codice né
  negli eseguibili (l'utente ha chiesto di mettere le chiavi Sonoff nell'exe:
  rifiutato per questo motivo).

## Il programma

Webcam Manager: un unico eseguibile (Go 1.26, interfaccia web incorporata in
`web/`, JavaScript senza framework) che gestisce webcam e stazione meteo e le
pubblica sui siti. Gira come servizio Windows (installazione guidata con doppio
clic) o Linux (systemd). Pannello web con utente/password (Basic Auth).

Funzioni principali (vedi `CHANGELOG.md` per il dettaglio versione per versione):
- telecamere: snapshot HTTP (Basic/Digest, HTTPS con certificati autofirmati),
  MJPEG, RTSP via ffmpeg (TCP→UDP, solo fotogrammi chiave, scarto immagini
  "colate"); ricerca in rete (ONVIF + porte), diagnostica, "Trova altri flussi"
  (telecamere a due obiettivi), EZVIZ, Reolink (porta 9000, snapshot
  `/cgi-bin/api.cgi?cmd=Snap`), modalità manutenzione, privacy volti (pigo);
- sovrimpressioni trascinabili col mouse: testi con segnaposto, data/ora,
  loghi, previsioni Open-Meteo, dati live `{data:ID}`, import/clona tra webcam;
- dati live: Open-Meteo, Weather Underground, Home Assistant, URL JSON/testo,
  valore da pagina web (anche con JavaScript, via Edge/Chrome senza finestra),
  Sonoff eWeLink (cloud OAuth e **modalità solo rete locale** con chiavi
  importate), Tasmota/ESPHome, stazione meteo;
- pubblicazione FTP/FTPS/SFTP/OneDrive/cartella con periodicità per sito;
  mini-sito storico (archivio orario, calendario, timelapse 6 ore);
- **stazione meteo** (menu 🌦️): invio diretto dalla console (protocollo
  Ecowitt/Wunderground su `/data/report/`), lettura diretta Ecowitt (porta
  45000, `/get_livedata_info`, `livedata.htm`), configurazione della console
  da remoto, analisi approfondita, Weather Underground di riserva, e
  **Ecowitt WS90 "Powered by Shelly" via Bluetooth (BTHome)**;
  pagina web meteo (`web/meteo-page.html`) colorata e animata con grafici
  24 h / 7 g / 30 g / 12 mesi, pubblicata come una webcam
  ("🌦️ Pagina meteo" nelle pubblicazioni del sito) insieme a `meteo.json`;
- manutenzione: aggiornamenti (anche caricando l'eseguibile dal pannello),
  backup configurazione, esporta/importa, email di allarme, `/healthz`.

Mappa dei file principali: `main.go` (avvio, App), `config.go` (configurazione
e validazione), `server.go` (API), `scheduler.go` (cattura/pubblicazione),
`capture.go`, `imageproc.go`, `publish.go`, `datasources.go`,
`weatherstation.go` + `stationpage.go` (stazione e pagina meteo),
`ws90.go` + `ble_*.go` (Bluetooth), `ecowittconfig.go`, `stationprobe.go`,
`observerip.go`, `weatherhttp.go` (parser Davis WeatherLink Live/Cumulus/WeeWX,
**non ancora collegati al pannello**), `ewelink.go` + `ewelinklan.go`,
`sensors.go`, `htmlsource.go` + `browser.go`, `web/app.js` (pannello).

`third_party/tinygo-bluetooth`: copia di tinygo.org/x/bluetooth v0.17.0 con
una sola modifica in `gap_windows.go` (su Windows legge i "service data" degli
annunci, necessari per il WS90/BTHome). Collegata con `replace` in `go.mod`.

## Come si compila e si rilascia

```
cd webcam-manager
go vet . && go test -count=1 -short ./...
GOOS=windows GOARCH=amd64 CGO_ENABLED=0 go build -trimpath -ldflags "-s -w -X main.version=X.Y.Z" -o download/webcam-manager-X.Y.Z.exe .
GOOS=linux   GOARCH=amd64 CGO_ENABLED=0 go build -trimpath -ldflags "-s -w -X main.version=X.Y.Z" -o download/webcam-manager-linux-amd64 .
```
Ogni versione: voce in `CHANGELOG.md`, eseguibile nella cartella `download/`
(si toglie quello precedente), commit e push; all'utente si dà il link
"raw" di GitHub del file in `download/`. Versione attuale: **0.4.8**.
Branch di lavoro originale: `claude/exciting-newton-jj27x9` del repository
`lucapaoli74/hassioluca` (i link di download e `deploy/usb/autoinstall.yaml`
puntano lì: se il progetto si sposta in un altro repository, aggiornarli).

## Installazione reale (stato a dicembre 2026)

- **Camping Poggiolo / Coggiolo, Sant'Anna Pelago (MO), 1250 m**: rete
  `192.168.1.x`. PC Windows con Webcam Manager su `192.168.1.125`, pannello
  porta 8080. Telecamere EZVIZ (RTSP) e Reolink RLC-811A su `192.168.1.205`
  (snapshot HTTPS). Sito pubblico: https://www.campingpoggiolo.it
  (pagina meteo prevista: `/meteo.html`, dati `/meteo.json`).
- Prese Sonoff in rete locale al Poggiolo: lette in LAN con 55 chiavi
  importate (modalità solo rete locale). Il **bridge Zigbee Sonoff non
  trasmette in LAN** i sensori: per temperatura/umidità serviva il cloud, ma
  l'account eWeLink ha **una sola APPID** usata anche dal "relay hub" di casa
  (collegarsi da Webcam Manager scollega l'altro). Per questo si è passati
  alla stazione meteo.
- Stazione meteo: **Ecowitt WS90 "Powered by Shelly" (SBWS-90CM,
  E4:0A:75:B6:CE:BB)**, trasmette in Bluetooth BTHome: letta direttamente dal
  PC (funziona dalla 0.4.6). Il gateway GW3000 comprato non serve con questa
  versione (può essere reso). Supporto stampabile 3D in `../ws90_ble/staffa/`.
  La vecchia stazione Froggit del camping non espone nulla in rete (l'IP
  192.168.1.107 era un ripetitore Tenda).
- **Casa di Luca, Lucca**: rete `10.0.33.x` (relay hub su 10.0.33.202,
  macchine virtuali Proxmox). Qui si prepara il PC Linux e il display.
- Lago Santo: temperatura letta dalla pagina del Parco (Parchi Emilia
  Centrale) con il "valore da pagina web".

## Lavori in corso / prossimi passi

1. **PC Linux dedicato** (0.4.8): `deploy/usb/autoinstall.yaml` +
   `deploy/usb/LEGGIMI.txt` (Ubuntu Server 24.04, installazione automatica,
   Webcam Manager come servizio, indirizzo mostrato sullo schermo,
   `webcam-manager.local`). **Mai provato su un PC vero**: l'utente lo farà su
   un PC a Lucca, poi lo porterà al Poggiolo. Ricordare: cancella il disco,
   esportare prima la configurazione da Windows.
2. **Display Elecrow CrowPanel 7" (ESP32-S3, 800x480 touch)**: firmware LVGL
   nativo che replica la pagina meteo leggendo `meteo.json`, tutto touch
   (riquadri → grafici 24h/7g/30g/12m, tabella ultimi giorni, Wi-Fi da
   schermo). L'utente NON vuole un'immagine statica. Va fatto da una sessione
   Claude sul PC collegato al pannello (la richiesta completa è stata
   preparata; esito non ancora noto).
3. Proposto e non ancora fatto: menu di collegamento "Webcam · Storico ·
   Meteo" tra le pagine pubblicate sul sito.
4. Da collegare se serve: lettura Davis WeatherLink Live / Raspberry
   (WeeWX, Cumulus) già scritta in `weatherhttp.go`.
