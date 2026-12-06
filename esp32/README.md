# WLAN-Modul (ESP32-S3)

Stand 2026-12-06: **im Gerät eingebaut und in Betrieb** (über Step-down am
12-V-Netzteil). Umgesetzt: STM32-Konsolenbefehle mit Host-Tests; ESP-IDF-Projekt
mit UART-Brücke (Status alle 0,5 s, Befehle, Ereignisse), WLAN-Einrichtung
über eigenen Hotspot (Captive Portal, Netzsuche), Weboberfläche im Stil des
Displays, MQTT mit Home-Assistant-Discovery, OTA des ESP und
**Firmware-Update des E1 nur über UART** (ROM-Bootloader, siehe unten) –
für beide Firmware-Varianten (kompakt/voll) und den eigenen Bootloader,
dazu Backup und Rückspielen des kompletten STM32-Flashs. ESP-Firmware
≈ 1,0 MB, App-Slot 1,25 MB. Die USB-Stick-Nachbildung (frühere Phase 2) ist
verworfen (Nutzerentscheidung 2026-11-17), Stand im Git unter `v0.9.0`.

Einbau und Inbetriebnahme Schritt für Schritt: Wiki-Seite
[WiFi module](https://github.com/Tortoc/e1-dryer-firmware/wiki/WiFi-Module).

## Bauen und Flashen

* `sh esp32/test.sh`: Host-Test des Protokolls (`test/test_protokoll.c`) und
  Build mit ESP-IDF 5.5 (`~/esp/esp-idf` oder `IDF_PATH`), Ausgabe in
  `esp32/build/esp/`.
* Erstes Flashen per USB-C:
  `. ~/esp/esp-idf/export.sh && cd esp32 && idf.py -B build/esp -p /dev/ttyACM0 flash monitor`.
  Danach Updates über die Weboberfläche (OTA, `build/esp/e1_wlan.bin`).
  Rückfall (2026-11-20): Eine neue Firmware gilt erst als gut, wenn das
  Modul binnen 2 min wieder erreichbar ist (WLAN oder Hotspot); sonst oder
  nach einem Absturz startet der ESP wieder die alte. Dafür braucht der
  ESP-Bootloader `CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE` – er wird nur per
  USB-C geschrieben (`idf.py … flash`), also bei der Erstinstallation.
* **Einrichtung (Nutzerwunsch):** Beim ersten Start öffnet der ESP den
  Hotspot **E1-Trockner** (Passwort `e1-einrichten`, änderbar in
  `idf.py menuconfig` → „E1-WLAN-Modul“). Handy/PC verbinden → die Seite
  öffnet sich als Captive Portal (sonst http://192.168.4.1) → „Netze suchen“,
  Netz wählen, Passwort, „Verbinden“. Gespeichert wird erst nach
  erfolgreicher Verbindung; die neue Adresse wird angezeigt, der Hotspot geht
  2 min später aus. Ist das gespeicherte WLAN **beim Start** 30 s nicht
  erreichbar, öffnet sich der Hotspot wieder (bis zur nächsten Verbindung);
  bricht die Verbindung später ab, versucht das Modul es nur weiter.
* Code: `main/e1_protokoll.c` (hostgetestet), `e1_link.c`
  (UART-Task), `e1_wlan.c` (Hotspot, DNS-Captive-Portal, Netzsuche),
  `e1_web.c` + `web/index.html`, `e1_mqtt.c`, `e1_an3155.c` (ROM-Bootloader-
  Protokoll, hostgetestet gegen einen nachgebildeten Bootloader), `e1_stm32.c`,
  `e1_einstellungen.c` (NVS). Pins/Baudrate in `main/Kconfig.projbuild`.
* Weboberfläche: eigene schlanke Seite im Stil des Displays (Farben aus
  `firmware/ui/e1_ui.c`, Montserrat als Teilmenge `web/montserrat.woff2`,
  erzeugt mit `web/schrift_erzeugen.py`, SIL OFL). **Keine Anmeldung**
  (Nutzerentscheidung): nur im eigenen Netz betreiben. Startseite nur die
  beiden Boxen (ohne Scrollen), oben rechts Trockner-Verbindung, WLAN-Zustand
  und IP-Adresse; Zahnrad oben rechts → Einstellungen als
  Modal über der Startseite, Seitenleiste WLAN, Home Assistant, Sprache,
  System (Silent, Box-Erkennung, Display aus, °C/°F wie am Display), Firmware
  (WLAN-Modul, Trockner, Backup, Bootloader); auf schmalen Bildschirmen nur
  Symbole wie am Display. Adresse `#einstellungen/<seite>`, Esc/×/Klick
  daneben schließt. Status alle 0,5 s. Fortschrittsbalken je Abschnitt
  (Firmware, Backup, Bootloader, WLAN-Modul): beim Hochladen der
  Übertragungsfortschritt des Browsers, beim Installieren/Lesen der des
  Moduls, danach Ergebnis bzw. Fehler.
  Texte in den 14 Sprachen des Displays (JSON-Block `texte` in
  `index.html`); die Seite folgt der Display-Sprache, die Auswahl unter
  „Sprache“ stellt beide um (ohne Trockner nur die Seite, gemerkt im
  Browser). Fehlergründe des Moduls/Trockners bleiben deutsch.
  Je Box eine Preset-Auswahl (Filament-Presets wie am Display) über
  Solltemperatur und Dauer; startet mit der Vorgabe des Trockners und
  übernimmt sie, wenn sie sich dort ändert. Temperaturen in der Einheit des
  Trockners (°C/°F). `test/test_web.py` (in `test.sh`) prüft
  Vollständigkeit, Platzhalter und Presets gegen die Firmware.

Ziel: Den E1 per WLAN bedienen und überwachen und die eigene Firmware ohne
ST-Link aktualisieren. Die Sicherheitslogik (Rampe, Übertemperatur,
Sensor-Timeout, Box-Erkennung) bleibt vollständig auf dem STM32. Der ESP
sendet nur Befehle, die auch am Display möglich sind.

## Hardware

* **Modul:** Waveshare ESP32-S3-Zero (ESP32-S3FH4R2, 4 MB Flash, 2 MB PSRAM,
  USB-OTG), Version mit vorgelöteter Stiftleiste (Amazon B0CHYKTM26).
* **Versorgung:** Step-down 12 V → 5 V (z. B. Mini-360 oder fester
  5-V-Buck) an der grünen 12-V-Klemme, 5 V an den 5-V-Pin des Moduls. Nicht
  aus dem 3,3-V-Regler der Hauptplatine (AMS1117): Der ESP zieht Spitzen
  über 300 mA.
* **Verbindung zum Debug-Header** (Pin 1 = Seite Display-Flachstecker):

  | Header-Pin | Signal | ESP32-S3-Zero (vorläufig) | Richtung / Art |
  |---|---|---|---|
  | 1 | `RST` (NRST) | GPIO7 | ESP → STM32, **Open-Drain** (nur auf GND ziehen) |
  | 2 | `GND` | GND | gemeinsame Masse |
  | 3 | `TX` (PA9, USART1) | GPIO5 (RX) | STM32 → ESP |
  | 4 | `RX` (PA10, USART1) | GPIO4 (TX) | ESP → STM32 |
  | 5 | `BOOT0` | GPIO6 | ESP → STM32, Push-Pull, Ruhe = 0 |

  Die GPIO-Nummern sind ein Vorschlag (keine Strapping-Pins 0/3/45/46, nicht
  die RGB-LED). Vor dem Löten gegen das Pinout im Waveshare-Wiki prüfen.
  Der ST-Link kann parallel bleiben (Pins 6–9 und GND an Pin 7); sein
  RST-Kabel entfällt, es ist beim Klon ohnehin wirkungslos.
* **Pegel:** beide Seiten 3,3 V, keine Pegelwandler nötig.
* **Zu prüfen:** BOOT0 hat auf der Platine einen Pull-down (sonst startet
  der ROM-Bootloader, solange der ESP noch bootet). Mit der Drahtbrücke
  Pin 5 → 3,3 V startete am 2026-11-17 der ROM-Bootloader, ohne Brücke die
  Firmware – das spricht für einen Pull-down.

## Phase 1: Bedienen und Überwachen (UART)

STM32-Seite (`firmware/app/e1_konsole.c`, USART1 115200 8N1, besteht schon):

* **Umgesetzt (2026-11-17, Test `test_konsole_maschine`):** Befehle mit
  denselben Prüfungen wie die Oberfläche (Box, gültige Messung, Grenzen):
  `start 1|2 <°C> <min>`, `pause 1|2`, `weiter 1|2`, `stopp 1|2`,
  `quittieren 1|2`. Antwort `ok` oder `Fehler: <Grund>` (`keine Box`,
  `Sensor`, `Parameter`, `Zustand`, `Diagnose-Seite offen`, Syntax;
  `Empfangsfehler`, wenn beim Empfang Zeichen verloren gingen – die Zeile
  wurde dann nicht ausgeführt).
* `st` → eine Zeile je Kammer:
  `@S1 z=trocknen f=0 soll=5500 ist=4210 rf=1830 rest=7260 p=420 l=100 box=1 kl=1`
  (`z` Zustand, `f` Fehlercode, Temperatur/Feuchte in 1/100 oder `-`, `rest`
  in s, `p` Heizleistung in Promille, `l` Lüfter in %, `kl` Kühlkörper-Lüfter).
  Davor eine Gerätezeile
  `@G sp=de si=0 be=1 da=0 fa=0 v1=5000,360 v2=5000,360`: Display-Sprache
  (ab 0.19.0), ab 0.20.0 auch Silent, Box-Erkennung, Display aus (min),
  Fahrenheit und die Vorgabe je Box (Soll in 1/100 °C, Dauer in min).
* Einstellungen der Seite System (ab 0.20.0): `einstellung` →
  `Einstellungen: silent=0 box=1 display=0 einheit=c`,
  `einstellung silent|box 0|1`, `einstellung display 0|1|5|10|30`,
  `einstellung einheit c|f` → `ok` bzw. `Fehler: …`. Web-API:
  `POST /api/einstellung {"name":"silent","wert":"1"}`, `/api/status`
  meldet `geraet` (`null` bei älterer Firmware). Ein Start per Konsole
  (Weboberfläche, MQTT) merkt die Werte wie am Display als Vorgabe der Box.
* Sprache (ab 0.19.0): `sprachen` → `Sprachen: de en fr …` (wählbare
  Kürzel), `sprache <kürzel>` → `ok` bzw. `Fehler: Sprache nicht verfuegbar`.
  Web-API: `GET /api/sprachen`, `POST /api/sprache {"sprache":"fr"}`,
  `/api/status` meldet `sprache`.
* Die Konsole schickt Echo und Prompt `> ` mit; der ESP wertet nur Zeilen
  mit `@`, `ok` und `Fehler:` aus.
* **Ereigniszeilen von selbst (2026-11-18, Test `test_konsole_ereignisse`):**
  `@E1 start`, `@E1 fertig`, `@E1 fehler f=<Code>`, `@E1 box` (Lauf durch
  Abnehmen der Box beendet); nie mitten in eine halb empfangene
  Eingabezeile. Der ESP wertet sie in jeder gelesenen Zeile aus (auch
  zwischen zwei Abfragen, statt sie zu verwerfen) und sendet sie per MQTT
  an `e1/<id>/box<k>/ereignis` (`{"event_type":"fertig"}`, nicht
  gespeichert) – in Home Assistant eine Event-Entität „Box k Ereignis“ für
  Automationen/Benachrichtigungen. Abfrage per `st` bleibt.
* Ein USB-UART-Adapter am PC und der ESP gehen nicht gleichzeitig.

ESP-Seite (ESP-IDF): Weboberfläche (Status, Start/Stopp, Vorgaben) und
MQTT mit Home-Assistant-Discovery. Updates des ESP selbst per WLAN (OTA).
Diagnose: `GET /api/e1/konsole` zeigt die letzten ~1,5 KB der
Konsolenleitung als Text (gesendete Zeilen mit `>> `, Steuerzeichen als
`\xNN`), z. B. das Echo des E1 bei Empfangsfehlern.

## ~~Phase 2: USB-Stick-Nachbildung~~ (verworfen)

Update nur über UART (Nutzerentscheidung 2026-11-17): Der USB-C-Port des
Trockners bleibt frei, der Weg hängt nicht vom Chitu-Bootloader ab und dient
zugleich als Notweg. Für Endnutzer ohne WLAN-Modul bleibt `update.GZH` per
USB-Stick (`firmware/werkzeuge/gzh_packen.py`, jetzt mit Schlüssel je Build).

## Update über den ROM-Bootloader (UART, AN3155) – umgesetzt

**Umgesetzt (`main/e1_an3155.c`, `main/e1_stm32.c`, ungetestet am Gerät):**
Weboberfläche → Einstellungen (Zahnrad) → „Firmware“ → Trockner: `e1_firmware.bin` (aus
`firmware/build/arm-boot/` = kompakt oder `firmware/build/arm-voll/` = alle
Sprachen samt CJK, beide für `0x08008000`, höchstens 480 KiB) hochladen (Prüfung
Vektortabelle/Größe) → „Installieren“ löscht und schreibt nur die
Anwendungssektoren ab `0x08008000` (Chitu-Bootloader bleibt), vergleicht
alles, startet neu und liest die Version. „Backup lesen“ holt den kompletten
Flash (512 KiB) ins Modul, herunterladbar als `e1_backup.bin`; ein Backup
(auch das vom ST-Link, `hardware/backup/…/flash.bin`) lässt sich hochladen und
komplett zurückspielen (= Originalfirmware). Mit Konsolenverbindung wird eine
laufende Trocknung nicht unterbrochen; ohne (kaputte/fremde Firmware) bleibt
der Weg offen. Partition `bilder`: 0x00000 Firmware, 0x80000 Backup.

Ablauf im Detail:

Für den Notfall und für Backups – kann den kompletten Flash lesen und
schreiben, unabhängig vom Chitu-Bootloader und vom Flash-Inhalt.

1. BOOT0 = 1, NRST kurz auf GND → STM32 startet den ROM-Bootloader
   (am 2026-11-17 per Brücke bestätigt: PC `0x1fff16ee`).
2. UART auf **8E1** umschalten, `0x7F` senden, ACK `0x79`; `Get ID` muss
   `0x433` liefern, sonst abbrechen.
3. Lesen (`Read Memory`) für Backup, Schreiben nur der Anwendungssektoren 2–5
   (`Extended Erase` gezielt), 256-Byte-Blöcke, danach vollständiges
   Zurücklesen und Vergleich.
4. BOOT0 = 0, NRST-Puls → normaler Start.

Geschwindigkeit (ab 0.17.7, am Gerät gemessen, volle Variante 282 KB):

* Schreiben mit `CONFIG_E1_FLASH_BAUD` (Standard 460800; der ROM-Bootloader
  erkennt die Baudrate am ersten `0x7F`). Schlägt ein Durchgang fehl, folgt
  sofort einer mit 115200 Baud und Vergleich. Backups liest das Modul immer
  mit 115200 Baud: `Read Memory` hat keine Prüfsumme.
* Eigene Firmware (gültiger Kennblock) wird nicht zurückgelesen: Nach dem
  Start rechnet sie auf `bild` selbst die CRC-32 über ihr Abbild
  (`Bild: ok <Länge> <CRC>`), das Modul vergleicht mit dem Kennblock der
  Datei. Falsche CRC oder keine Antwort (z. B. Firmware vor 0.17.7) →
  erneut mit 115200 Baud schreiben und vollständig vergleichen.
* Dauer: eigene Firmware ~19 s (vorher ~71 s), Datei ohne Kennblock mit
  Vergleich bei 460800 Baud ~27 s, Rückfallweg ~90 s.

* Heizung: Im ROM-Bootloader sind `PB8`/`PB9` hochohmig. Vor dem ersten
  Einsatz am Netz die Ansteuerung der MOC3063 prüfen (siehe
  `hardware/PINBELEGUNG.md`: hochohmig muss „aus“ bedeuten).
* Option Bytes, Lese-/Schreibschutz werden nie angefasst (wie in den
  Backup-Werkzeugen).

## Reihenfolge

1. ~~Phase 1 (STM32-Befehle, ESP-Firmware mit Weboberfläche und MQTT)~~ und
   ~~Update über den ROM-Bootloader~~: umgesetzt, nur auf dem Host getestet.
2. Modul beschaffen (bestellt), fester 5-V-Step-down für den Einbau.
3. Inbetriebnahme (Wiki-Seite „WiFi module“): erst ohne Netz mit ST-Link als
   Notweg, dann Einbau, Heizungsprüfung im ROM-Bootloader und Gerätetest.

Hinweis Sprachen: Das SPI-Sprachpaket der kompakten Variante wird über
denselben Debug-UART installiert (`firmware/ressourcen/installiere_sprachen.py`),
den das Modul belegt; der ESP leitet das nicht weiter. Mit WLAN-Modul daher
die **volle Variante** (`firmware/build/arm-voll/e1_firmware.bin`, alle 14
Sprachen intern) installieren.

## Entscheidungen (Nutzer, 2026-11-17)

* **Oberfläche: beides** – eigene Weboberfläche auf dem ESP und MQTT mit
  Home-Assistant-Discovery (MQTT optional, abschaltbar).
* **Start per WLAN: immer erlaubt**, ohne Freigabe am Gerät. Die
  Schutzfunktionen des STM32 (Rampe, Übertemperatur, Sensor-Timeout,
  Box-Erkennung, Dauergrenze) gelten unverändert.
* **Werkzeugkette: ESP-IDF 5.5** (neue Abhängigkeit; nur mitgelieferte
  Komponenten: UART, HTTP-Server, MQTT, cJSON, OTA/`app_update`).
* **Firmware-Update des E1 nur über UART** (ROM-Bootloader), keine
  USB-Stick-Nachbildung.
* **2026-11-18, nach Review bewusst so belassen:** keine Anmeldung, kein
  CSRF-Schutz (eine fremde Webseite im Browser eines Geräts im selben Netz
  kann Befehle und Firmware-Uploads auslösen), festes Hotspot-Passwort aus
  dem Repo. Das Modul gehört nur in ein vertrauenswürdiges Netz.
* MQTT: gespeicherte (retained) Befehle werden ignoriert, damit z. B. ein
  versehentlich gespeichertes `start` nicht nach jedem Neustart greift.
