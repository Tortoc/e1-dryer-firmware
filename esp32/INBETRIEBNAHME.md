# WLAN-Modul in Betrieb nehmen – Checkliste

Reihenfolge so wählen, dass jeder Schritt einen Rückweg hat: Erst alles
**ohne Netz** mit dem ST-Link als Stromversorgung und Notweg (Teil A), dann
der Einbau mit eigener 5-V-Versorgung und Netz (Teil B). Hintergrund und
Pinbelegung: `README.md`.

Zeiten bei 115200 Baud (geschätzt): Backup lesen ~1–1,5 min, Installieren
~1 min, Backup komplett zurückspielen ~2–3 min.

## Vorbereitung

- [ ] Pinout des ESP32-S3-Zero im Waveshare-Wiki gegen die Tabelle in
      `README.md` prüfen (GPIO4/5/6/7, 5 V, GND). Bei Abweichung die GPIOs
      in `idf.py menuconfig` → „E1-WLAN-Modul“ anpassen.
- [ ] `sh esp32/test.sh` und `sh firmware/test.sh` grün.
- [ ] PC-Backup griffbereit: `hardware/backup/20261117-174824/flash.bin`.
- [x] Für Teil B: **fester** 5-V-Step-down (Mini560, 5 V gemessen).
      Ein einstellbarer (Mini-360) nur mit Multimeter, sonst liegen
      unbekannte Spannungen am ESP.
- [ ] Der ESP wird **nie gleichzeitig** über USB-C und den 5-V-Pin
      versorgt (5-V-Pin hängt laut Schaltplan-Auswertung von
      deepbluembedded.com ohne Diode an VBUS).

## Teil A – ohne Netz, ST-Link als Versorgung und Notweg

### A1 ESP allein am PC

- [x] Nur USB-C am PC, nichts am E1. Flashen (schreibt auch den
      ESP-Bootloader mit OTA-Rückfall, geht nur per USB):
      `. ~/esp/esp-idf/export.sh && cd esp32 && idf.py -B build/esp -p /dev/serial/by-id/usb-Espressif_USB_JTAG_serial_debug_unit_*-if00 flash monitor`
      (`ttyACMx`-Nummer wechselt; hier ist `ttyACM0` ein Headset).
      Erledigt 2026-12-06: v0.17.3, Hotspot aktiv, Log ohne Fehler.
- [x] Log: Start ohne Fehler, insbesondere kein „Partition bilder fehlt“.
- [x] Hotspot **E1-Trockner** erscheint, Seite öffnet sich (sonst
      http://192.168.4.1). WLAN einrichten, neue Adresse notieren; Seite
      unter der neuen Adresse erreichbar.
- [x] Oberfläche zeigt den Trockner als „nicht verbunden“ (erwartet).
      A1 erledigt 2026-12-06 (WLAN per DHCP, Seite und `/api/status` erreichbar).

### A2 Verdrahten (alles stromlos)

Bild: `hardware/esp32_anschluss_teil_a.png`; Lötpunkte am Modul:
`hardware/esp32_modul_markiert.png`.

- [ ] Netzstecker gezogen, ST-Link und ESP abgesteckt.
- [ ] ESP an Header-Pins 1 RST, 2 GND, 3 TX, 4 RX, 5 BOOT0 (Tabelle in
      `README.md`). TX/RX kreuzen: Header-TX → ESP-RX (GPIO5).
- [ ] ST-Link wie beim Backup (Pins 6 TCK, 7 GND, 8 DIO, 9 3V3), **ohne**
      sein RST-Kabel (Pin 1 gehört jetzt dem ESP).

### A3 Ruhezustand

- [ ] ST-Link einstecken (versorgt den STM32), dann ESP per USB-C,
      Monitor offen. Der Trockner startet normal (Originalfirmware).
      Ergebnis bestätigt den Pull-down an BOOT0.
- [ ] ESP per Reset-Taster neu starten, während der Trockner läuft: Der
      Trockner darf dabei **nicht** neu starten.

### A4 ROM-Bootloader und Lesen (ändert nichts am Trockner)

- [x] „Backup vom Trockner lesen“. Im Monitor:
      `ROM-Bootloader v3.1, ID 0x433` (Version kann abweichen), Fortschritt
      bis 100 %, danach „Fertig (Konsole antwortet nicht – z. B.
      Originalfirmware)“; der Trockner startet wieder normal.
- [x] „Backup herunterladen“ und vergleichen:
      `cmp e1_backup.bin hardware/backup/20261117-174824/flash.bin`
      → keine Ausgabe = identisch. Damit sind Verdrahtung, BOOT0/NRST und
      der Lesepfad bestätigt.

### A5 Eigene Firmware installieren

- [x] **Volle Variante** `firmware/build/arm-voll/e1_firmware.bin` hochladen
      („Hochladen“), dann „Installieren“. Ergebnis „Fertig“, angezeigte
      Version = `project(... VERSION …)` in `firmware/CMakeLists.txt`
      (Stand 2026-11-20: 0.17.1). Die volle Variante hat alle Sprachen
      intern; das SPI-Sprachpaket der kompakten Variante ließe sich mit
      angeschlossenem ESP nicht installieren (gleicher UART).
- [ ] Display (falls es mit 3,3 V vom ST-Link leuchtet, sonst in B3): Bild
      da, Ausrichtung und Farben richtig, Kontrast ohne Flimmern (neue
      Startsequenz nach Datenblatt). Einstellungen und
      Touch-Kalibrierung sind erhalten (liegen im SPI-Flash).
- [x] Oberfläche zeigt „verbunden“ und beide Kammern mit Messwerten.
      A4/A5 erledigt 2026-12-06 – abweichend vom Plan direkt im Einbau-
      Aufbau (Netz, ESP über Step-down, ohne ST-Link), siehe FORTSCHRITT.md.
- [ ] Befehle: Start ohne Box bzw. ohne gültige Messung wird mit Grund
      abgelehnt (`keine Box`, `Sensor`); Pause ohne Lauf → `Zustand`.

### A6 Notweg prüfen, solange der ST-Link noch steckt

- [ ] „Backup komplett zurückspielen“ (schreibt alle 512 KiB inklusive
      Chitu-Bootloader). Danach läuft die Originalfirmware.
- [ ] A5 wiederholen (eigene Firmware wieder drauf).

### A7 Wenn etwas schiefgeht

- **„keine Antwort vom ROM-Bootloader“:** TX/RX vertauscht? BOOT0- oder
  RST-Leitung lose? Im Zweifel ist der Header doch nicht USART1
  `PA9`/`PA10`. Am Trockner wurde nichts geändert.
- **Fehler beim Installieren/Zurückspielen:** Vorgang sofort wiederholen
  (der ROM-Bootloader ist immer erreichbar, egal was im Flash steht).
- **ESP kommt gar nicht mehr an den STM32:** Notweg mit dem ST-Link
  (`hardware/backup_tools/README.md`, BOOT0-Brücke): vorher das
  **BOOT0-Kabel des ESP abziehen**, sonst schließt die Brücke nach 3,3 V den
  ESP-Ausgang kurz. Dann `wiederherstellen.sh` bzw.
  `flashen.sh firmware-voll` (kompakt: `flashen.sh firmware`).

## Teil B – Einbau mit eigener Versorgung und Netz

### B1 Versorgung umstellen (stromlos)

Bild: `hardware/esp32_anschluss_teil_b.png`. Polarität der grünen Klemme
am vorhandenen Kabel ablesen (rot = +12 V, schwarz = GND).
Step-down: `hardware/step_down_markiert.png` (IN/OUT laut Rückseite).
Orientierung: Das EN-Loch liegt an der Eingangsseite neben IN−. Ausgang
5 V gemessen (2026-12-06); Ersatzteile vorher messen (Mini560 gibt es mit
3,3/5/9/12 V).

- [ ] ST-Link abziehen (oder nur sein 3V3-Kabel), ESP vom USB trennen.
- [ ] Fester 5-V-Step-down an der grünen 12-V-Klemme, 5 V an den 5-V-Pin des
      ESP, GND gemeinsam.

### B2 Heizung im ROM-Bootloader aus? (einmalig, unter Aufsicht)

Im ROM-Bootloader sind `PB8`/`PB9` hochohmig. Da die Heizung mit Pegel 1
an ist, sollte hochohmig „aus“ sein – geprüft wird es hier ohne Multimeter
über die Temperatur:

- [ ] Netz an, Kammern leer und abgekühlt, Temperaturen beider Kammern in
      der Oberfläche notieren.
- [ ] „Backup vom Trockner lesen“ (Trockner ~1–1,5 min im ROM-Bootloader).
- [ ] Danach Temperaturen erneut ablesen: **kein Anstieg** (mehr als ~1 °C
      wäre ein Warnsignal → Netz ziehen, nicht weiter flashen, Ansteuerung
      der MOC3063 messen).

### B3 Gerätetest mit der aktuellen Firmware (volle Variante)

Ausführlicher Messplan für Regler- und Schutzwerte: `firmware/README.md`
(„Regler- und Schutzwerte am Gerät ermitteln“).

- [ ] Display-Startsequenz: Bild, Ausrichtung, Farben, Kontrast.
- [ ] Sollwert-Rampe 5 °C/min beim Start, kein Überschwingen; nach Pause
      und Fortsetzen sanfter Wiederanlauf.
- [ ] Box-Schalter wirken sofort nach dem Start (ab 0.17.6, ohne Box kein
      Start); Box abnehmen während eines Laufs → Lauf endet, Meldung
      „Nicht erkannt …“.
- [ ] Kammerlüfter laufen nach Trocknungsende mindestens 1 min gedrosselt
      (50 %) nach und bis die Kammer auf 40 °C abgekühlt ist; Kühlkörper-
      Lüfter 5 min, und solange eine Kammer über 40 °C ist.
- [ ] Sensorrauschen: Während einer Trocknung mehrmals „Diagnose“ bzw.
      Konsole `diag` ansehen – die Rohbytes müssen sich laufend ändern,
      sonst löst die Festhänge-Erkennung (2 min) fälschlich aus.
- [ ] Heiztakt (nicht netzsynchron): Heizleistung bei kleinen Sollwerten
      plausibel, Heizung zündet zuverlässig.
- [ ] Sprachen: Auswahl zeigt 14 Sprachen; Chinesisch, Japanisch,
      Koreanisch auf dem Display lesbar (Schriftgröße, Schärfe).
- [ ] Update-Hinweis (System → Firmware-Update) nennt `update.GZH`
      (Chitu-Bootloader) bzw. `E1_FW.BIN` (eigener Bootloader).
- [ ] LEDs (Zuordnung offen, siehe `hardware/PINBELEGUNG.md`).
- [ ] Start/Pause/Stopp über Weboberfläche und MQTT/Home Assistant;
      Statusabfragen halten den Konsolen-Testmodus nicht offen.

### B4 ESP-Update über WLAN

- [ ] Unter Einstellungen (Zahnrad) → „Firmware“ → WLAN-Modul `build/esp/e1_wlan.bin` hochladen.
      Der ESP startet neu, der Trockner läuft dabei ungestört weiter. Im
      Monitor (falls USB noch steckt): „neue Firmware bestätigt“.
- [ ] Rückfall (nur solange USB-C erreichbar ist, optional): eine Firmware
      hochladen, die kein WLAN aufbaut (z. B. mit absichtlich falscher
      Hotspot-Konfiguration) → nach ~2 min startet die alte Firmware wieder.

Ergebnisse jeweils in `FORTSCHRITT.md` festhalten und offene Punkte in
`STATUS.md` nachziehen.
