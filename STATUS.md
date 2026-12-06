# Status

Ausführliches Protokoll: `FORTSCHRITT.md`. Hardware: `hardware/README.md`.

## Aktueller Stand (2026-11-20)

* Ziel: eigene, quelloffene Firmware für den Chitu E1 (Trockner mit 2 Kammern).
* Originalfirmware 1.2.0 offline analysiert (Ghidra, QEMU-Tests,
  `sh rekonstruktion/test_all.sh`); Kern von Sensor, Regler, Ausgängen,
  Start/Stopp/Pause verstanden.
* Gerät vorhanden und geöffnet; Platinen fotografiert und ausgewertet.
  Debug-Header (`RST GND TX RX BOOT0 TCK GND DIO 3V3`) gefunden, Anschlussplan
  `hardware/st-link_anschluss.png`.
* **Flash-Backup erledigt (2026-11-17)**: STM32F401xE, 512 KiB, RDP Level 0,
  kein Schreibschutz; Abzug 2x identisch unter `hardware/backup/20261117-174824/`
  (gitignored, Kopie an zweitem Ort vorhanden). Bootloader identisch mit der
  Community-Referenz (alle GZH-Merkmale, App ab 0x08008000); installierte
  App = v1.1.8 (100 % byte-gleich mit der 1.1.8-Payload, `auswerten.sh`).
  Kein Multimeter verfügbar.
* Backup-Werkzeug (`hardware/backup_tools/README.md`): Der RST-Pin des
  ST-Link-Klons zieht NRST nicht → `E1_RESET_MANUELL=1` + Taster RST1.
  Pin-Hypothesen + Verifikationsplan: `hardware/PINBELEGUNG.md`.
* Ältere Updates 1.1.5/1.1.8 vorhanden (1.1.8 = Community-Basis). Vergleich
  1.1.5 ↔ 1.1.8 ↔ 1.2.0: Steuerung in allen identisch; geändert nur
  SPI-Flash-Layout, Oberfläche, UART-Empfang (ab 1.1.8), Einstellungsliste
  (`analysis/versionsvergleich/README.md`).
* Eigene Firmware (`firmware/`, Stand 2026-11-16): hardwareunabhängiger Kern
  (Regler, Schutzlogik, Kammer-Ablauf, Sensor-Umrechnung, Heiztakt) mit
  Host-Tests, dazu Plattformschicht STM32F401 (ST LL + CMSIS) und eine
  vollständige Gerätefirmware `e1_firmware` (Display, Touch, Sensoren,
  Heizung/Lüfter, Einstellungen im SPI-Flash, Watchdog,
  Silent, Touch-Kalibrierung; ohne USB-Update) und `e1_lebenszeichen` als
  erstes Testbild. Bis v0.7.4 am Gerät gelaufen (Display, Touch, SPI-Flash,
  Sensoren, Lüfter); v0.7.5 ff. nur im Simulator. Flash-Werkzeuge
  mit Backup-Pflicht (`firmware/werkzeuge/flashen.sh`, `wiederherstellen.sh`),
  Diagnose-Seite und serielle Konsole (Debug-Header TX/RX) für die
  Pinprüfung, `update.GZH`-Packer für den USB-Stick-
  Weg über den Original-Bootloader (Format bestätigt, Bootloader-Verhalten
  des Geräts noch nicht).
  Start in QEMU geprüft (direkt und hinter Ersatz-Bootloader).
  `sh firmware/test.sh` (vorher `git submodule update --init`; QEMU-Probe
  nur mit `qemu-system-arm`).

## Offene Aufgaben

1. Pinbelegung nach Verifikationsplan in `hardware/PINBELEGUNG.md`
   bestätigen. Bestätigt: Lüfter PB12/PB14 (Kammern, 1 = an), PB13
   (Kühlkörper); PB10 ohne Reaktion (Steckplatz unbestückt). Offen u. a.
   LED/EXT, OUT1/OUT2.
2. Remote `origin` = privates Repo. Öffentliches Repo
   github.com/Tortoc/e1-dryer-firmware angelegt (2026-12-06, vorerst privat,
   leer). Offen: Export (`sh firmware/werkzeuge/oeffentlich_exportieren.sh
   ZIEL --test`) pushen, Wiki (`wiki/`) ins Wiki-Repo pushen – das entsteht
   erst, wenn im Browser die erste Wiki-Seite angelegt ist; Wikis privater
   Repos brauchen ggf. ein bezahltes Konto. Danach öffentlich stellen. Für
   spätere Releases fehlt noch ein Weg, den Export fortzuschreiben (das
   Skript erzeugt immer ein neues Repo).
3. Multimeter beschaffen für Durchgangsmessungen (Liste in PINBELEGUNG.md).
4. Gerätetest nach `firmware/README.md` („Erster Gerätetest“): bis
   einschließlich Diagnose-Seite (Lüfter) und Sensoren erledigt 2026-11-17.
   **Auf dem Gerät läuft seit 2026-12-06 die eigene Firmware (volle
   Variante, aktuell 0.20.2, ESP 0.20.0)**, installiert per WLAN-Modul hinter dem Chitu-Bootloader;
   Gerät am Netz, ESP über Step-down eingebaut. Erstes Aufheizen
   (2026-12-06, Box 1 auf 50 °C) bestanden: Rampe 5 °C/min eingehalten,
   Überschwinger 1,1 °C, danach ± 0,3 °C bei 25–33 % Leistung; Box abheben
   bricht sofort ab; gedrosselter Kammerlüfter-Nachlauf läuft. Noch testen:
   höhere Solltemperaturen (bis 80 °C), Box 2, Kühlkörper-Lüfter 5 min, LEDs,
   neue Display-Startsequenz
   (Bild, Ausrichtung, Farben, Kontrast). Notweg per ST-Link: BOOT0-Brücke
   (Pin 5 → 3,3 V, Neustart), Brücke danach entfernen. Weitere Reihenfolge
   in `firmware/README.md`. Regler-/Schutzparameter am Gerät ermitteln
   (derzeit Platzhalter), Messplan in `firmware/README.md` („Regler- und
   Schutzwerte am Gerät ermitteln“); dabei prüfen, ob die Heizungen eine
   Thermosicherung haben.
5. Vor Veröffentlichung: `python3 -I firmware/werkzeuge/veroeffentlichung_pruefen.py`.
   `analysis/` und `rekonstruktion/` bleiben privat (Chitu-Ableitungen,
   nicht GPL). Prüfung ohne Befund (2026-12-06), alle Bilder mit Herkunft.

7. Eigener Bootloader (`firmware/boot/README.md`): fertig (Kennblock + CRC,
   prüfen/starten, Fehlerbildschirm, USB-Stick-Update mit `E1_FW.BIN`
   inkl. exFAT, Installation per ST-Link, ESP oder Installationsprogramm
   via `update.GZH`), QEMU ok, **am Gerät ungetestet** (USB und
   Flash-Schreiben nur am Gerät prüfbar). Reihenfolge am Gerät: erst per
   ESP/ST-Link (Notweg vorhanden), Installationsprogramm zuletzt.

8. UI-Sprachen DE, EN, FR, ES, IT, PT, TR, CS, PL, UK und EL umgesetzt;
   Auswahl und Speicherung im Simulator geprüft, am Gerät ungetestet.
   Griechisch nutzt DejaVu Sans; kleine Textschriften auf 2 bpp reduziert.
   Startlogo auf A4 mit streifenweiser Darstellung verkleinert (11.360 statt
   22.720 Byte Bilddaten); Simulator-Bild und Heap-Spitze geprüft.
   Chinesisch (vereinfacht), Japanisch, Koreanisch (2026-11-20) nur in der
   vollen Variante (`build/arm-voll/`, alle Sprachen und CJK-Schriften
   intern, 281 KB); kompakte Variante (204 KB, ≈ 24 KB Reserve zur
   `update.GZH`-Grenze) für `update.GZH` unverändert ohne CJK.
   Im Simulator geprüft, am Gerät ungetestet. Übersetzungen (besonders CJK,
   maschinell) sollten von Muttersprachlern geprüft werden.
   Zusatztexte liegen beim Geräte-Build im externen SPI-Sprachpaket; Deutsch
   und Englisch bleiben intern. Zwei Plätze mit Leerprüfung, CRC und Commit;
   Installation über Debug-UART, Details in `firmware/README.md`. SPI-Weg
   und Übertragung im Host-Simulator getestet, am Gerät ungetestet. Der
   Bereich ist im vorhandenen Backup nicht gesichert und nicht als frei
   bestätigt; unbekannte Daten werden nicht automatisch überschrieben.

   Offen: Darstellung und Lesbarkeit der CJK-Schriften am echten Display
   prüfen; SPI-Bereich und Übertragungsweg des Sprachpakets am Gerät nicht
   bestätigt. Traditionelles Chinesisch bei Bedarf später als weitere
   Sprache (volle Variante).

9. Review-Befunde (Review 2026-11-18, Datei inzwischen gelöscht) umgesetzt außer
   1 (SWD-Fenster, seit 0.17.6 erledigt: Fenster 0) und 11 (Heiztakt ohne
   Netzsynchronisierung, am Gerät prüfen). Am Gerät mitprüfen: Sensorrauschen
   für die Festhänge-Erkennung (Messplan Schritt 5 in `firmware/README.md`).

6. WLAN-Modul (ESP32-S3-Zero): gebaut und reviewt (`sh esp32/test.sh`, grün
   2026-11-20), am Gerät ungetestet. ESP bestellt, noch nicht da. Mit Modul
   die volle Variante installieren (SPI-Sprachpaket bräuchte den UART). Inbetriebnahme nach
   `esp32/INBETRIEBNAHME.md` (erst ohne Netz mit ST-Link als Notweg, dann
   Einbau; Heizungsprüfung im ROM-Bootloader über die Temperatur). Für den
   Einbau ist ein fester Step-down (Mini560) da; IN/OUT laut Rückseite,
   Ausgang 5 V gemessen (2026-12-06).
   Anschlussbilder: `hardware/esp32_anschluss_teil_a.png` / `_teil_b.png`,
   Lötpunkte: `esp32_modul_markiert.png`, `step_down_markiert.png`
   (2026-12-06).

## Entscheidungen

* Eigene Firmware statt 1:1-Nachbau: Original hat keine Sensorfehler-,
  Übertemperatur- oder Thermal-Runaway-Erkennung; Watchdog überwacht den
  Regel-Task nicht.
* Entwicklung über SWD, USB-Stick-Update später als Installationsweg für
  Endnutzer (Update-Auslöser liegt in der App; Rückweg sonst unsicher).
* Repo ohne Chitu-Originale, entschlüsselte Payload, Pseudocode,
  Ghidra-Projekte und gerenderte Originalbilder (`.gitignore`).
* Flash-Auslesen mit 3,3 V vom ST-Link (ohne 12 V/Netz), „connect under reset“.
  Verkabelung (Nutzerentscheidung 2026-11-17): 6 Leitungen an Header-Pins
  1 RST, 2 GND, 6 TCK, 7 GND, 8 DIO, 9 3V3; TX/RX/BOOT0 frei.
* Backup-OpenOCD-Konfiguration ohne Flash-Bank (`e1_readonly.cfg`): Schreib-,
  Lösch- und Option-Byte-Befehle existieren in der Sitzung gar nicht;
  Selbstprüfung im Test.
* Installieren per WLAN-Modul (2026-12-06, Nutzerentscheidung, ab 0.17.7):
  460800 Baud zum ROM-Bootloader und Selbstprüfung der Firmware (`bild`)
  statt Zurücklesen, ~19 s statt ~71 s. Rückfall auf 115200 Baud mit
  vollständigem Vergleich bei jedem Fehler; Backups immer mit 115200 Baud.
* Box-Schalter sofort nach dem Start gelesen (`E1_SWD_FENSTER_MS=0`, wie
  Original; Nutzerentscheidung 2026-12-06, ab 0.17.6): Geflasht wird über
  das WLAN-Modul (ROM-Bootloader, SWD nicht nötig), ST-Link-Notweg über die
  BOOT0-Brücke. Das frühere 30-s-Fenster (2026-11-17) ist nur noch per
  `-DE1_SWD_FENSTER_MS=30000` für SWD-Entwicklung gedacht.
* Weboberfläche mehrsprachig (2026-12-06, Nutzerentscheidung, ab 0.19.0):
  „Gerät + Web“ – die Sprachauswahl im Einstellungsmodal setzt die
  Display-Sprache, die Seite folgt der Sprache des Trockners. Filament-Presets
  als Auswahl in jeder Box-Karte (gleiche Tabelle wie am Display, per Test
  abgeglichen).
* Systemeinstellungen im Web (2026-12-06, Nutzerentscheidung, ab 0.20.0):
  Silent, Box-Erkennung, Display aus, °C/°F; Web folgt der Einheit und den
  Vorgaben des Trockners, Start von außen setzt die Vorgabe. Zeitformat,
  Touch-Kalibrierung, Diagnose nur am Gerät.
* Sprachvarianten (2026-11-20, Nutzerentscheidungen): CJK nur in einer
  vollen Variante mit allen Sprachen und Schriften im internen Flash
  (Installation per eigenem Bootloader/ST-Link/ESP, bis 480 KiB); die
  kompakte Variante bleibt für `update.GZH`. Chinesisch nur vereinfacht.
  Grund: CJK-Schriften ≈ 64 KB passen nicht in den SPI-Sprachbereich
  (48 KiB), Erweitern ginge nur in ungesicherte Chitu-Daten.
* Festhängender Sensor (2026-11-20, Nutzerentscheidung): 2 min byte-gleiche
  Rohwerte beim Heizen → Sensorfehler (Platzhalter, Gerät prüfen).
* Kammerlüfter-Nachlauf mindestens 1 min nach Trocknungsende
  (Nutzerwunsch), länger bis die Kammer ≤ 40 °C hat (35 °C am Gerät
  probiert und verworfen, 2026-12-06), dabei gedrosselt auf 50 % (leiser,
  am Gerät bestätigt, `E1_APP_LUEFTER_LEISE_PROZENT`). Neu anlaufen erst
  über 42 °C (Hysterese gegen Takten an der Grenze).
* WLAN-Modul (2026-11-17, Nutzerentscheidungen): Weboberfläche + MQTT/Home
  Assistant, Start per WLAN immer erlaubt, ESP-Firmware mit ESP-IDF.
  Weboberfläche: eigene schlanke Seite im Stil des Displays (nicht KrabeUI),
  ohne Anmeldung; Ersteinrichtung über eigenen Hotspot mit Netzsuche.
  Firmware-Update des E1 nur über UART/ROM-Bootloader (BOOT0/NRST vom ESP),
  USB-Stick-Nachbildung verworfen.
* WLAN-Modul nach Review (2026-11-18, Nutzerentscheidung): weiterhin ohne
  Anmeldung, ohne CSRF-Schutz und mit festem Hotspot-Passwort – nur in
  vertrauenswürdigem Netz betreiben.
* Sollwert-Rampe 5 °C/min (2026-11-17, Nutzerwunsch): eigene Firmware
  heizte am Gerät anfangs zu schnell (Filament gefährdet).
* Kühlkörper-Lüfter PB13 (2026-11-17, Nutzerentscheidung): läuft bei
  Trocknung/Pause/Heizung plus 5 min Nachlauf statt der 60-s-Logik des
  Originals (sicherer für die Triacs).
* Feuchte ohne Korrektur (2026-11-17, Nutzerentscheidung): Sensoren zeigen
  ca. 7 %rF mehr als ein Raum-Hygrometer; Umrechnung wie Original, Salztest
  zu aufwändig, kein Offset.
* Startadresse Gerät `0x08008000` (2026-11-17): Original-Bootloader bleibt,
  Rückweg auch per USB-Stick; Gerätebuilds in `firmware/build/arm-boot/`.
  `0x08000000` nur noch für die QEMU-Startprobe.
* Veröffentlichungsweg (2026-12-06, Nutzerentscheidungen): neues Repo
  `e1-dryer-firmware` ohne Historie (die private Historie enthält Ableitungen
  aus der Analyse); Haupt-README auf Englisch, Detail-Doku bleibt Deutsch.
  Export per Skript aus HEAD ohne `analysis/`, `rekonstruktion/` und
  `CLAUDE.md` (Arbeitsregeln bleiben privat, Nutzerentscheidung 2026-12-06).
  `review.md` gelöscht (alle Befunde erledigt, Historie in Git).
  Repo unter dem persönlichen Konto Tortoc, erst privat (Nutzerentscheidung).
  Englisches GitHub-Wiki aus `wiki/` (nicht im Export); Bilder ohne
  Metadaten, Web-Bildschirmfotos mit erfundenen Werten (keine echte
  SSID/IP), Zeichnungen per `--englisch` aus denselben Skripten.
* Veröffentlichung (2026-11-18, Nutzerentscheidungen): Logo darf mit
  (KI-generiert, Rechte beim Nutzer). `FORTSCHRITT.md` und die
  Hardware-Doku inkl. Originaladressen werden unverändert veröffentlicht.
  LCD-Startsequenzen ersetzt durch eigene Minimalsequenz nach Datenblatt
  (saubere Herkunft); ST7796/ILI9486 damit ungetestet.
* Eigener Bootloader statt Chitu (2026-11-18, Nutzerentscheidung): mit
  USB-Stick-Update (eigenes Format `E1_FW.BIN` mit Kennblock/CRC),
  `update.GZH` bleibt für die Erstinstallation, Installation über
  ROM-Bootloader (ESP/ST-Link) und über ein Installationsprogramm. Sektor
  0–1, Anwendung bleibt `0x08008000`. Neue Abhängigkeiten TinyUSB (MIT) und
  FatFs (BSD-artig) für Phase 2 freigegeben. Firmware bettet den Bootloader
  nicht ein (Grenze 0x38000 von `update.GZH`). USB-Stick auch mit exFAT
  (Nutzerentscheidung; Patentfrage für Nicht-Linux-Systeme bewusst in Kauf
  genommen, Bootloader dadurch 26,6 KiB).
* Auto-Trocknen (Start ab Feuchteschwelle) entfernt (2026-11-18,
  Nutzerentscheidung). Speicherformat der Einstellungen unverändert (Bit und
  Bytes frei), gespeicherte Einstellungen bleiben gültig.
* RAM im Linkerskript 96 KiB (2026-11-18): Chip ist laut Backup F401xE;
  nötig für das Einstellen-Overlay (LVGL-Heap 48 KiB, Firmware 68 KiB RAM).
* Grenzen (2026-11-18, Nutzerentscheidung): Soll 35–80 °C (80 °C wie der
  Sollwert-Setzer des Originals), Dauer 1 min bis 99 h 59 min. Gilt auf
  allen Wegen: Display, Presets, gespeicherte Einstellungen, Konsole,
  WLAN-Modul (Weboberfläche, MQTT, Protokoll). Original hatte keine
  Temperatur-Untergrenze und max. 100 h.
* Ports manuelle OpenOCD-Sitzungen: Telnet 4142, GDB 4143 (Projektblock 4140,
  nur projektspezifisch in `CLAUDE.md` erfasst).

* Firmware-Kern in C11 ohne Framework-Abhängigkeit, ganzzahlig (1/100 °C,
  ms, Promille): bitgleich auf Host und Gerät testbar.
* Lizenz GPL-3.0-or-later (2026-11-16, Nutzerentscheidung): Copyleft wie
  Marlin/Klipper, Verbesserungen an der Firmware bleiben offen; verträglich
  mit ST LL (BSD-3), CMSIS (Apache-2.0), TinyUSB (MIT), FatFs. Gilt für
  Dateien mit `SPDX-License-Identifier`-Kopf, nicht für Chitu-Ableitungen.
* Update-Weg: Referenz-Bootloader sucht bei jedem Start ~1,2 s nach
  `update.GZH` auf USB (< 0x38000 Byte), App setzt kein Kennzeichen →
  eigene Firmware braucht nur einen Neustart-Knopf; Installation und Rückweg
  per USB-Stick, sofern der Gerätebootloader gleich ist.
* Plattform: ST LL + CMSIS (BSD-3/Apache-2.0), später TinyUSB-Host + FatFs
  für den USB-Stick. libopencm3 verworfen (kein USB-Host, LGPL, eigenes
  Make-System), volle HAL zu schwer. Abhängigkeiten als Submodule auf Tags.
* Heizungsausgänge `PB8`/`PB9` gelten mit Pegel 0 als aus (Original setzt
  beim Start 0); die Firmware setzt das als Allererstes und in Fault-Handlern.
* Geräteoberfläche mit LVGL (MIT) + SDL2-Simulator; Layout nah am Original,
  aber eigene Grafiken (Chitu-Bilder/-Schriften sind nicht GPL-fähig);
  bewusst unabhängig von KrabeUI (React-System passt nicht auf das
  MCU-Display) – Nutzerentscheidung 2026-11-16.
* Schutzfehler verriegeln bis zum Quittieren. Box während eines Laufs
  abgenommen → Lauf endet, Dialog „Nicht erkannt. Heizung wurde
  deaktiviert.“ mit OK (Nutzerentscheidung). Box-Erkennung abschaltbar
  (Standard ein, wie Original-Einstellung `+0x10c`).
* Einstellen per −/+-Knöpfen statt Drehrollen (resistiver Touch).
  Standard °C und 24 h; Zeitformat hat noch keine Wirkung (keine Uhr, Hardware
  für Uhr unklar: kein 32-kHz-Quarz, Batterie unbekannt).

## Bekannte Probleme

* Ungeprüft am Gerät: übrige Pins (siehe Aufgabe 1), Sensor-Pull-ups,
  ob der SPI-Flash-Bereich `0x3FE000` vorher frei war. Der Flash-Dump sichert den SPI-Flash
  nicht (die eigene Firmware schreibt dort nur in den eigenen Bereich).

* Heizungen laufen mit 230 V AC (Triacs + MOC3063) – nur stromlos arbeiten.
* Hängender Sensor mit plausiblem Wert, der weiter rauscht, fällt nur über
  das Aufheiz-Fenster auf; byte-gleiche Werte nach 2 min (Platzhalter).
  Durchlegierter Triac ist per Firmware nicht abschaltbar.
* Heiztakt nicht mit dem Netz synchronisiert (Review-Befund 11): Zündung
  und tatsächliche Leistung am Gerät prüfen.
* Box-Schalter vermutlich auf den SWD-Pins PA13/PA14 (nicht gemessen);
  die Firmware schaltet sie früh in `main` auf Eingang (Thumb-Code belegt).
* Manche ST-Link-V2-Klone treiben `RST` nicht → dann Taster `RST1` bzw.
  BOOT0-Notweg (siehe `hardware/backup_tools/README.md`).
* Pinbelegung des Debug-Headers vorne nur abgeleitet, nicht gemessen;
  Pins 1–5 durch Backup/Installation per ESP praktisch bestätigt (2026-12-06).
* Konsolenleitung zum ESP meldet häufig das UART-Rauschbit NE (Zeichen
  trotzdem korrekt, wird seit 2026-12-06 angenommen). Ursache offen; keine
  Prüfsumme im Protokoll – kurze, verdrillte Leitungen helfen.
