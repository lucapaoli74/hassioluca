# Display meteo touch — Elecrow CrowPanel 7" (ESP32-S3)

Il firmware trasforma il CrowPanel 7" (800×480, touch GT911, PSRAM 8 MB) in una copia navigabile di
<https://www.campingpoggiolo.it/meteo.html>: ogni 60 secondi scarica `meteo.json` in HTTPS e mostra i dati
della stazione Ecowitt WS90 del Camping Il Poggiolo.

![Schermata principale](docs/01_principale.png)

## Cosa c'è sullo schermo

| Schermata | Come ci si arriva |
|---|---|
| **Principale**: sfondo a gradiente del colore del tempo, icona animata, temperatura grande, min ▼ / max ▲ con l'ora, orologio, un riquadro per ogni voce di `fields` | all'accensione |
| **Ultimi giorni**: tabella degli ultimi 7 giorni (min, max, pioggia, raffica max) | scorri a sinistra, oppure tocca "Ultimi giorni ›" |
| **Grafico** della grandezza, con 24 ore / 7 giorni / 30 giorni / 12 mesi; tocca il grafico per leggere valore e ora | tocca un riquadro; ← per tornare |
| **Impostazioni**: rete Wi-Fi, luminosità giorno/notte, info | pulsante ⚙ |
| **Rete Wi-Fi**: elenco delle reti trovate, password con tastiera a schermo | al primo avvio, oppure ⚙ → Cambia rete |

| | |
|---|---|
| ![Ultimi giorni](docs/02_ultimi_giorni.png) | ![Grafico 24 ore](docs/04_temperatura_24h_tocco.png) |
| ![30 giorni](docs/06_temperatura_30g.png) | ![Vento](docs/08_vento_24h.png) |
| ![Impostazioni](docs/14_impostazioni.png) | ![Wi-Fi](docs/15_wifi_elenco.png) |
| ![Sole](docs/20_cond_sun.png) | ![Temporale](docs/24_cond_storm.png) |

Gli screenshot vengono dal simulatore su PC (cartella `sim/`), che usa lo stesso codice
dell'interfaccia e un `meteo.json` reale.

### Dettagli

* **Pallino in alto**: verde "live HH:MM" (ora dell'ultima misura), arancione se la misura ha più di
  30 minuti, rosso "nessuna rete" se il Wi-Fi è assente o tre download di fila sono falliti. Se un download
  fallisce restano gli ultimi dati e il firmware riprova dopo 15 s.
* **Grafici**:
  * temperatura: linea nelle 24 ore e nei 7 giorni; minima e massima con l'area colorata tra le due
    nei 30 giorni e nei 12 mesi (minima e massima assolute del mese);
  * vento: vento e raffica nelle 24 ore e nei 7 giorni; raffica massima per giorno o per mese;
  * pioggia: barre per ora (`rain24`), per giorno e per mese;
  * pressione e radiazione: solo 24 ore e 7 giorni, perché `days` non contiene questi dati.
* **Luminosità**: dalle 22 alle 7 usa il livello "notte" (predefinito 15 %). Un tocco riaccende lo schermo
  al livello "giorno" per un minuto; quel primo tocco non preme pulsanti.
* **Ora**: NTP con fuso Europe/Rome e cambio automatico dell'ora legale.
* **Wi-Fi**: nome e password si salvano nella memoria interna (NVS) solo dopo una connessione riuscita.
  Nel codice non c'è nessuna password.
* **HTTPS**: il certificato del sito viene verificato. Il firmware contiene le radici che Cloudflare usa
  (Google Trust Services, Let's Encrypt, SSL.com, DigiCert, USERTrust), vedi `include/root_ca.h`.

## Hardware

Configurazione presa dagli esempi ufficiali Elecrow per il 7.0" (`Elecrow-RD/CrowPanel-ESP32-Display-Course-File`):
bus RGB565 a 15 MHz, retroilluminazione PWM sul GPIO 2, GT911 su I2C (SDA 19, SCL 20).
Il firmware riconosce da solo la revisione V3.0, in cui il reset del touch passa dall'expander PCA9557,
e prova il GT911 sia all'indirizzo 0x5D sia a 0x14.
Funziona sul modello DIS08070H (ESP32-S3-WROOM-1-N4R8). **Non** è adatto al "CrowPanel Advance 7"", che ha pin diversi.

## Caricare il firmware

### Metodo 1: file già pronto (basta Python)

```bash
pip install esptool
```

```bash
python tools/flash.py
```

Lo script:

1. legge chip, flash e PSRAM con esptool (si aspetta ESP32-S3, flash 4 MB, PSRAM 8 MB);
2. scrive `release/meteo-crowpanel7-full.bin` all'indirizzo 0x0. È un'immagine completa: cancella
   anche la rete Wi-Fi salvata;
3. mostra i primi messaggi della seriale.

Per indicare la porta: `python tools/flash.py COM5` (Windows) o `python tools/flash.py /dev/ttyUSB0` (Linux).

Senza lo script:

```bash
python -m esptool --chip esp32s3 --baud 921600 write_flash 0x0 release/meteo-crowpanel7-full.bin
```

Se esptool non si collega: tieni premuto **BOOT**, premi e rilascia **RESET**, rilascia **BOOT** e riprova.

### Metodo 2: compilare con PlatformIO

```bash
pio run -t upload
```

```bash
pio device monitor
```

## Aggiornare il firmware in futuro

1. Modifica il codice in `src/` (per esempio colori in `ui_common.cpp`, schermata principale in
   `ui_main.cpp`, grafici in `ui_chart.cpp`). Se cambi qualcosa di visibile alza `FW_VERSION` in `src/ui_common.h`.
2. Collega il pannello via USB e lancia `pio run -t upload`.
   Oppure copia `.pio/build/crowpanel7/firmware.bin` in `release/meteo-crowpanel7-app.bin` e lancia
   `python tools/flash.py --aggiorna`.

Entrambi i metodi scrivono solo l'app (indirizzo 0x10000): **rete Wi-Fi e luminosità restano salvate**.
Il file completo `meteo-crowpanel7-full.bin` invece riparte da zero e chiede di nuovo la rete.
Per rigenerarlo (per esempio da dare a qualcun altro) usa il comando `merge_bin` qui sotto.
Se il sito aggiunge nuove voci a `fields`, i riquadri compaiono da soli senza aggiornare il firmware.
Se il sito cambia indirizzo, modifica `METEO_URL` in `src/weather.h`.

```bash
B=.pio/build/crowpanel7
```

```bash
python -m esptool --chip esp32s3 merge_bin -o release/meteo-crowpanel7-full.bin --flash_mode keep --flash_freq keep --flash_size 4MB 0x0 $B/bootloader.bin 0x8000 $B/partitions.bin 0xe000 ~/.platformio/packages/framework-arduinoespressif32/tools/partitions/boot_app0.bin 0x10000 $B/firmware.bin
```

### Simulatore su PC (Linux)

Per provare la grafica senza il pannello, dopo un `pio run` che scarica le librerie:

```bash
cd sim && make -j8
```

```bash
./sim meteo.json /tmp/shots
```

Crea gli screenshot in formato PPM.

## Struttura

| File | Contenuto |
|---|---|
| `src/board.cpp` | display RGB (LovyanGFX), touch GT911, retroilluminazione, driver LVGL |
| `src/weather.cpp` | task di download HTTPS ogni 60 s, buffer in PSRAM |
| `src/weather_parse.cpp` | parsing di `meteo.json` con ArduinoJson (memoria in PSRAM) |
| `src/ui_main.cpp` | schermata principale e tabella "Ultimi giorni" |
| `src/ui_chart.cpp` | grafici con lettura al tocco |
| `src/ui_icon.cpp` | icona meteo animata |
| `src/ui_settings.cpp` | impostazioni e scelta della rete Wi-Fi |
| `src/main.cpp` | avvio, Wi-Fi, NTP, luminosità |
| `tools/gen_fonts.sh` | rigenera i font (Montserrat con accenti + icone Font Awesome) |
