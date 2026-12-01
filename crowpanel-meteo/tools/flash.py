#!/usr/bin/env python3
"""Verifica il CrowPanel collegato via USB e carica il firmware meteo.

Uso:  python tools/flash.py                 primo caricamento (cancella anche la rete Wi-Fi salvata)
      python tools/flash.py --aggiorna      solo l'app: rete Wi-Fi e luminosità restano salvate
      python tools/flash.py COM5            porta indicata a mano (Windows; Linux: /dev/ttyUSB0)
Serve:  pip install esptool
"""
import os
import re
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
IMAGE = os.path.join(HERE, "..", "release", "meteo-crowpanel7-full.bin")
APP = os.path.join(HERE, "..", "release", "meteo-crowpanel7-app.bin")


def esptool(args, port):
    cmd = [sys.executable, "-m", "esptool"]
    if port:
        cmd += ["--port", port]
    cmd += args
    print("$", " ".join(cmd))
    p = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    print(p.stdout)
    if p.returncode != 0:
        sys.exit("esptool non riesce a parlare con la scheda: controlla il cavo USB e la porta "
                 "(se serve tieni premuto BOOT, premi RESET, rilascia BOOT).")
    return p.stdout


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    update = "--aggiorna" in sys.argv
    port = args[0] if args else None
    addr, image = ("0x10000", APP) if update else ("0x0", IMAGE)
    if not os.path.exists(image):
        sys.exit("Manca " + image)

    print("== 1. Verifica del modello ==")
    out = esptool(["--chip", "auto", "flash_id"], port)
    chip = re.search(r"Chip is (ESP32-\S+)", out)
    feat = re.search(r"Features: (.*)", out)
    size = re.search(r"Detected flash size: (\S+)", out)
    mac = re.search(r"MAC: (\S+)", out)
    port_used = re.search(r"Serial port (\S+)", out)
    print("Chip:      ", chip.group(1) if chip else "?")
    print("Funzioni:  ", feat.group(1) if feat else "?")
    print("Flash:     ", size.group(1) if size else "?")
    print("MAC:       ", mac.group(1) if mac else "?")
    if not chip or "ESP32-S3" not in chip.group(1):
        sys.exit("Questa scheda non è un ESP32-S3: non è il CrowPanel 7\". Mi fermo.")
    psram = feat and re.search(r"PSRAM (\d+)MB", feat.group(1))
    if psram and psram.group(1) != "8":
        print("ATTENZIONE: PSRAM %s MB (attesi 8 MB)." % psram.group(1))
    if size and size.group(1) != "4MB":
        print("ATTENZIONE: flash %s. Il CrowPanel 7\" DIS08070H ha 4 MB; il modello 'Advance' ha 16 MB e "
              "pin diversi per il touch." % size.group(1))
        if input("Continuo comunque? [s/N] ").strip().lower() != "s":
            sys.exit(1)
    if port_used:
        port = port or port_used.group(1)

    print("== 2. Caricamento del firmware ==")
    esptool(["--chip", "esp32s3", "--baud", "921600", "--before", "default_reset", "--after", "hard_reset",
             "write_flash", addr, image], port)

    print("== 3. Primi messaggi della scheda (15 s) ==")
    try:
        import serial
        s = serial.Serial()
        s.port, s.baudrate, s.timeout = port, 115200, 0.5
        s.dtr = s.rts = False  # non tenere la scheda in reset
        s.open()
        with s:
            t = time.time()
            while time.time() - t < 15:
                line = s.readline().decode(errors="replace").rstrip()
                if line:
                    print("  ", line)
    except Exception as e:  # il monitor è facoltativo
        print("(monitor seriale non disponibile: %s)" % e)
    print("Fatto." + ("" if update else " Sul display compare l'elenco delle reti Wi-Fi."))


if __name__ == "__main__":
    main()
