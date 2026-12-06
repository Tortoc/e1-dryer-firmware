# E1-Firmware-Rekonstruktion: Fortsetzungsstand

Stand: 2026-11-15. Auftrag: vorhandene Firmware analysieren und möglichst in
eine erweiterbare, nutzbare Firmware überführen. Der Nutzer hat ausdrücklich
mitgeteilt, dass ausschließlich Update-Dateien vorliegen; Zugang zum Gerät,
Messungen und Hardwaretests stehen derzeit nicht zur Verfügung.

## Neues Ziel und Hardwareplan (2026-11-15, ersetzt die Annahme oben)

* **Ziel:** eigene, quelloffene Firmware für den E1 – kein 1:1-Nachbau, kein
  reines Patchen. Die bisherige Analyse dient als Verhaltensspezifikation;
  bekannte Schwächen des Originals (keine Sensorfehlererkennung, keine
  Übertemperatur-/Thermal-Runaway-Prüfung, Watchdog überwacht Regel-/GUI-Task
  nicht, Pause setzt Ausgang nicht sofort zurück) werden bewusst nicht
  übernommen, sondern durch eigene Schutzlogik ersetzt.
* **Gerät ist vorhanden** und darf geöffnet werden. Der Kühlkörper auf dem
  Hauptchip soll nicht entfernt werden → MCU-Identifikation über SWD-IDCODE/
  DBGMCU statt über die Beschriftung. Werkzeuge: Multimeter, Lötkolben; ein
  ST-Link-V2-Klon (AZDelivery) soll gekauft werden, Logikanalysator optional.
* **USB-C-Port** dient zum Einspielen von Updates per Stick. Er ist später der
  Installationsweg für Endnutzer. Als Entwicklungs- und Wiederherstellungsweg
  ist er zu riskant: Das Update wird laut Analyse von der *Anwendung* angestoßen
  (`FUN_0801c938`, `M6040`-Reset); ob der Gerätebootloader selbstständig nach
  einem Stick sucht, ist unbekannt, und der Referenzbootloader prüft die
  XOR-Summe erst nach dem Schreiben. Eigene Firmware muss den Updateauslöser
  von Anfang an nachbilden.
* **Phasen:**
  1. Hardware-Inventur: Platinenfotos beider Seiten (Ablage
     `hardware/fotos/`), Chipbeschriftungen, Steckverbinder, SWD-/UART-Pads,
     Versorgung der Heizung (230 V oder Kleinspannung?), Verlauf der
     USB-C-Leitungen. Erstes Gesamtfoto ausgewertet (`hardware/README.md`):
     Platine `PJ0001_DYBOX V1.2.0`, Netzteil 12 V/3 A, 2 Lüfter 12 V,
     2 Sensorplatinen (4 Adern), Heizungen vermutlich 230 V AC über
     Schaltstufen `OUT1/OUT2` auf der Hauptplatine. Sensorplatine
     `PJ0004_TMPHUM_V1.4.0`: Stecker `SCL/SDA/VCC/GND/SWITCH`, Box-Schalter
     `SW1`. Da die Box-Eingänge statisch PA13/PA14 (= SWD) zugeordnet sind,
     wird SWD vermutlich „connect under reset“ (NRST) oder BOOT0 brauchen.
     Hauptplatine vorne (Foto 04–06): USB-C auf der Hauptplatine, Reset-Taster
     `RST1` (NRST), SOIC-8-Flash `U11` (vermutl. 32 Mbit), einreihige Stift-
     leiste bei `JP9/JP10` = Kandidat Debug-Header; Heizungen 230 V AC über
     MOC3063-Nulldurchgangs-Optotriacs (`U4/U2`) und Triacs (`U5/U3`).
     Rückseite (Foto 07–09): Header beschriftet `RST GND TX RX BOOT0 TCK GND
     DIO 3V3` → SWD, Reset, BOOT0 und UART ohne Löten zugänglich. Sensor-
     stecker-Siebdruck `HUMADC/HUMPWR/TMPADC/GND/LIM3|4` (Analog-Altvariante,
     digital belegt). Nächster Schritt: Durchgangsmessungen (siehe
     `hardware/README.md`), dann Flash-Backup per ST-Link. Offen: Triac-Typ.
     Header-Lage vorne: Pin 1 `RST` links (Display-Seite) … Pin 9 `3V3` rechts
     (12-V-Klemme), Grafik `hardware/st-link_anschluss.png`; abgeleitet, nicht
     gemessen (kein Multimeter verfügbar).
  2. Mit ST-Link kompletten Flash inkl. Bootloader sichern (vorher RDP prüfen),
     IDCODE lesen, Gerätebootloader analysieren (Start ohne App-Auslöser?).
  3. Pinbelegung mit Multimeter/Logikanalysator bestätigen (Hypothesen PA13/
     PA14, PB8/PB9, PB12–PB15, Sensorpins).
  4. Firmware-Gerüst: UART/Debug → Sensor → Lüfter → Heizung (nur mit
     Schutzlogik, erste Tests mit abgeklemmter Heizung) → Display/Touch →
     USB-Update-Auslöser.
* **Lizenz:** GPL-3.0-or-later (2026-11-16 entschieden), `LICENSE` im Root,
  SPDX-Köpfe in `firmware/`; Chitu-Ableitungen fallen nicht darunter.
* **Sicherheit:** nur am vom Netz getrennten Gerät arbeiten.

## Ausgangsmaterial

* `v1.2.0/update.GZH`, SHA-256 `3e209b5e560a5b19c4d3118544ac5f74eb512a249855d2022a64b4c4ae7a70bb`.
* `v1.2.0/cbd_font_MULANG_LCD.bin`, SHA-256 `b08c8b85c399bb5a48dbbdbd02d24d8e6d6ab3521a4031406d1020799a093cf3`.
* Entschlüsseltes Payload `analysis/e1_v1.2.0_decrypted.bin`, SHA-256
  `9cc257f4f36b67ce79ebaa5fac2d32199c6a303480b94f55fac3a48c400d8f2d`.
  Importbasis `0x08008000`, ARM Cortex little endian, plausibel anhand der
  Vektortabelle. 1.015 automatisch erkannte Funktionen; Roh-Export
  `analysis/e1_v1.2.0_decompiled.c`, Projekt `analysis/ghidra_project/E1.gpr`.
* [Community-Projekt](https://github.com/sweidinger/chitu-e1-dryer-uart-wifi-mod)
  betrifft eine ältere Firmwarebasis. Erkenntnisse sind Anhaltspunkte; Adressen
  und Patches nicht ohne Byte- und Kontrollflussprüfung übertragen.

## Bereits erledigt

1. GZH entschlüsselt; Ghidra-Projekt, Pseudocode, Aufruf- und Funktionsindex
   erzeugt. `analysis/README.md`, `analysis/BEFUNDE.md` und
   `analysis/FUNKTIONSKARTE.md` dokumentieren Schritte und Unsicherheiten.
2. 12 Sprachlisten mit je 181 Texten aus der Ressourcen-Datei extrahiert;
   9.827 Glyphen strukturell geprüft, Beispiele gerendert. Werkzeug für
   beschränkte Offline-Textänderungen vorhanden; Integrität/Installation unklar.
3. Sensor-Lesewege, ACK-Verhalten, Umrechnung und GPIO-Kandidaten analysiert.
   SysTick-Routine gegen Thumb-Code geprüft, weil Ghidra sie falsch ausgibt.
4. `rekonstruktion/E1_Analyse` enthält kommentierte C++-Analysemodelle für
   Sensordaten, Sprachressourcen und simulierten SPI-Flash. Host-Tests bestehen;
   Hardwaretreiber, vollständige Steuerung und nutzbare Gerätefirmware fehlen.

## Fortschrittsprotokoll

* 2026-11-15: Der Agent hat `rekonstruktion/SensorBus/` erstellt: abstrakter
  I²C-artiger Sensorleseablauf, Fehlerprüfung, konfigurierbare ACK-Behandlung;
  Host-Tests behandeln alle Transaktionsfehler. Der Baustein weicht bewusst im
  Fehlerfall vom Original ab, hat keinen Hardwaretreiber und keine E1-Tests.
* 2026-11-15: Der Hauptagent rekonstruierte den beim Start expandierten RAM-Block
  und eine initiale Tabelle mit elf GPIO-Kandidaten. Details und Einschränkungen
  stehen in `analysis/BEFUNDE.md`; reproduzierbar über
  `python3 analysis/extract_ram_init.py analysis/e1_v1.2.0_decrypted.bin analysis/ram_initial_20000000.bin analysis/gpio_table.json`.
  Die Tabelle deutet für die überwachten Eingänge auf PA14 und PA13; dies ist
  eine statische Hypothese für das STM32F4-Registerlayout, keine Boardmessung.
* 2026-11-15: ARM-Cross-Compiler-Prüfung aller sieben Offline-C++-Module mit
  `sh rekonstruktion/check_arm_objects.sh` bestanden. Dies erzeugt nur temporäre
  Cortex-M4-Objekte; die Module wurden nicht zu Firmware gelinkt.
* 2026-11-15: Host-Tests Sensorbus (auch UBSan), vollständiger Sensor-Rohwerte-
  bereich, Sprachressourcen inkl. simuliertem SPI und RAM-Extraktion bestanden.
* 2026-11-15: Ausgangsvergleich `FUN_0801c8b8` und den Weg zur GPIO-Tabelle
  anhand der Thumb-Instruktionen untersucht; isoliertes Modell mit Host-Test
  eines 101-Schritte-Zyklus unter `rekonstruktion/E1_Analyse/` ergänzt. GPIO-
  Kandidaten `PB12..PB15` und `PB8..PB9`; die tatsächlichen Verbraucher,
  Frequenz und physische Polarität sind unbekannt, kein Treiber implementiert.
  Callback-Registrierung via `FUN_08027370`/`FUN_080267b4` gefunden;
  Timerindex 1 könnte laut initialer Tabelle TIM4 sein. Vektoreintrag 46 zeigt
  auf `FUN_0800feb8`, der bedingt den Kontext von Index 1 aufruft; die
  Initialisierung legt den Callback-Kandidaten `0x0801c8b9` ab. Geprüfte
  Literale: `analysis/trace_timer_callback.py`; kein Interrupttakt bestätigt.
* 2026-11-15: Agent `steuerpfad` hat die Offline-Analyse unter
  `analysis/steuerpfad/README.md` abgeschlossen; `steuer_asm.txt` enthält das
  per Ghidra reproduzierbare Thumb-Listing. Er bestätigt u. a. versteckte vierte
  Argumente (`r3=1`) bei Kanal-1-Aufrufen von `FUN_08024e4c`, beschreibt
  Zustand und Outputs und findet divergierende Float-/Bitmuster-Vergleiche im
  Decompiler. Kein Regelungsmodell erstellt, da Grenzfälle offen bleiben.
* 2026-11-15: `rekonstruktion/test_all.sh` führt die aktuellen Host-Tests,
  reproduzierbare Payload-, RAM- und Textextraktion sowie die ARM-Objektprüfung
  gesammelt aus. Der Lauf bestand; er umfasst keine Gerätevalidierung.
* 2026-11-15: `analysis/UPDATEPFAD.md` und `analysis/update_asm.txt` dokumentieren
  den App-seitigen 8-Byte-Headercheck, den M6040-Resetzweig und Ressourcen-
  Größenvergleich. `analysis/check_resource_size.py` simuliert die Größe für
  verschiedene hypothetische JEDEC-IDs; auch der Fallback `0xffffff` ergibt
  rechnerisch 4 MiB. Die tatsächliche Kapazität ist unbekannt; Bootloader-
  Verarbeitung im Bootloader des Nutzers und weitere Prüfungen bleiben offen.
  Randwerttests bestehen.
* 2026-11-15: Community-Payload (Git-Blob
  `d66abd5a14521474c0d1ab8cbc19bd5fedcd866d`, 180224 Bytes) mit lokalem
  Payload (194560 Bytes) an denselben Offsets verglichen: 16890/180224 Bytes
  stimmen überein; Reset-Vektor identisch, Stackpointer verschieden. Dies ist
  kein semantischer Vergleich; Community-Patches bleiben versionsspezifisch.
* 2026-11-15: Separater 32-KiB-Referenz-Bootloader aus dem Community-Projekt
  lokal analysiert, nicht mit Nutzerhardware gleichgesetzt. Er XORt die
  verschlüsselten 32-Bit-Wörter mit Seed `0xef3d4323` und vergleicht das
  Ergebnis nach den sichtbaren Flash-Schreibaufrufen mit Headerwort 3. Für das
  lokale GZH ergibt sich passend `0x8dfdf860` über 95 vollständige Blöcke.
  `analysis/community_boot/README.md`, `analysis/verify_gzh_integrity.py`,
  `analysis/test_gzh_integrity.py`; XOR ist keine Authentifizierung, zwei
  Änderungen können sich aufheben. Geräteseitiger Bootloader unbekannt.
  Zweites Gegenbeispiel: Community-`update.GZH.orig` (Blob
  `3dc393a062a0fedd25d560b200f4263affd1308e`) bestätigt mit 88 Blöcken den
  Wert `0xd83073f5` ebenfalls. Das zweite Original wurde nicht lokal abgelegt.
* 2026-11-15: Agent vertiefte den Regelpfad bis `0x08027124` inklusive
  Grenzgleichheit, NaN-Flags, mehrfacher Sensorzugriffe und 32-Bit-Skalierung.
  Details in `analysis/steuerpfad/README.md`; wegen offener Laufzeitzustände
  wurde bewusst kein Steuerungsmodell erstellt.
* 2026-11-15: In der mitgelieferten Ressourcen-Datei Bildsektion `0xeae56`
  entdeckt; 368 Kandidaten mit passenden Tabellen-/Datenkopfdaten erfasst,
  darunter 47 mit 480×320. `analysis/ui_images.csv` ist reproduzierbar mit
  `analysis/inventory_ui_images.py`. Pixelkodierung und E1-Erreichbarkeit offen;
  die Datei enthält somit mehr als nur die zuvor extrahierten Texte/Schriften.
* 2026-11-15: Callback `0x0801ddf8` in separatem Projekt
  `analysis/ui_decoder/UiDecoder.gpr` markiert und dekodiert. RLE-/RGB565-
  Vorschau `analysis/render_ui_image.py` erzeugt erkennbare Bilder 1, 2, 4, 9
  und 11 unter `analysis/ui_decoder/`; u. a. ist „Current“ in Hintergrundbild 1
  eingebettet. `analysis/ui_decoder/README.md` dokumentiert Hypothesen,
  Prozedur und Grenzen; Farbtreue und tatsächliche Nutzung sind ungeprüft.
* 2026-11-15: Sämtliche 368 Bildkandidaten mit dem experimentellen Decoder bis
  zur erwarteten Pixelanzahl verarbeitet. Übersichten in
  `analysis/ui_decoder/all_image_contact_sheet.png` und
  `analysis/ui_decoder/background_contact_sheet.png`; Reproduktion in
  `analysis/ui_decoder/README.md`. 47 große Hintergründe enthalten teils Texte
  in verschiedenen Sprachen. Vier reproduzierbare RGB-Regressionstests in
  `analysis/test_ui_render.py`; kein Vergleich mit einem echten Display.
* 2026-11-15: `analysis/ui_codec.py` modelliert Decoder und Encoder für bereits
  normalisierte Farbwerte ohne Paketänderung. `analysis/test_ui_codec.py` prüft
  alle 368 Bilder durch Decode/Encode/Decode im RAM sowie Grenzwerte für
  Lauflängen; `analysis/ui_decoder/codec_roundtrip.csv` dokumentiert Größen.
  Alle Pixel-Roundtrips bestanden. Dies ist ein Selbstkonsistenztest, kein
  unabhängiger Gerätenachweis oder Nachweis der Paket-Installierbarkeit.
* 2026-11-15: `analysis/patch_ui_image.py` erzeugt optional eine getrennte
  `.analysis.bin`-Ressourcenkopie mit einer Bildänderung in dessen altem Slot;
  nur exakt repräsentierbare PNG-Farben, Originalhash und Bounds werden geprüft.
  `analysis/test_ui_image_patch.py` testet Ein-Pixel-Änderung, unveränderte
  Quelle/Slotgrenzen, Ablehnung ungeeigneter Farben und Überschreiben. Keine
  bestehende Datei oder Firmware wurde geändert; kein Update-Test am Gerät.
* 2026-11-15: Vollständiger Offline-Testsatz `sh rekonstruktion/test_all.sh`
  nach UI-Codec und Offline-Patcher erneut erfolgreich. Er umfasst u. a. vier
  Bildfixtures, 368 Pixel-Roundtrips und einen Ein-Pixel-Slot-Test; auch der
  Cortex-M4-Objektcheck lief durch. Es werden keine Gerätefunktionen geprüft.
* 2026-11-15: Isolierter QEMU-User-Mode-Test führt originale Thumb-Funktionen
  aus: alle 65536 Farb-Normalisierungswerte, gesamte 10224-Byte-RAM-Expansion
  sowie den fremden Bootloader-Dekoder für alle 95 lokalen GZH-Blöcke. Alle
  Vergleiche bestanden. `analysis/qemu/README.md` dokumentiert Modellgrenzen;
  es wird kein E1-Startup, keine Peripherie und kein echter Bootloader des
  Nutzers emuliert. `test_all.sh` umfasst den Test inzwischen.
* 2026-11-15: QEMU-Test erweitert: originaler Bildcallback `0x0801ddf8` mit
  anonymen Gast-Speicherseiten und ausgewählten Pixel-/Lauf-, Chunkgrenzen-,
  Überlauf- und Fehlervektoren geprüft; Status und zuletzt geschriebener
  Mock-Pixelwert passen. Kein SPI-Bus oder tatsächliches Display emuliert.
* 2026-11-15: Gesamtlauf `sh rekonstruktion/test_all.sh` nach Agentenreviews,
  Ressourcenseitentest und QEMU-Erweiterung erneut bestanden. Enthält u. a.
  UI-Review, Ein-Pixel-Offline-Patch, 368 Codec-Roundtrips und Original-Thumb-
  Tests; weiterhin keine Gerätevalidierung oder vollständiger Firmware-Build.
* 2026-11-15: Agentenreview `analysis/ui_decoder_review/README.md` bestätigt
  Normalmodus-Bildzählung und Zustand über Blockgrenzen; 65 Original-Läufe
  schneiden eine 4096-Byte-Grenze. Er dokumentiert Abweichungen bei fehlerhaften
  Markern und zwei unmodellierte Flag-Modi. Bild-Patcher prüft inzwischen auch
  alle 368 inventarisierten Slots auf Überlappung; andere Referenzen bleiben offen.
  Folgeprüfung `analysis/resource_update_review/` ist abgeschlossen: Ein
  positiver Read führt im sichtbaren Zweig zu 256-Byte-Schreiben; die letzte
  Seite der Originaldatei umfasst bei regulärem linearem Lauf nur 72 Dateibytes
  und 184 weitere Pufferbytes. Werte, Laufzeit und tatsächliche Auswirkung sind
  nicht bekannt. Thumb-Belege und Voraussetzungen stehen in der Review-README.
* 2026-11-15: Agent hat den fremden Community-Bootloader und den XOR-/
  Schreibablauf unabhängig geprüft: `analysis/community_boot_review/README.md`
  und `review_asm.txt`. Positiver Teilread wird dort als vollständiger Puffer
  verarbeitet, negative Reads gelangen zum XOR-Vergleich; Blockindex und XOR
  werden bei Wiederholungen nicht sichtbar zurückgesetzt. Keine Übertragbarkeit
  auf den unbekannten Bootloader des Nutzers behaupten.
  Ergänzter Integritätstest zeigt: Veränderung des Header-Schlüsselworts ist
  vom Payload-XOR nicht abgedeckt; XOR-Erfolg ist deshalb kein Sicherheits- oder
  Kompatibilitätsnachweis.

* 2026-11-15: QEMU-Test `analysis/qemu/original_functions.c` führt zusätzlich
  Originalfunktion `0x08024c18` mit synthetischem RAM aus. Deaktiviert bleiben
  die drei Ausgangsfelder erhalten; aktiviert setzen beide Setpoint-Auswahlwege
  bei drei Null-Sollwerten diese Felder auf null. Konstantenschreiben ebenfalls
  geprüft. Kein positiver Sollwert, Sensor, GPIO oder reale Abschaltung getestet.
  Reproduzierbar über `sh analysis/qemu/test_original_functions.sh`.
  Die nicht gewählte Sollwertgruppe wird dabei mit Nichtnullwerten belegt;
  der gemeinsame Reglerzustand bleibt bei diesen Null-Sollwert-Zweigen erhalten.
  Die vollständige Offline-Suite einschließlich des ergänzenden Tests
  `analysis/steuerpfad/test_regler_bits.py` bestand nach diesen Änderungen.
* 2026-11-15: QEMU-Test für die Original-Regelungsfunktion ergänzt: Index 2
  mit synthetischem positivem Sollwert und zwei Messwerten im gemeinsamen RAM
  ergibt bei Fehlern +50/-50 die begrenzten Felder 255/0. Hier wird keine
  Sensorfunktion aufgerufen; keine Aussage über tatsächliche Gerätereaktion.
  Reproduktion: `sh analysis/qemu/test_original_functions.sh`.

* 2026-11-15: Backup-Werkzeug und Pinbelegung. `hardware/backup_tools/`:
  `check_setup.sh`, `identify.sh` (IDCODE/CPUID/Flashgröße/UID/OPTCR → RDP,
  connect under reset, 480 → 100 kHz), `dump_flash.sh` (nur RDP 0; Flash,
  OTP, Option Bytes je zweimal, SHA-256-Vergleich, Ablage
  `hardware/backup/<Zeit>/`), `analyze_dump.py` (Vergleich mit Payload und
  Community-Bootloader, Vektoren, freie Bereiche) mit Offline-Tests inkl.
  simuliertem `openocd` und Selbstprüfung auf Schreib-/Lösch-/Entsperr-
  befehle. Nur offline getestet, noch nie mit echtem ST-Link gelaufen.
  `hardware/PINBELEGUNG.md`: Pin-Hypothesen aus Thumb-Listing
  (`analysis/pinbelegung/pin_init_asm.txt`): LCD per GPIO-8080 (PC0–15,
  PA1/2/4), Sensorbusse PA5/PA15 und PA7/PA8, Box-Eingänge PA14/PA13 (IN PU,
  früh in `main`), Ausgänge PB8/PB9 (Regler), PB12/PB14 (100/70 %), SPI3
  PB3–PB6, USART1 PA9/PA10, USB-FS PA11/PA12, zwei Touch-Varianten; SYSCLK
  84 MHz spricht für STM32F401. Dazu Verifikationsplan (RAM-Eingriff hält
  SWD am Leben, nur ohne Netz). Alles Hypothesen, nicht gemessen.
* 2026-11-20: Review-Befunde (`review.md`) umgesetzt, außer 1 (SWD-Fenster
  bleibt, Nutzerentscheidung) und 11 (Netzsynchronisierung, nur am Gerät
  prüfbar). Neu: über 120 °C = Übertemperatur in jedem Zustand; Erkennung
  festhängender Sensoren (2 min byte-gleiche Rohwerte beim Heizen,
  Platzhalter); energiebasiertes Aufheizfenster; Integral beim Fortsetzen
  verworfen; Lüfter/Kühlkörper in Diagnose und Testmodus nur zusätzlich
  schaltbar; Kühlkörper auch bei Fehler oder Kammer > 40 °C; Testmodus-Frist
  nur durch Testbefehle; UART-Empfangsfehler verwerfen die Zeile;
  Update-Bestätigung prüft erneut; Speichern bis 3-mal wiederholt;
  Bootloader vergleicht Größe und Kennblock vor dem Löschen. Simulator:
  Messrauschen beim Heizen, festhängender Sensor, defekter Flash. 9 neue
  UI-Tests, Kern-Tests erweitert; `sh firmware/test.sh` grün.
* 2026-11-20: Chinesisch (vereinfacht), Japanisch, Koreanisch in einer
  vollen Variante (`build/arm-voll/`, `E1_CJK=ON`, `E1_SPI_SPRACHEN=OFF`):
  alle 14 Sprachen und CJK-Schriften intern, 298 KB von 480 KiB. Gemessen:
  405 CJK-Zeichen, 14+20 px ≈ 64 KB – zu groß für den SPI-Sprachbereich
  (48 KiB). Schriften aus Source Han Sans SC (LVGL-Submodul, OFL) als
  LVGL-Fallback; kompakte Variante (`update.GZH`, 219 KB) unverändert ohne
  CJK, SPI-Paket weiter 11 Sprachen. `E1_FW.BIN` = volle Variante; QEMU-Probe
  `bootloader_voll`, Tests `test_cjk`, Kompakt-Prüfung in `test_sprach_spi`.
  Übersetzungen maschinell, Prüfung durch Muttersprachler offen.
  Update-Hinweis nennt die passende Datei (`E1_FW.BIN` beim eigenen
  Bootloader, sonst `update.GZH`); Platzhalter ohne printf eingesetzt.
* 2026-11-20: Firmware verkleinert: LTO für Firmware/Oberfläche/LVGL
  (−10 KB; `check_ipo_supported` scheitert bare-metal, daher Option
  `E1_LTO`), LVGL ohne ARGB8888 (−6,7 KB, 86 Bildschirmfotos pixelgleich),
  SPI-Sprachpuffer nur noch in der kompakten Variante (voll −3,3 KB RAM).
  Kompakt 219,7 → 203,6 KB (`update.GZH` 204.812 Byte, Grenze 229.376),
  voll 298,2 → 281,4 KB. Vektortabelle mit LTO geprüft, QEMU-Proben ok.
* 2026-11-20: WLAN-Modul: OTA mit Rückfall (`CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE`;
  neue Firmware gilt erst als gut, wenn binnen 2 min WLAN oder Hotspot
  steht, sonst oder nach Absturz startet die alte; ESP-Bootloader nur per
  USB-C). Weboberfläche: Statuszeile ohne leere Teile, Dateiauswahl im
  dunklen Stil (Bildschirmfotos mit nachgebildetem Backend geprüft).
* 2026-11-20: Display-Oberfläche: Beschriftungen der Systemzeilen nach dem
  tatsächlich freien Platz bemessen (alle 14 Sprachen jetzt einheitlich in
  20 px, 14 px nur noch als Rückfall), Wert „Display aus“ ebenfalls 20 px.
  Sprachauswahl gleichmäßig auf möglichst wenige Seiten mit höchstens acht
  Knöpfen verteilt (voll 7 + 7, kompakt 6 + 5) statt fester vier je Seite.
* 2026-12-06: Anschlussbilder WLAN-Modul `hardware/esp32_anschluss_teil_a.png`
  (Test ohne Netz) und `..._teil_b.png` (Einbau mit Step-down), erzeugt mit
  `python3 -I hardware/werkzeuge/esp32_anschluss.py`. Pinfolge des
  ESP32-S3-Zero (USB-C oben: links 5V, GND, 3V3, GP1–GP6; rechts TX 43,
  RX 44, GP13–GP7) laut deepbluembedded.com; Waveshare-Wiki blockt
  automatische Abrufe (403), daher am Modul gegen den Aufdruck prüfen. Laut
  derselben Quelle hängt der 5V-Pin ohne Diode an VBUS → nie USB-C und
  Step-down gleichzeitig. Polarität der grünen Klemme aus den Fotos nicht
  erkennbar → am vorhandenen Kabel ablesen (rot = +12 V).
* 2026-12-06: Fotos der gelieferten Bauteile (`fotos/10_…`, `fotos/11_…`)
  markiert (`hardware/werkzeuge/esp32_bauteile_markieren.py`). ESP-Aufdruck
  bestätigt die Pinfolge; Löcher noch ohne Stiftleiste. Step-down
  (Mini560, Spule 4R7, kein Poti) trägt oben nur +/− und EN; Rückseite
  (`fotos/12_…`) bestätigt IN oben (Ende mit 2 Kondensatoren), OUT unten;
  das EN-Loch liegt auf beiden Seiten neben IN− (Orientierungsmerkmal).
  Ausgangsspannung steht nicht auf der Platine; vom Nutzer gemessen: 5 V
  (2026-12-06).
* 2026-12-06: ESP32-S3-Zero per USB geflasht (A1): App 0.17.3, Start ohne
  Fehler, Hotspot „E1-Trockner“ aktiv. Port per `/dev/serial/by-id/…`
  (`ttyACM0` ist hier ein Headset). Befund: Die ESP-Version wird nur beim
  CMake-Konfigurieren aus `firmware/CMakeLists.txt` gelesen; ohne
  `reconfigure` meldete der ESP noch 0.17.1. Behoben: `esp32/CMakeLists.txt`
  trägt die Datei als `CMAKE_CONFIGURE_DEPENDS` ein (v0.17.4).
* 2026-12-06: A1 abgeschlossen: WLAN über den Hotspot eingerichtet, ESP
  bekommt per DHCP eine Adresse (zweiter Anmeldeversuch nach ~4 s ok),
  Weboberfläche und `/api/status` im Heimnetz erreichbar, Trockner
  erwartungsgemäß „nicht verbunden“. Weiter mit A2 (Verdrahten).
* 2026-12-06: Vor A2 per ST-Link geprüft (nur lesend): RST1-Weg verband
  wieder nicht (wie 2026-11-17), mit BOOT0-Brücke sofort. IDCODE 0x0015a433,
  512 KiB, UID wie im Backup, RDP 0. Neuer Abzug `hardware/backup/20261206-141309/`
  (Halt per Vector Catch + RST1) ist byte-gleich mit `20261117-174824`.
  Gerät steht damit unverändert auf Originalfirmware 1.1.8.
* 2026-12-06: **Eigene Firmware per WLAN-Modul installiert.** Aufbau wie
  Teil B (Gerät am Netz, ESP über Mini560 an der grünen Klemme, ESP-Stecker
  auf Header-Pin 1–5, kein ST-Link, kein USB). Backup über den ESP
  (`/api/e1/backup_lesen`, ~65 s) byte-gleich mit `20261117-174824` →
  Verdrahtung, BOOT0/NRST und UART bestätigt; Header-Pins 1–5 damit
  praktisch verifiziert. Danach volle Variante 0.17.4 hochgeladen und
  installiert (Schreiben + Vergleich ~75 s). E1 meldet 0.17.4, ESP
  „verbunden“, beide Kammern „bereit“, 24,3/24,4 °C, Box erkannt. Nach zwei
  ROM-Bootloader-Phasen Temperaturen auf Raumniveau (Hinweis, dass die
  Heizung dort aus bleibt; B2 nicht formal mit Vorher-Wert gemessen).
  Display und Touch am Gerät ok (Nutzer).
* 2026-12-06: **Konsole verliert am Gerät Zeichen.** Weboberfläche
  springt zwischen „verbunden“/„nicht verbunden“ (60 s: 56 von 97 Abfragen
  ohne Verbindung). Jeder Befehl endet mit „Fehler: Empfangsfehler“.
  Rohdaten (neu: ESP `GET /api/e1/konsole`, per OTA auf den ESP) zeigen das
  Echo des E1: aus `pause 1` wird `aue1`/`pase1`, aus `st` wird `s`/`t` –
  einzelne Zeichen fehlen sauber, keine falschen Zeichen. Richtung E1 → ESP
  fehlerfrei; ROM-Bootloader über dieselben Leitungen fehlerfrei.
  Ausgeschlossen: Taktfehler (25-MHz-Quarz, BRR passt), 30-s-Box-Fenster
  (Fehler ab Start). Versuch 1: USART1 + DMA1/DMA2 in
  `nach_bootloader_aufraeumen` zurücksetzen (Chitu-Bootloader nutzt USART1
  und DMA2) – keine Besserung, wieder entfernt. Zähler je Fehlerart
  (Ausgabe `# RX …` bei Empfangsfehlern): nur **NE** (Rauschbit), ORE/FE/
  Puffer voll nie. Die ISR verwarf Zeichen mit NE; der Wert ist aber die
  Mehrheitsentscheidung aus drei Abtastungen und war korrekt. Behoben:
  NE nur zählen, Zeichen annehmen. Danach 30/30 Befehle korrekt
  beantwortet, 60 s durchgehend „verbunden“ (97/97), kein Verlust.
  Ursache des Rauschens (Leitungsführung, Step-down, Netzteil) offen.
* 2026-12-06: **SWD-Fenster abgeschaltet (0.17.6, Nutzerentscheidung).**
  Box-Schalter werden wie im Original sofort nach dem Start gelesen
  (`E1_SWD_FENSTER_MS=0`); Flashen läuft über das WLAN-Modul (ROM-
  Bootloader), ST-Link-Notweg über die BOOT0-Brücke. Der Fall 0 war nie mit
  `-Werror` gebaut (Vergleich `< 0u` immer falsch) → per `#if` geschützt.
  Über den ESP installiert (Schreiben ~36 s + Vergleich ~33 s), ESP per OTA;
  beide melden 0.17.6, „verbunden“, Boxen (abgenommen) als fehlend.
* 2026-12-06: **Installieren per WLAN-Modul beschleunigt (0.17.7).**
  Vorher ~71 s (Schreiben ~36 s + Zurücklesen ~33 s bei 115200 Baud).
  Neu: ROM-Bootloader mit 460800 Baud (`CONFIG_E1_FLASH_BAUD`, bei Fehler
  Rückfall auf 115200 mit Vergleich) und statt Zurücklesen Selbstprüfung der
  gestarteten Firmware (Konsolenbefehl `bild`: CRC-32 über das Abbild gegen
  den Kennblock, ~0,15 s). Am Gerät: eigene Firmware 19 s, Bild-CRC
  `282016 8f15f657` = Datei. Rückfallwege geprüft: Datei ohne Kennblock →
  Vergleich bei 460800 Baud fehlerfrei, 27 s; Datei mit verfälschter CRC →
  Firmware meldet „CRC falsch“, Modul schreibt mit 115200 Baud neu und
  vergleicht, 91 s. Backups weiter mit 115200 Baud (Lesen ohne Prüfsumme).
* 2026-12-06: **Weboberfläche: echter Box-Zustand, schneller (0.17.8).**
  Oben rechts stand bei abgenommener Box „Bereit“, „Box fehlt“ nur klein
  darunter. Jetzt oben rechts „Box fehlt“ (rot) statt „Bereit“/„Fertig“,
  Start dann gesperrt; Trocknen/Pause/Fehler bleiben oben, „Box fehlt“ dann
  darunter. Verzögerung bis zu ~4 s (ESP fragt `st` alle 2 s, Seite fragt
  das ESP alle 2 s): beide jetzt 0,5 s (Seite erst nach der Antwort neu, im
  Hintergrund-Tab 5 s). Am Gerät: 40/40 „verbunden“, keine Empfangsfehler.
* 2026-12-06: **Temperatur und Feuchte gleich groß (0.17.9, Nutzerwunsch).**
  Display: Feuchte jetzt wie die Temperatur in `e1_schrift_48` (enthält `%`),
  Tropfen + Wert als zentrierte Flex-Zeile unter „Soll“; Restzeit rückt nach
  unten (Karte 194×240 reicht, auch „137.8°F“). Bildschirmfotos in
  `ui/bilder/` neu erzeugt. Weboberfläche: Feuchte 44 px wie die
  Temperatur, beide Zeilen Symbol + Wert links, Soll/Restzeit rechts.
* 2026-12-06: **Display blinkte „--“ (behoben, 0.18.0).** Beide Boxen
  zeitgleich kurz ohne Messwert (am Gerät 10 von 180 Abfragen je Box).
  Ursache: Dauert ein Durchlauf der Hauptschleife > 100 ms (seit 0.17.9
  häufiger, größeres Neuzeichnen), holt `e1_app_schritt` den Zyklus sofort
  nach; der Sensor wurde dann wenige ms nach dem Auslösen abgeholt, der
  HDC1080 antwortet vor Wandlungsende mit NACK → `gueltig = false`. Jetzt
  wird erst ≥ 20 ms nach dem Auslösen abgeholt (`E1_APP_SENSOR_WANDLUNG_MS`),
  sonst bleibt der letzte Wert. Simulator bildet die Wandlungszeit nach,
  Test `test_sensor_nachholen` (schlägt ohne die Korrektur fehl). Am Gerät
  danach 0 von 271 Abfragen ohne Messwert.
* 2026-12-06: **Weboberfläche: eigenes Einstellungsmenü (0.18.0).**
  Startseite zeigt nur die Boxen (passt ohne Scrollen, auch 390×844);
  Zahnrad → Reiter WLAN, MQTT, Trockner, Backup, Bootloader, WLAN-Modul,
  Fortschritt eines Vorgangs über Trockner/Backup/Bootloader. Im
  Hotspot-Einrichtungsmodus öffnet die Seite gleich den WLAN-Reiter.
* 2026-12-06: **Einstellungen als Modal mit Seitenleiste (0.18.1,
  Nutzerwunsch: zu viele Reiter).** `<dialog>` über der Startseite,
  Seitenleiste mit vier Einträgen (WLAN, Home Assistant, Trockner mit
  Vorgang/Firmware/Backup/Bootloader, WLAN-Modul), schmal nur Symbole.
  Eigenes Meldungsfeld im Modal (das der Startseite läge verdeckt).
* 2026-12-06: **Fortschrittsbalken je Abschnitt (0.18.2, Nutzerwunsch).**
  Bereich „Vorgang am Trockner“ entfernt. Firmware, Backup, Bootloader und
  WLAN-Modul zeigen beim Hochladen den Upload-Fortschritt (XHR,
  `upload.onprogress`; fetch kann das nicht) und beim Installieren/Lesen den
  des Moduls, danach Ergebnis/Fehler bis zum nächsten Vorgang.
* 2026-12-06: **Seitenleiste: „Firmware“ statt Trockner/WLAN-Modul (0.18.3,
  Nutzerwunsch).** Drei Einträge (WLAN, Home Assistant, Firmware); auf der
  Firmware-Seite WLAN-Modul zuerst, dann Trockner, Backup, Bootloader zuletzt.
* 2026-12-06: **Kopfzeile zeigt WLAN und IP (0.18.4, Nutzerwunsch).** Unter
  „Trockner verbunden“: „WLAN verbunden“ (grün) / „Hotspot aktiv“ /
  „WLAN getrennt“ (rot), darunter die IP-Adresse.
* 2026-12-06: **Sprachen und Presets in der Weboberfläche (0.19.0,
  Nutzerwunsch).** Konsole: `sprache [<kürzel>]`, `sprachen`, Statuszeile
  `@G sp=<kürzel>` vor `@S1`. ESP: `GET /api/sprachen`, `POST /api/sprache`,
  `sprache` im Status. Weboberfläche in allen 14 Sprachen (Nutzerentscheidung
  „Gerät + Web“: Auswahl stellt Display und Seite um, Seite folgt dem
  Display), neuer Seitenleisten-Eintrag „Sprache“; Schrift-Teilmenge um
  Latin Extended/Kyrillisch erweitert. Presets (Nutzerentscheidung „Auswahl
  in jeder Box“): Auswahl über Solltemperatur/Dauer, zeigt „Eigene Werte“,
  sobald die Werte von keinem Preset stammen. `esp32/test/test_web.py`
  prüft Texte und Presets gegen die Firmware.
* 2026-12-06: **Systemeinstellungen in der Weboberfläche (0.20.0,
  Nutzerwunsch).** Neue Seite „System“: Silent, Box-Erkennung, Display aus,
  °C/°F (Konsole `einstellung`, `@G` um `si be da fa v1 v2` erweitert,
  `POST /api/einstellung`, `geraet` im Status). Die Weboberfläche zeigt
  Temperaturen in der Einheit des Trockners und übernimmt dessen Vorgabe je
  Box; ein Start per Konsole/Web/MQTT merkt die Werte als Vorgabe (wie am
  Display). Zeitformat, Kalibrieren und Diagnose bleiben bewusst am Gerät.
* 2026-12-06: **Erstes Aufheizen am Gerät (0.20.0).** Box 1 auf 50 °C:
  25,7 → 50 °C in ~5 min (Rampe 5 °C/min eingehalten, Leistung 30–42 %),
  einmalig 51,1 °C Überschwinger, danach 50,0 °C ± 0,3 °C bei 25–33 %
  Leistung. Box abheben: Abbruch im nächsten Zyklus, Heizung 0.
* 2026-12-06: **Lüfter-Nachlauf leiser und bis 35 °C (0.20.1,
  Nutzerwunsch).** Nachlauf gedrosselt auf 50 % (PWM), Grenze 35 °C statt
  40 °C, Hysterese 2 °C; Trocknung und Fehler weiter voll.
* 2026-12-06: **Nachlaufgrenze zurück auf 40 °C (0.20.2, Nutzerwunsch).**
  Gedrosselter Nachlauf (50 %) am Gerät bestätigt. Neu an über 42 °C.
* 2026-12-06: **Veröffentlichung vorbereitet (Nutzerwunsch).** Neues Repo
  `e1-dryer-firmware` ohne Historie; englisches `README.md` (Funktionen,
  Hardware, Bauen, Installationswege, Stand, Lizenzen, Sicherheitshinweis).
  `firmware/werkzeuge/oeffentlich_exportieren.sh` erzeugt den Export aus HEAD
  (ohne `analysis/`, `rekonstruktion/`; Submodule als Verweis; ein Commit mit
  Tag) und prüft ihn, mit `--test` inkl. Tests. Herkunft der letzten vier
  Bilder eingetragen, `.vscode/` nicht mehr im Repo (lokale Pfade).
  `CLAUDE.md` wird nicht veröffentlicht (Nutzerentscheidung), `review.md`
  gelöscht (alle Befunde erledigt).
* 2026-12-06: **Wiki und GitHub-Repo (Nutzerwunsch).** Englisches Wiki in
  `wiki/` (Start, Software, WLAN-Modul, Weboberfläche, Home Assistant/API,
  Installation, Bauen, Debugging, Hardware) mit 28 Bildern: Display-Fotos
  aus `e1_bildschirmfotos OUT en` (neu: Option `en`), Web-Fotos per
  Mock-Server mit erfundenen Werten, Anschlussbilder englisch über
  `--englisch ZIEL` der Skripte in `hardware/werkzeuge/` (deutsche Bilder
  byte-gleich). Metadaten entfernt (nur IHDR/PLTE/IDAT/IEND). Repo
  github.com/Tortoc/e1-dryer-firmware privat angelegt, noch nichts gepusht.
* 2026-12-06: **Sollwert nach Box-Abbruch (0.20.3).** Beim Abheben der Box
  blieb der Sollwert stehen (Status/Web zeigten „Soll 50 °C“ im Zustand
  Bereit); jetzt wie beim Stoppen auf 0.

## Offen und Arbeitsregeln

* Keine Funktionsgleichheit oder Flash-Tauglichkeit behaupten: Ein großer Teil
  der Firmware und der sicherheitsrelevanten Pfade ist nicht rekonstruiert.
* Statisch weiter: Startup-/RAM-Initialisierung, GPIO-Mapping, Sensorfehler,
  Anzeigen, Schaltfunktionen, Timer, Zustandsmaschine, GZH-Integrität/Bootloader.
* Für jede abgeleitete Funktion Adressen, Evidenz, Unsicherheit und Tests
  dokumentieren. Ergebnisdateien reproduzierbar erzeugen; Originale erhalten.
* Ohne konkretes Board/MCU und Gerätemessung kann weder Kompatibilität aller
  Varianten noch tatsächliches Heizen, Abschalten und Wiederherstellen verifiziert
  werden. Code und Tests daher klar als Offline-Modelle kennzeichnen.
* Fortsetzung: diese Datei, `analysis/BEFUNDE.md`, `analysis/FUNKTIONSKARTE.md`
  und die Agentendokumentation lesen; nicht von vorne beginnen.
* Unmittelbar nächster Ansatz: Folgezweig der Zustandsmaschine inklusive
  `FUN_08024e4c`, `FUN_080297d8`, `FUN_08029970` und der PWM-Schreibstellen
  anhand von Instruktionen und RAM-Initialwerten schrittweise dokumentieren.
  Konkrete GPIO-Funktionen dürfen nicht aus einer einzelnen Tabelle geraten
  werden. Sensor-Antworten und interlock-Zweige als Simulation getrennt testen.
  Stand Sensorfehlerpfad: weder direkte Pfade (`analysis/sensor_fault_qemu/`)
  noch Zustandslogik (`analysis/state_fault_qemu/`) noch indirekte Aufrufer/
  ID-Byte-Leser (`analysis/indirect_calls/`) zeigen eine Erkennung.
  Scheduler-Erreichbarkeit, Pause und M-Code-Handler: `analysis/ui_scheduler/`,
  `analysis/pause_resume_qemu/`, `analysis/command_handlers/`. Als Nächstes:
  (1) QEMU-Test M106/M107 während eines Heizlaufs und Herkunft des
  Kommando-Ringpuffers (UART/USB/WLAN) sowie Wert von `O+0x4af`;
  (2) Schreibstellen der alternativen Sollwerte `O+0x374+4i` und von
  `S+0x14` (bestimmen, ob Pause/Stopp real weiterheizen können);
  (3) Erreichbarkeit von Bildschirm 0xa/0x1a und ob `0x0800b080` 0 liefern
  kann; Timer-Callback `0x0801c8b8` (Quelle/Interrupt) und weitere
  Watchdog-/Fehlerpfade; Nachbarfunktionen `0x08029508`/`0x080295dc`/
  `0x080296b0`.
* 2026-11-15: `analysis/REGLER_OFFLINE_BEFUNDE.md` ergänzt Instruktionsbefunde
  zur Reglerinitialisierung und zum gemeinsam verwendeten Zwischenzustand von
  drei Indizes. Ein isolierter Test prüft 13 Bitmusterzweige; er emuliert weder
  die FPU noch Hardware. Die Ghidra-Listingbereiche wurden entsprechend erweitert.
* 2026-11-15: Stopp-, Setter-, Regler- und Ausgangsvergleich anhand der
  Thumb-Instruktionen verknüpft (`analysis/steuerpfad/README.md`). Ein Stopp
  für Index 0/1 setzt das Setter-Auswahlbyte auf null; der nächste aktivierte
  Reglerlauf wählt damit den alternativen Sollwert, den der Stopp nicht löscht.
  Deaktiviert bleibt das alte Reglerergebnis erhalten. Der Skalierungs- und
  Ausgangsvergleichspfad garantiert allein keine physische Abschaltung.
  QEMU führt den Originalsetter und -regler mit synthetischem RAM aus: Grenzen,
  negatives Argument, Flags sowie ein Index-2-Beispiel mit nichtnull alternativem
  Sollwert und Ergebnis 255 bestehen. Das Beispiel führt weder den Stopp noch
  Sensorzugriffe aus und belegt keine erreichbaren Gerätewerte. Vollständiger
  Offline-Testsatz `sh rekonstruktion/test_all.sh` bestanden; keine Hardwareprüfung.
* 2026-11-15: Initialisierung von Regler und alternativem Sollwert weiter
  verfolgt: `analysis/steuerpfad/README.md` dokumentiert `0x08025044`, den
  Tabellenzeiger und die spätere Registrierung des Nichtnull-Zeigers an
  `O+0x3b4`. QEMU prüft den Original-Setter `0x08024f58` mit synthetischer
  Lookup-Tabelle und positiven sowie negativen Grenzen. Das negative Beispiel
  ist künstlich, kein Nachweis eines erreichbaren Gerätezustands. Ausführen:
  `sh analysis/qemu/test_original_functions.sh`; vollständige Offline-Suite:
  `sh rekonstruktion/test_all.sh`. Nächster Ansatz: alle Schreibstellen der
  alternativen Sollwertfelder und des Grenzwerts über Adress-/Zeigeranalyse
  ermitteln und `FUN_08024f8c` inklusive Fehlerpfad instruktionsseitig prüfen.
  Ein vollständiger Firmware-Build und die Board-, Bootloader- sowie Heizungs-
  und Abschaltvalidierung fehlen weiterhin; kein Test erlaubt Flashfreigabe.
* 2026-11-15: Float-Messwertfunktion `0x08024f8c` instruktionsseitig
  untersucht; `analysis/sensor_float/README.md` beschreibt Kanalwahl,
  Korrekturformel und Grenzen. `sh analysis/sensor_float/test.sh` führt den
  Originalcode mit zwei in einer temporären Payloadkopie ersetzten Leseraufrufen
  unter QEMU aus und prüft mit synthetischen Messwerten beide Kanäle, Grenzen
  und NaN-Zweig. Sensorbus und Fehlerverhalten werden nicht emuliert. Der Test
  ist in `sh rekonstruktion/test_all.sh` eingebunden. Das Steuerpfad-Listing
  wurde bis `0x0802503f` erweitert. Nächster Ansatz: tatsächliche Sensorleser
  und ACK-/Timeout-Pfade instruktionsseitig mit simulierten GPIO-Zuständen
  prüfen; Schreibstellen von Korrektur, Faktoren und Grenzwerten verfolgen.
  Weiterhin keine vollständige Firmware oder Validierung am Gerät.
* 2026-11-15: Originale Vierbyte-Leser `0x0800f4a8`/`0x0800f50a` in QEMU
  mit elf ersetzten Unterfunktionseinstiegen (nur temporäre Payloadkopie)
  ausgeführt. Test `sh analysis/sensor_bus_qemu/test.sh` prüft für beide
  Kanäle die gesamte Aufrufspur, vier rückgegebene Bytes und Prüfrückgaben
  0/1. Die Prüfrückgaben ändern die beobachtete Spur nicht. Dokumentation:
  `analysis/sensor_bus_qemu/README.md`; keine elektrischen Pegel oder echten
  ACK-Fehler simuliert. Der Test ist in der Offline-Gesamtsuite enthalten.
  Nächster Schritt: GPIO-/Bitband-Leser und ACK-Zeitgrenzen einzeln verifizieren
  und Schreibstellen der Korrekturfaktoren verfolgen. Kein Firmware-Build.
* 2026-11-15: Die beiden ACK-Polling-Routinen `0x0800d85c`/`0x0800d8ac`
  unter QEMU mit konstanten synthetischen Eingängen und Stubs für Warten/Stop
  getestet; Rückgabewerte, Stopaufruf, Konfiguration und Alias-Schreibwerte für
  beide Kanäle bestehen. Das Thumb-Listing zeigt Abbruch nach 251 hohen Reads,
  keine verifizierte reale Dauer. `analysis/sensor_ack_qemu/README.md` enthält
  Methode und Grenzen; `sh analysis/sensor_ack_qemu/test.sh` reproduziert den
  Test. GPIO-Bitband-Elektrik, dynamische Eingangswechsel und Geräteverhalten
  sind nicht emuliert. Die Offline-Gesamtsuite enthält nun auch diesen Test.
* 2026-11-15: Initialisierung der Korrekturwerte instruktionsseitig gefunden:
  Der Bereich ab `0x0802ad68` speichert Integer-Messwerte nach `0x20000010`
  und `0x20000014`, wobei `0x08024ed8` die alten Werte zuvor selbst liest.
  Initiales extrahiertes RAM zeigt beide Werte null; zwischenzeitliche
  Schreibzugriffe sind nicht ausgeschlossen. Ghidra-Referenzliste und Befunde:
  `analysis/sensor_float/README.md` und `calibration_refs.txt`. Der QEMU-Test
  `sh analysis/sensor_float/test.sh` prüft nun zusätzlich den originalen
  Integer-Messwertpfad mit vier ersetzt aufgerufenen Sensorlesern in einer
  temporären Kopie, einschließlich signed Division und 32-Bit-Überlauf.
  Nächster Ansatz: indirekte Schreibstellen und vorangehende Initialisierer
  nachverfolgen; keine Vollständigkeit der Literalsuche voraussetzen.
* 2026-11-15: Zusammengesetzter QEMU-Test der originalen Vierbyte-Leser und
  ACK-Routinen: Bei konstant synthetisch hohem Eingang wird vor jedem der drei
  folgenden Transaktionsabschnitte der Stopstub aufgerufen; der Leser setzt
  die Transaktion dennoch fort und übernimmt vier simulierte Bytes. Bei null
  läuft der Standardpfad. Beide Kanäle bestanden. Reproduktion und genaue
  Stub-/Hardwaregrenzen: `analysis/sensor_chain_qemu/README.md`; der Test ist
  in der Offline-Gesamtsuite. Keine Aussage über reale Sensor- oder Heizfehler.
* 2026-11-15: QEMU führt die vier originalen Integer-/Float-Sensordekoder
  `0x08009594`, `0x080095da`, `0x08009620`, `0x08009670` mit 60 synthetischen
  Kombinationen aus. Beide Bytesatzleser sind dazu in einer temporären Kopie
  durch einen Eingabestub ersetzt. Bitgenaue Float- und Integer-Ausgaben sowie
  die zweite Ausgabe bestehen. `analysis/sensor_decode_qemu/README.md` und
  `test.sh` beschreiben Grenzen und Reproduktion; in Gesamtsuite eingebunden.
  Nächste unabhängige Schritte bleiben indirekte Speicherzugriffe, reale
  Boardzuordnung und vollständige Fehler-/Abschaltpfade. Keine Ersatzfirmware.
* 2026-11-15: Beide originalen Byte-Leser `0x0800cbdc`/`0x0800cc44` in QEMU
  mit zeitlich per Wartestub vorgegebenen Eingangsbits getestet: alle 256 Werte,
  beide Kanäle und zwei Quittierungsargumente (1024 Fälle), einschließlich
  Aufrufzahl und GPIO-Konfiguration. Einzelheiten und Simulationsgrenzen:
  `analysis/sensor_bits_qemu/README.md`; in der Offline-Suite enthalten.
  Kein Nachweis echter elektrischer Signale oder einer funktionierenden Firmware.
* 2026-11-15: Originale Byte-Ausgabe `0x0800ccac`/`0x0800cd10` unter QEMU
  für alle 256 Werte und beide Kanäle getestet; der Wartestub beobachtet 25
  künstliche GPIO-Zwischenzustände je Fall. MSB-Reihenfolge, Taktfolge und
  Konfigurationsfeld stimmen mit den erwarteten Spuren überein. Reproduktion
  und Hardwaregrenzen: `analysis/sensor_write_qemu/README.md`; Test ist in der
  Offline-Gesamtsuite. Keine reale Timing- oder GPIO-Validierung.
* 2026-11-15: Vier originale Quittierungsroutinen unter QEMU mit simulierten
  GPIO-Aliasstellen geprüft. `0x0800d79c` schreibt Aliasadressen des zweiten
  Kanals, maskiert im GPIO-Konfigurationswort aber `0xc0000000`/`0x40000000`;
  die zweite Kanalroutine `0x0800d81c` nutzt dort `0x30000`/`0x10000`. Der
  untersuchte Vierbyte-Leser ruft `0x0800d79c` nicht auf (Argument stets 1),
  andere Aufrufer und Hardwarewirkung sind offen. Thumb-Beleg und Reproduktion:
  `analysis/sensor_response_qemu/README.md`, Listing `analysis/sensor_asm.txt`.
  Test in Gesamtsuite; keine echte GPIO- oder Gerätevalidierung.
* 2026-11-15: Ghidra-Referenzprüfung zum Konfigurationsmaskenunterschied:
  Alle sechs erkannten direkten Aufrufe von `0x0800cc44` übergeben laut
  Thumb-Listing Argument 1; die auffällige `0x0800d79c` wird nur bei Argument
  0 aufgerufen. Referenzliste `analysis/sensor_response_qemu/call_refs.txt`,
  reproduzierbares Skript und Grenzen in der dortigen README. Indirekte oder
  von Ghidra nicht erkannte Aufrufe bleiben möglich.
* 2026-11-15: `rekonstruktion/E1_Analyse/SensorKorrekturAnalyse.cpp` ergänzt
  ein isoliertes portables Bitmuster-Modell der Integer-Korrekturrechnung;
  Faktorwahl, Sensorzugriff und Fehlerprüfung bleiben ausdrücklich extern.
  Der QEMU-Test `analysis/sensor_float/test.sh` vergleicht 10000 deterministische
  synthetische Tripel beider Kanäle mit dem originalen `0x08024ed8`; der
  Hosttest prüft zusätzlich Extrem- und Vorzeichenfälle unter UBSan. Cross-
  Objektprüfung eingebunden. Das ist keine Ersatzfirmware oder Gerätefreigabe.
* 2026-11-15: Das rekonstruierte Modell `SensorDatenAnalyse.cpp` wird jetzt
  zusätzlich unter QEMU gegen beide originalen Integer-Dekoder verglichen:
  65536 Werte des ersten und eine Permutation aller Werte des zweiten
  Rohworts pro Kanal, 131072 Vergleiche. Reproduktion über
  `sh analysis/sensor_decode_qemu/test.sh`; nicht alle Rohwortpaare oder
  elektrische Sensorpfade sind abgedeckt.
* 2026-11-15: QEMU-Vergleich des bestehenden Sechsausgangsmodells gegen den
  Originalcallback `0x0801c8b8`: alle 101 regulären Phasen mit je 128
  künstlichen Eingabevektoren, 12928 Fälle. Original-Ausgangstreiber wird in
  temporärer, hashgeprüfter Payloadkopie durch protokollierenden Stub ersetzt.
  Kanalnummern, Zustände und Phase stimmen mit dem Modell überein. Test und
  Grenzen in `analysis/output_compare_qemu/README.md`; in Gesamtsuite enthalten.
  GPIO, Verbraucher und tatsächliche Zeitsteuerung sind nicht emuliert.
* 2026-11-15: Original-Ausgangsdispatcher `0x080266d4` instruktionsseitig
  untersucht und in QEMU für 390 synthetische Fälle mit Sperr-/GPIO-Stubs
  geprüft. Er begrenzt Indizes auf 0–10, vergleicht Cachebyte mit vollem
  32-Bit-Wert und schreibt bei Änderung oder Force; Speicherung nur als Byte.
  `analysis/output_dispatch_qemu/README.md` enthält Belege und Grenzen;
  `analysis/steuerpfad/steuer_asm.txt` wurde erweitert. Kein Nachweis realer
  Interrupt- oder GPIO-Funktion; Test in Offline-Gesamtsuite eingebunden.
* 2026-11-15: Isolierte Cacheentscheidung aus `0x080266d4` in
  `AusgangsCacheAnalyse.cpp` rekonstruiert; der QEMU-Dispatcher-Test vergleicht
  sie für die synthetischen gültigen Indexfälle mit dem Original. Kein GPIO,
  keine Sperre, keine Indexprüfung im Modell; Cortex-M4-Objektcheck eingebunden.
* 2026-11-15: Original-Registerschreibpfad `0x0800f020` samt Sprungzielen
  `0x0800a5da`/`0x0800a5de` anhand Thumb und QEMU untersucht: Argument 0
  schreibt Masken-Halbwort an Port+0x1a, jedes Nichtnullargument an +0x18.
  20 Kombinationen bestehen unter QEMU mit unmodifiziertem Payload und
  synthetischen Gastregisterworten. Reproduktion/Grenzen in
  `analysis/output_gpio_qemu/README.md`, Test in Gesamtsuite. Spezielle
  Register- und physische Pinwirkungen sind nicht emuliert.
* 2026-11-15: Kombinierter QEMU-Ausgangspfad mit Originalcallback, Dispatcher
  und Registerschreibfunktionen; nur zwei kritische Abschnitte ersetzt.
  1616 Läufe prüfen Phase, sechs Cachewerte, Schreibmasken und unterdrückte
  Wiederholungsschreibungen. Tabelle und Register sind künstlicher RAM; keine
  realen GPIO-Effekte, Gerätefrequenz, Interrupts oder Verbraucher emuliert.
  `analysis/output_chain_qemu/README.md` dokumentiert Reproduktion und Grenzen;
  Test in der Offline-Gesamtsuite enthalten.
* 2026-11-15: Isoliertes `AusgangsSkalierungAnalyse.cpp` rekonstruiert die
  zweistufige Integer-Ausgangsskalierung aus `0x08026ee4`, einschließlich
  32-Bit-Wrap und signed Division. QEMU vergleicht 10000 künstliche Eingaben
  beider Kanäle gegen den Originalpfad bei fest gewähltem erstem Faktor;
  zusätzlich 100/101-Grenze und vier signed Zeitdifferenz-/Wrapfälle geprüft.
  Sensor, Regler und Zeit sind gestubbt; übrige Faktorzweige nicht abgedeckt.
  Dokumentation `analysis/output_scale_qemu/README.md`; Host-UBSan-, QEMU- und
  Cortex-M4-Objektcheck sind in der Offline-Suite. Keine Gerätevalidierung.
* 2026-11-15: Der Originaltest `analysis/output_scale_qemu/test.sh` erweitert
  um 40 Grenzfallbeispiele für alle endlichen Faktorwege und spätere
  Überschreibung mit separatem Sensorwert in beiden Kanälen; außerdem ein
  Quiet-NaN-Fall unter QEMU-Standard-FPSCR. Gleichheit an Schwellen und
  unterschiedliche Werte in aufeinanderfolgenden Sensorlesungen sind enthalten.
  Sensor-/Zeit-/Reglerstubs bleiben; keine Aussage über reale FPU-Einstellungen
  oder Hardware. Einzelheiten in `analysis/output_scale_qemu/README.md`.
* 2026-11-15: Sensorfehler-Textspur bis zu Default-Zeigertabelle und Lookup
  verfolgt: englischer Tabelleneintrag 39 verweist auf `0x08034fc8`; unter
  bestimmten Bedingungen wird die 181-Eintrag-Tabelle nach `0x20000450`
  kopiert und anschließend durch externe Speicherinhalte überlagert.
  `analysis/sensor_error_trace/inspect_table.py` reproduziert statische Daten;
  QEMU prüft Lookup-Index 39 im direkten synthetischen Tabellenpfad. Es wurde
  kein direkter konstanter Lookup-Aufruf mit Index 39 im Pseudocode gefunden,
  jedoch variable Indizes; kein Beweis für Nutzung oder Nichtnutzung und keine
  Fehler-/Abschaltaussage. Details `analysis/sensor_error_trace/README.md`.
* 2026-11-15: GPIO-Eingangsleser `0x08026724` und konfigurationsabhängige
  Entscheidung `0x0802a6a0` mit unmodifiziertem Originalpayload unter QEMU
  geprüft. Im aktiven Zweig ergeben gesetzte Eingangsbilder für Kanal 0/1
  Rückgabe 0; Konfigurationswert 0 ergibt stets 1. Ungültige Kanäle im aktiven
  Zweig geben objektbezogenes 32-Bit-Muster zurück. Isoliertes Modell
  `EingangsFreigabeAnalyse.cpp` gegen Originalfälle verglichen; GPIO-Wörter
  synthetisch. Belege und Grenzen `analysis/interlock_qemu/README.md`; kein
  Nachweis realer Schalter, Polarität oder unabhängiger Sicherheitsabschaltung.
* 2026-11-15: Vier-Eintrag-Historie von `0x08029970` als isoliertes Modell
  `StoppHistorieAnalyse.cpp` rekonstruiert. QEMU vergleicht 560 synthetische
  Zustände einschließlich Zählersättigung, ungültiger Zähler- und Kanalwerte;
  drei Nebenfunktionen sind in temporärer Payloadkopie gestubbt. Das Modell
  führt keinen Stopp aus und beweist keine Abschaltung. Reproduktion und
  Speicher-/Testgrenzen: `analysis/stop_history_qemu/README.md`; Test und
  ARM-Objektcheck in der Offline-Suite.
* 2026-11-15: Original-Stopp, Sollwertsetter und Regler in einem synthetischen
  QEMU-Szenario zusammengesetzt. Für Kanal 0 und 1 bleibt bei konstruiertem
  alternativem Sollwert 10 dieser nach Stopp erhalten; bei künstlich weiter
  aktivem Regler und Sensorstub 0 ergibt der nächste Reglerlauf jeweils 255.
  Kein Ausgangstreiber wird ausgeführt; Erreichbarkeit, Zeitfolge und reale
  Abschaltwirkung sind nicht belegt. Methode und Einschränkungen in
  `analysis/stop_regulator_qemu/README.md`; Test in Offline-Suite.
* 2026-11-15: Erreichbarkeit des konstruierten Stopp-/Reglerszenarios weiter
  eingegrenzt. Einziger Ghidra-direkt erkannter Aufruf von `0x08024f58` ist
  die Initialisierung mit Wert 0; andere Speicher- und indirekte Schreibpfade
  sind nicht ausgeschlossen. QEMU testet originalen Konfigurationslader,
  Konstruktor, Stopp und Regler mit künstlichen SPI-Daten: ungültiger Marker
  führt im Test zu Default 80 und Alternativwert 0; gültiger Marker mit 35
  ebenfalls zu Alternativwert 0. Gültiger Marker mit -5 bleibt im Test bestehen
  und führt zu alternativen Werten -5 für Kanal 1/Index 2; Kanal-1-Stopp setzt
  dann auch das gewählte Feld auf -5. Mit künstlich aktivem Regler und
  Sensorwert 0 resultiert im geprüften Beispiel 0. Keine dieser SPI-Daten ist
  von einem realen Gerät; keine Aussage über reale Erreichbarkeit oder eine
  vollständige Schreibstellenliste. Details/Reproduktion/Stubgrenzen:
  `analysis/stop_reachability_qemu/README.md`; Test in Offline-Suite.
* 2026-11-15: Die synthetische Stopp-/Reglerfolge bis Scheduler und
  Ausgangsvergleich verlängert: Original-Stopp → `0x0801ba98` → Regler und
  Skalierung → Original-Ausgangsvergleich; bei konstruiertem Alternativwert 10,
  Reglerfreigabe, Sensorstub 0 und Zeitabstand 101 sieht der Ausgangsstub für
  den jeweiligen Kanal Wert 1. Sensor, Uhr, Warte-, Historien- und
  Ausgangsfunktionen sind gestubbt; Aufrufreihenfolge ist künstlich vorgegeben.
  Kein Beweis tatsächlicher positiver Alternativwerte, Gerätezeitfolge,
  Pinwirkung oder fehlender Gegenmaßnahmen. Näheres und Scheduler-Thumb-Kante:
  `analysis/stop_schedule_qemu/README.md`, direkte Referenzen in
  `analysis/stop_reachability_qemu/schedule_refs.txt`. Test in Offline-Suite.
* 2026-11-15: Stopp-/Regler-QEMU-Tests präzisiert: Statt Freigabefeld=1 wird
  Originalsetter `0x08025040` mit künstlichem Zeiger `O+0x3fc` ausgeführt;
  diese relative Registrierung entspricht dem Konstruktorlisting. Das Feld
  bleibt für die getesteten Stoppaufrufe erhalten. Der volle Konstruktor und
  andere spätere Schreibstellen sind nicht emuliert. Die drei Tests
  `analysis/stop_regulator_qemu/test.sh`, `stop_reachability_qemu/test.sh`,
  `stop_schedule_qemu/test.sh` bestanden.
* 2026-11-15: Sensorfehlerpfad instruktionsseitig verfolgt. Die Vierbyte-
  Leser `0x0800f4a8`/`0x0800f50a` verwerfen ACK-Rückgaben und liefern keinen
  Status. Dekoder und `0x08024f8c`/`0x08024ed8`/`0x08024eb0` prüfen weder
  Status noch Wertebereich; NaN ist aus dieser Kette nicht möglich. In den
  direkten Verbrauchern (`0x0801cd9c`, Regler `0x08024c18`, `0x08026ee4`,
  `0x080297d8`) wurde weder Fehlerzähler noch Grenzwert noch Fehlertext
  gefunden; kein direkter Lookup mit Index 39. QEMU führt die Kette vom
  Pegel bis zum Regler original aus, nur die Wartefunktionen sind gestubbt:
  Ein NACK ändert die Werte nicht. Konstant hoher Pegel ergibt 124,99/99 und
  Reglerausgang 0, konstant niedriger −40/0 und Ausgang 255 (synthetischer
  Sollwert 60). Das sind künstliche Pegel, keine Aussage über reale Sensoren,
  Heizung oder Hardwareschutz; indirekte Pfade bleiben möglich. Details,
  Referenzlisten und Reproduktion: `analysis/sensor_fault_qemu/README.md`.
  Der Test ist in `sh rekonstruktion/test_all.sh` eingebunden; die Gesamtsuite
  bestand.
* 2026-11-15: Zustandslogik `0x0801cd9c` unter QEMU mit simulierten
  Sensorfehlerpegeln ausgeführt (`analysis/state_fault_qemu/README.md`):
  Original-Scheduler `0x0801ba98` → Slot `O+0x113c` → `0x0801cd9c` →
  Start/Stopp/Setter/Box-Eingang → Regler `0x08024c18` und Skalierung
  `0x08026ee4` → 101 Aufrufe Ausgangsvergleich `0x0801c8b8`, Default-
  Konfiguration aus Originalcode `0x0802565c`/`0x080250c8`, RAM aus dem
  Initialblock; nur Warten, kritische Abschnitte, UI/Text, Historienhelfer,
  Schedulerwarten und Ausgangsdispatcher gestubbt. 50 Szenarioläufe bestehen.
  Ergebnis im Modell: konstant niedriger Pegel (−40 °C/0 %) heizt nach
  manuellem Start mit Regler 255, Skalierung 65 und Tastgrad 65/101 bis zum
  Zeitende (Default 4 h); einzige Abbrüche sind Zeitende, Box-Eingang und im
  Auto-Modus (`S+0xd4`, Default 0) `W2<25`. Konstant hoch (124,99/99) ergibt
  Regler 0, startet im Auto-Modus aber einen 4-h-Lauf (W2>50). NACK mit
  gültigen Daten ändert nichts. Regler überschreibt bei jedem Lauf
  `S+0x08/0x0c/0x10` mit 20/2/0. Indirekte Aufrufer und Leser
  (`analysis/indirect_calls/README.md`, `scan.py`, `FindDataRefs.java`):
  keine Codezeiger-Wörter auf Sensor-/Messfunktionen in Flash und RAM-Init;
  `0x0801cd9c` wird über `O+0x113c` (gesetzt `0x08028f26`) aus dem Scheduler
  aufgerufen, der nur aus der UI-Leerlaufschleife `0x0800b81c` erreicht wird.
  ID-Bytes `0x20000824…0x2000083b` (nur `0x0800ca20`) und Startwerte
  `0x2000031c/0x20000320` (nur Start `0x080297d8`) werden laut Ghidra,
  Konstantenverfolgung und Literalsuche nur geschrieben; QEMU-Überschreiben
  ändert nichts. Eine Sensorerkennung oder Temperaturanstiegs-/Laufzeit-
  überwachung ist im untersuchten Code nicht sichtbar. Alles sind
  Offline-Befunde mit künstlichen Pegeln und Zeitfolgen; reale Heizwirkung,
  Hardware-Schutz und nicht erkannte Pfade bleiben offen. Beide Prüfungen
  sind in `sh rekonstruktion/test_all.sh` eingebunden; die Gesamtsuite bestand.
* 2026-11-15: UI-Handle/Scheduler, RTOS-Tasks, Watchdog, Pause/Fortsetzen
  und Kommandohandler (Offline-Befunde, keine Gerätevalidierung):
  - `analysis/ui_scheduler/`: Firmware nutzt μC/OS-II-artige Tasks
    (`0x0800df78`): Start 10, GUI 0x35, Touch 4, Kommunikation/G-Code 5.
    Handle `0x2000089c` wird in `0x0801fe78` (`0x0801fe8c`) vor jeder
    modalen Dialogschleife `0x0800b81c` gesetzt und nur von `0x0801bb50`
    (Dialogende) bzw. Bildschirm 0xa gelöscht. Scheduler/Zustandslogik
    laufen bei GUI-Leerlauf auf allen Dialog-Bildschirmen; nicht bei
    dauerhaft beschäftigter GUI, auf Bildschirm 0xa (eigene WM-Schleife) und
    bei Handle 0 (Regler läuft, Zeitende/Box-Abbruch nicht). Regler,
    Skalierung, Zustandslogik nur im GUI-Task erreichbar. Watchdog
    (`0x40003000`, PR 6/RLR 2000) wird nur vom Kommunikationstask
    (`0x08027f2e`) nachgeladen, ein GUI-Stillstand löst ihn im untersuchten
    Code nicht aus. QEMU `sh analysis/ui_scheduler/test.sh` (33 Läufe) mit
    Original-Dialoglauf, Dialogende und Scheduler; Listen `ui_access.txt`,
    `ghidra_ui_refs.txt`, `task_reach.txt`.
  - `analysis/pause_resume_qemu/`: Pause `0x08029480` (einziger Aufrufer
    Touch-Knopf `0x0801b6aa`) setzt nur Sollwert/Auswahl 0, Status 2,
    Restzeit; Regler- und Ausgangswert bleiben bis zum nächsten Reglerlauf
    wirksam, danach entscheidet der alternative Sollwert `O+0x374+4c`
    (0 → aus; konstruiert 60 bzw. −5 mit Pegel niedrig → weiter 65 %).
    In der Pause keine Zeitende-/Box-Prüfung. QEMU 32 Läufe.
  - `analysis/command_handlers/` (nur statisch): M-Code-Handler `0x08016b90`
    aus Kommunikationstask/GUI; M206/M220/M221 schreiben
    `O+0x13a8..0x13b0`/`O+0x138c/0x1390` ohne gefundenen Leser; M7002 setzt
    `O+0x139e` (Meldung); M106/M107/M126/M127 schreiben Lüfterfelder
    `O+0x1374/0x1378` (Ausgänge 7/8), kein Temperatur-M-Code vorhanden.
  Umpriorisiert: RTOS-/Watchdog-Struktur zusätzlich untersucht, weil sie
  bestimmt, ob der Ausfall der Regel-/Abbruchlogik überwacht wird.
  Gesamtsuite `sh rekonstruktion/test_all.sh` bestanden.

* 2026-11-16: Eigene Firmware begonnen unter `firmware/` (C11, CMake).
  Hardwareunabhängiger Kern `firmware/core/`: Sensor-Umrechnung mit
  Plausibilitätsprüfung, PI-Regler mit Anti-Windup, Schutzlogik (Sensor-
  Timeout, Übertemperatur, wirkungslose Heizung), Kammer-Ablauf (Bereit/
  Trocknen/Pause/Fertig/Fehler), Sigma-Delta-Heiztakt. Host-Tests mit
  ASan/UBSan inkl. thermischer Ersatzkammer bestehen (`sh firmware/test.sh`),
  Cross-Build Cortex-M4F erfolgreich. Parameter sind Platzhalter. Framework
  (libopencm3 vs. STM32 HAL/LL) noch offen. Details: `firmware/README.md`.
* 2026-11-16: Plattformschicht STM32F401 mit ST LL + CMSIS (Submodule
  `firmware/third_party/`, Tags CMSIS_6 v6.4.0, cmsis-device-f4 v2.6.11,
  stm32f4xx-hal-driver v1.8.6). Startcode/Systemdatei von ST, eigenes
  Linkerskript (Startadresse per `E1_FLASH_START`), Takt HSE 25 MHz → 84 MHz
  mit Rückfall HSE-Bypass/HSI, SysTick 1 ms, USART1-Debug + RAM-Logpuffer,
  `PB8`/`PB9` sofort 0, Fault-Handler schalten Heizung ab. Lebenszeichen-
  Firmware baut ohne Warnungen; Gerätetest steht aus. `firmware/werkzeuge/
  lies_log.sh` liest den Log per SWD ohne Reset (ungetestet).
* 2026-11-16: Ältere Updates 1.1.5/1.1.8 (vom Nutzer aus dem Internet)
  entschlüsselt und integritätsgeprüft; 1.1.8 = Community-Basis (identischer
  Payload). Details `analysis/BEFUNDE.md`, Abschnitt „Ältere Updates“.
  `.gitignore` schließt jetzt alle Versionsordner `/v[0-9]*/` aus.
* 2026-11-16: Funktionsvergleich 1.1.8 ↔ 1.2.0 (`analysis/versionsvergleich/`):
  986/1015 Funktionen zugeordnet, 971 strukturgleich. Steuerung (Regler,
  Skalierung, Ausgänge, Start/Stopp/Pause, Interlock, Sensorik, Watchdog)
  inkl. Konstanten unverändert. Geändert: SPI-Flash-Layout (Einstellungen
  `0x300000` → `0x3F0000`, Ressourcen ab `0xA0000` → ab 0), Oberfläche
  (Layouts je Sprache, Bildgröße 500 → 800). Befund: Box-Erkennung ist eine
  Nutzereinstellung (`+0x10c`, „Intelligent Control“).
* 2026-11-16: Vergleich 1.1.5 ↔ 1.1.8: 994/1014 strukturgleich, Steuerung
  über alle drei Versionen identisch. Neu in 1.1.8: UART-Befehlsempfang
  (`M105` …) und eine Einstellungsliste mit 4 statt 3 Einträgen (vermutlich
  Trocknungshistorie). Details `analysis/versionsvergleich/README.md`.
* 2026-11-16: Bedienoberfläche mit LVGL v9.6.0 (Submodul) unter
  `firmware/ui/`, PC-Simulator (SDL2) und Bildschirmfotos unter
  `firmware/sim/`, UI-Test `test_ui`. Nutzerentscheidungen: Layout nah am
  Original mit eigenen Grafiken, unabhängig von KrabeUI, LVGL + SDL2.
  `lv_font_conv` per npx wurde vom Auto-Modus blockiert; Schriften stattdessen
  mit eigenem Pillow-Konverter erzeugt. Nur die sichtbare Seite wird
  aufgebaut (Heap-Spitze 51 → ~25–30 KiB); Seitenwechsel aus Ereignissen
  verzögert (lv_async_call). Gerätebild-Messung: Flash ~188 KiB, RAM
  ~58,8 KiB (F401xC eng). Bildschirmfotos `firmware/ui/bilder/`.
* 2026-11-16: UI-Überarbeitung nach Nutzerwünschen: „Voreinstellungen“ statt
  „Empfehlungen“; Box-Erkennung abschaltbar (Kern: `box_erkennung`); Box
  während eines Laufs abgenommen → Lauf endet (Kern: `abbruch_durch_box`),
  Dialog „Box N: Nicht erkannt. Heizung wurde deaktiviert.“ mit OK;
  Fertig-Text „Die Heizung wurde abgeschaltet.“; Zeitformat-Einstellung
  (Standard 24 h, noch ohne Uhr); −/+-Knöpfe statt Drehrollen (Roller-Widget
  abgeschaltet, Gerätebild jetzt ~185 KiB Flash / 58 KiB RAM). Tests erweitert.
* 2026-11-16: Startbild mit Nutzer-Logo (`firmware/ui/logo/`): Vorlage per
  Helligkeit×Alpha, Schwellwert und Medianfilter freigestellt, A8 142×160 px
  (≈ 22 KiB), eingefärbt gezeichnet; `e1_ui_startbild_zeigen()`, 2 s im
  Simulator/Gerätebild. Gerätebild jetzt ≈ 212 KiB Flash.
* 2026-11-16: Vollständige Firmware ohne Gerät (ohne USB-Update):
  Kernmodule (Einstellungen + A/B-Speicher mit CRC, Touch-Kalibrierung,
  Auto-Trocknen, Software-I²C/HDC1080, XPT2046, LCD-Startsequenzen aus dem
  Original per ID-Auswahl `0x0802ac84`), Anwendung `app/e1_app.c` mit HAL
  (`app/e1_hal.h`), PC-HAL `sim/hal_sim.c`, Geräte-HAL
  `platform/stm32f401/hal_geraet.c` (Display 8080, Touch, Sensoren, TIM4-
  Ausgänge mit Abschaltung bei veraltetem Wert, SPI-Flash nur 0x3FE000–
  0x3FFFFF beschreibbar, IWDG), UI-Seite Steuerung, Kalibrierbildschirm,
  `flashen.sh`/`wiederherstellen.sh` (Backup-Pflicht, nicht ausgeführt).
  9 Host-Tests bestehen; `e1_firmware` ≈ 227 KiB Flash / 57 KiB RAM.
* 2026-11-16: Vorbereitung Gerätetest: (1) Diagnose-Seite (langer Druck auf
  Firmware-Zeile; Hardwaredaten live, Testschalter PB10/PB12/PB13/PB14,
  Heizung gesperrt; Test `test_diagnose`). (2) `firmware/werkzeuge/
  gzh_packen.py`: alle drei Originalupdates werden byte-gleich neu verpackt;
  `test.sh` baut die 0x08008000-Variante und erzeugt `build/arm-boot/
  update.GZH` (Prüfwort laut `verify_gzh_integrity.py` korrekt). (3) 28-px-
  Schrift auf Ziffern/Einheiten/16 Symbole gekürzt, LVGL-Heap 38 KiB (Spitze
  ≈ 26 KiB): Flash 213.6 kB → passt hinter den Bootloader eines F401xC.
* 2026-11-16: (1) Review Geräte-HAL: XPT2046-Anschlagwerte verworfen (sonst
  „Dauerdruck“ ohne Touch), Kalibrierung bricht nach 30 s ohne Berührung ab,
  IWDG 2 s nominal (≥ 1,36 s bei LSI 47 kHz), Hintergrundlicht erst nach dem
  ersten Bild, LCD-Wartezyklen einstellbar (PC13–15 langsam), Zähler für
  Speicherfehler, SPI-Flash-Statusregister geloggt. (2) Update-Auslöser:
  Original setzt kein Kennzeichen, M6040 = Systemreset; Referenz-Bootloader
  sucht bei jedem Start nach `update.GZH` (Doku `analysis/community_boot/
  README.md`). Eigene Firmware: System → „Firmware-Update“ (Neustart), Packer
  prüft Grenze 0x38000. (3) `hardware/backup_tools/auswerten.sh` +
  `bootloader_pruefen.py` (+ Test) + `analysis/SeedThumbPointers.java`;
  End-to-End mit synthetischem Backup geprüft (Version erkannt, Merkmale,
  Ghidra findet die Bootloader-Hauptfunktion).
* 2026-11-16: v0.6.0 committet. Serielle Konsole (`app/e1_konsole.c`,
  USART1 115200 8N1 mit Empfangs-Interrupt/Ringpuffer, im SDL-Simulator über
  stdin): status/M105, diag, touch, stopp, test an|aus, ausgang PBxx,
  neustart; kein Heizbefehl, Testmodus sperrt die Heizung, nur ohne Trocknung,
  endet bei Trocknungsstart bzw. nach 5 min. Test `test_konsole`; 9 Tests
  bestehen, `update.GZH` 219 148 Byte (< 0x38000).
* 2026-11-16: Veröffentlichungsprüfung `firmware/werkzeuge/
  veroeffentlichung_pruefen.py` (in `test.sh`): privat = `analysis/`,
  `rekonstruktion/`; Fehler = Quelltext ohne SPDX, Originaldateien; Prüfen =
  Ghidra-Bezeichner, ≥ 3 Originaladressen, bekannte Übernahmen; Herkunft
  der Bilder. SPDX-Köpfe ergänzt: `hardware/backup_tools/*`,
  `hardware/werkzeuge/annotate_debug_header.py`, 8 generische Werkzeuge in
  `analysis/` (Ghidra-Skripte, GZH-Prüfung). Schriften: SPDX `OFL-1.1`,
  Lizenztexte Montserrat/FontAwesome in `firmware/ui/schriften/lizenzen/`.
  Ergebnis: 0 Fehler, 6 zu prüfen, 26 Bilder mit Herkunftsangabe.
* 2026-11-16: Display-Abschaltung: Steuerung → „Display aus nach“ nie/1/5/
  10/30 min (Standard nie, Einstellungsbyte 3, alte Stände = nie). Ruhezeit
  in Anwendungszeit, Bedienung über LVGL-Ruhezeit erkannt; im Dunkeln weckt
  eine Berührung nur (`lv_indev_wait_release`), neue Meldung weckt, nie
  während der Kalibrierung. `e1_hal_hintergrundlicht` jetzt in `e1_hal.h`
  (Simulator: Fenstertitel „DISPLAY AUS“). Tests `test_display_aus`,
  `test_speicher` erweitert; 9 Tests bestehen.
* 2026-11-16: Sicherheitsreview Heizpfad. Befund 1 (schwer): Referenz-
  Bootloader springt mit `CPSID i` (`FUN_080041fc` → `FUN_080001b2`), die
  Firmware gab Interrupts nie frei → nach USB-Update kein SysTick/TIM4,
  Watchdog-Neustart alle 2 s (Heizung bliebe aus). Behoben:
  `nach_bootloader_aufraeumen()` (IRQs/NVIC/SysTick löschen, USB-OTG
  zurücksetzen), `__enable_irq()` am Ende von `e1_plattform_init`.
  Befund 2: `takt_init` konfigurierte PLL/HSE um, während ein Bootloader sie
  als Systemtakt nutzen kann → erst auf HSI, PLL aus (`auf_hsi`).
  Befund 3: Frist „kein frischer Heizwert“ hing am SysTick → jetzt in
  TIM4-Paketen gezählt (100 × 10 ms). Befund 4: `e1_warten_us` hing ewig,
  wenn DWT-CYCCNT steht → Schleifenobergrenze. Kern geprüft (Heiztakt
  begrenzt, Sensor 0x00/0xFF = keine Antwort, Übertemperatur absolut 90 °C,
  Fault-Handler schalten Heizung aus). Rest-Risiko: PB8/PB9 hochohmig nach
  Reset/im Bootloader → Prüfpunkt in `hardware/PINBELEGUNG.md`.
* 2026-11-16: QEMU-Startprobe `firmware/werkzeuge/qemu_startprobe.sh`
  (`qemu-system-arm` 11.1.3, Maschine `netduinoplus2`; neue Abhängigkeit,
  vom Nutzer installiert; in `test.sh`, falls vorhanden): Variante direkt
  (`build/arm`) und hinter Ersatz-Bootloader `werkzeuge/qemu/boot_stub.S`
  (CPSID i, VTOR, Sprung nach 0x08008000, `build/arm-boot`). Prüft Banner,
  Konsole (`status`, `diag`) und Zyklen > 0. Befund 5: Lesen von
  Flashgröße/UID (`0x1FFF7A..`) löste in QEMU einen BusFault aus (Fault-
  Handler griff korrekt) → nur noch bei bekannter STM32F4-DEV_ID (schützt
  auch bei Nachbau-Chips). Beide Varianten ok; Gegenprobe ohne
  `__enable_irq()` schlägt erwartungsgemäß fehl. QEMU bildet RCC/GPIO/DWT
  nicht nach (Takt „HSI ohne PLL“, Display/Sensoren fehlen) – das prüft nur
  das Gerät.
* 2026-11-17 (in Arbeit): Erster SWD-Versuch am Gerät. Verkabelung Variante A,
  6 Leitungen (RST, GND, TCK, GND, DIO, 3V3). `check_setup.sh` bereit
  (ST-Link V2J37S7). `identify.sh`: „init mode failed“ bei 480/100 kHz,
  Target voltage 3,23 V; `st-info --probe`: „Failed to enter SWD mode“.
  Nächste Schritte nach Fehlersuche in `hardware/backup_tools/README.md`:
  Kabel prüfen (TCK/DIO), RST1 gedrückt halten, BOOT0-Brücke.
  Zweiter Versuch: auch 25 kHz und ohne Reset (`reset_config none`)
  „init mode failed“, Target voltage 3,22 V.
  Dritter Versuch: unverändert. `st-info --probe --connect-under-reset`
  meldet zusätzlich „NRST is not connected“ (RST-Leitung kommt nicht an:
  Klon-RST nur SWIM, falscher Pin oder Platine ohne Spannung).
  Fotos der Verkabelung geprüft: Header richtig (weiß Pin 1 RST, schwarz 2
  GND, braun 6 TCK, rot 7 GND, orange 8 DIO, gelb 9 3V3; Pin 1 an der Seite
  des Display-Flachsteckers). ST-Link-Seite nach Reihen plausibel (Reihe 1
  weiß+braun, Reihe 2 nur orange, Reihe 3 schwarz+rot, Reihe 4 gelb, 5 V frei).
  Eine LED auf der Platine leuchtet. Nächster Schritt: RST1 von Hand bzw.
  BOOT0-Brücke (Originalfirmware belegt vermutlich PA13/PA14).
  RST1 von Hand: SWD-Verbindung steht! DBGMCU_IDCODE 0x0015a433 → STM32F401xD/E,
  CPUID 0x410fc241 (Cortex-M4 r0p1). Reset+Halt scheiterte (Taster hielt den
  Chip im Reset), daher Flashgröße/UID/OPTCR = 0 (ungültig, kein RDP-Befund).
  Nächster Versuch: verbinden bei gedrücktem RST1, Vector Catch (DEMCR) setzen,
  Halt nach dem Loslassen abwarten. Erkenntnis: RST-Pin des ST-Link-Klons
  zieht NRST nicht.
  Manueller Halt geklappt: PC 0x080001d8 (Reset-Vektor), Flash 512 KiB
  (→ STM32F401xE), OPTCR 0x0fffaaed → **RDP Level 0**, kein Schreibschutz,
  Software-Watchdog. `dump_flash.sh` scheiterte danach: `reset halt` gab
  ohne wirksames NRST nur C_HALT frei, Firmware lief an. Behoben mit
  `E1_RESET_MANUELL=1` (`e1_manual_halt` in `e1_procs.tcl`, DEMCR in der
  Sicherheitsprüfung erlaubt, Tests ok). Nächster Schritt: Abzug mit
  `E1_RESET_MANUELL=1 sh hardware/backup_tools/dump_flash.sh`.
  Abzugsversuch 2: `mmw` fehlt in diesem OpenOCD-Build („invalid command
  name“) → Halt scheiterte, Firmware lief an (auch e1_freeze_watchdog wäre
  betroffen gewesen). Ersetzt durch `e1_rmw32` (read_memory/write_memory,
  feste Adressliste 0xE0042008/0xE000EDFC); Sicherheitstest prüft genau eine
  write_memory-Stelle mit dieser Liste. Tests ok. Nächster Schritt: Abzug
  erneut mit RST1.
* 2026-11-17: **Flash-Backup erledigt** (`E1_RESET_MANUELL=1`, RST1 von Hand):
  `hardware/backup/20261117-174824/`, flash 512 KiB SHA-256 8f8bef10…4112,
  2 Durchgänge identisch, OTP und Option Bytes mitgesichert. UID
  00130045-31313913-43574e41. Bootloader (32 KiB) identisch mit der
  Community-Referenz; Anwendung ab 0x08008000 weicht von der 1.2.0-Payload ab
  (laut Geräteanzeige ist 1.1.8 installiert). Frei: 0x08034000–0x0807ffff. Nächster Schritt:
  `auswerten.sh`.
* 2026-11-17: `auswerten.sh`: installierte App 100 % gleich v1.1.8 (1.1.5
  47 %, 1.2.0 9 %); Bootloader mit allen GZH-Merkmalen (update.GZH, Magic
  0xa9b0c0d0, XOR 0xef3d4323, App 0x08008000, USB-MSC), Wort 0x08007FFC = 0.
  Pseudocode `bootloader_decompiled.c` im Backup-Ordner. Nächster Schritt:
  Ablauf mit `analysis/community_boot/README.md` abgleichen.
* 2026-11-17: Startadresse festgelegt: `0x08008000` (Bootloader bleibt).
  `test.sh` baut `e1_firmware` und `e1_lebenszeichen` in `build/arm-boot`;
  `flashen.sh`/`lies_log.sh` nutzen diese. Flash-Skripte mit
  `E1_RESET_MANUELL=1`: erst `identify.sh` (Kern anhalten per RST1), dann
  OpenOCD mit `reset_config none` (SYSRESETREQ + Vector Catch). `test.sh` ok
  (9 Host-Tests, QEMU direkt + Bootloader). Nächster Schritt: Lebenszeichen
  flashen (Nutzer: RST1, Netz gezogen).
* 2026-11-17 (in Arbeit): Lebenszeichen (0x08008000) geflasht, „Verified OK“;
  abschließendes `reset run` meldete Fehler. Danach keine SWD-Verbindung
  (`lies_log.sh`: init mode failed), obwohl Lebenszeichen PA13/PA14 nicht
  anfasst. Diagnose: RST1-Halt, dann Hardware-Breakpoints Reset_Handler
  (0x08008a4c) und main (0x08008208) – läuft der Bootloader-Sprung, bleibt
  SWD danach erhalten? Skript im Scratchpad (`trace_start.tcl`).
  Befund Trace: Nach dem Halt am Reset-Vektor des Bootloaders reißt SWD ab,
  **bevor** der App-Reset_Handler erreicht wird → der Original-Bootloader
  selbst sperrt SWD (nicht erst die Originalanwendung). Verdacht:
  GPIO-Tabelle `FUN_08000b7c` (11 Pins, RAM 0x200001cc) schaltet PA13/PA14
  auf GPIO. Folge: Eigene Firmware muss PA13/PA14 beim Start wieder auf
  AF0 (SWD) setzen. Prüfung: Tabelle am Breakpoint 0x08000b7c auslesen.
  Bestätigt am Breakpoint 0x08000b7c: GPIO-Tabelle des Bootloaders (RAM
  0x200001cc) = PB8, PB9 (Ausgang 0), PD2, PB7, **PA14, PA13** (Eingänge),
  PB10, PB12–PB15. Fix: `swd_freigeben()` in `nach_bootloader_aufraeumen()`
  (PA13/PA14 zurück auf AF0, Reset-Pulls). `test.sh` ok. Das `reset run`
  nach dem Flashen meldet einen Fehler, weil der Bootloader SWD sofort
  sperrt – harmlos. Nächster Schritt: Lebenszeichen neu flashen (RST1).
* 2026-11-17: **Lebenszeichen läuft am Gerät** (0x08008000 hinter dem
  Original-Bootloader): HSE-Quarz 25 MHz, SYSCLK 84 MHz, IDCODE 0x0015a433,
  512 KiB, PB8/PB9 aus, „lebt N s“. Weitere Befunde/Fixes: Flash-Skript
  wiederholt den RST1-Halt bis 20 s und überspringt ihn, wenn SWD schon
  erreichbar ist (eigene Firmware). ST-Link liest bei laufendem Kern
  SRAM/Flash/Peripherie nur als 0 (PPB geht; DBGMCU_CR=7 hilft nicht) →
  `lies_log.sh` hält den Kern kurz an. `DBG_SLEEP` wird trotzdem gesetzt.
* 2026-11-17: Vollständige Firmware am Gerät: SPI-Flash JEDEC 0x684016,
  Display ILI9488, Oberfläche sichtbar; Touch aus, weil HSE im Quarzmodus
  PH1 (Touch-CS) belegt. Versuch „HSE-Bypass zuerst“ (wie Original): Display
  dunkel, SWD unerreichbar → zurückgenommen (Quarz zuerst). Offen: Y1 Quarz
  oder Oszillator? Welche Touch-Variante? Wiederherstellen per RST1.
  Wiederherstellung: Unter RST1 keine SWD-Verbindung mehr (124 Versuche,
  auch nach Stromlos-Machen; Ursache unklar – Taster/Timing?). Mit BOOT0 auf
  3,3 V sofort verbunden (PC 0x1fff16ee, ST-ROM-Bootloader, OPTCR
  unverändert) → Firmware mit Quarzmodus zuerst geflasht, „Verified OK“.
  Y1 laut Foto: 4-Pad-SMD-Quarz mit Lastkondensatoren → PH1 = OSC_OUT,
  resistiver Touch mit CS an PH1 unmöglich; Touch-Variante offen.
* 2026-11-17: Touch-Klärung. Bootloader am BP 0x08000b7c gelesen: RCC_CR
  0x03038a83 (HSE **Quarz**, kein Bypass), PLLCFGR 0x07415419 (M25 N336 P4
  Q7) → Y1 ist Quarz, PH1 nicht als GPIO nutzbar. Diagnose kapazitiv
  (PD13/PB15/PD11, 0x5D/0x14/0x38): keine Antwort, PB15 liegt fest auf 0
  (laut Bootloader-Tabelle Ausgang) → kapazitive Variante unwahrscheinlich.
  Nächste Diagnose (gebaut, noch nicht geflasht): XPT2046 ohne CS-Steuerung
  (CS evtl. fest GND) – Temperatur-/Hilfskanäle loggen.
  Ergebnis XPT ohne CS: TEMP0 740/743, Z1 0, Z2 4089, X 0, Y 4095 → Chip da,
  CS fest GND, nicht berührt. Umgesetzt: `touch_init()` steuert CS nur bei
  HSE-Bypass/HSI über PH1, sonst gar nicht; Anwesenheit über TEMP0;
  kapazitive Diagnose wieder entfernt. Tests ok. Nächster Schritt: flashen,
  Kalibrierung am Display (3 Kreuze) durch den Nutzer.
* 2026-11-17: **Vollständige Firmware läuft am Gerät**: Display ILI9488,
  SPI-Flash, Touch XPT2046 (CS fest), Kalibrierung und Bedienung vom Nutzer
  bestätigt. Version 0.7.3 (Gerätefixes gebündelt).
* 2026-11-17: Sensoren am Gerät (beide angesteckt): Temperatur plausibel,
  Feuchte beide ca. 7 %rF über einem Raum-Hygrometer. Umrechnung ist
  identisch mit dem Original (HDC1080-Formel) → kein Rechenfehler; Ursache
  Sensor-/Referenztoleranz offen. Nutzerentscheidung: so lassen, kein Offset.
* 2026-11-17: Am Netz (3V3 vom ST-Link getrennt), Diagnose-Seite: PB12 =
  Lüfter Kammer 1, PB14 = Lüfter Kammer 2 (Vermutung bestätigt, 1 = an),
  PB13 = Lüfter am Kühlkörper. Eigene Firmware hält PB13 fest auf 0; das
  Original schaltet PB13 (0 bei Start, 100 bei Stopp/Soll erreicht,
  60-s-Zyklen) → Verhalten klären. PB10 offen.
  PB10: keine Reaktion, ein Lüfter-Steckplatz ist unbestückt. PB13
  (Kühlkörper) neu gesteuert (Nutzerentscheidung „sicherer“): an bei
  Trocknung/Pause/Heizung, 5 min Nachlauf (`kuehler_pflegen` in e1_app.c,
  Test `test_kuehler`). Tests ok. v0.7.4 geflasht, läuft (Einstellungen
  und Kalibrierung erhalten).
* 2026-11-17: Kammerlüfter-Nachlauf (Nutzerwunsch): nach Trocknungsende/
  Pause/Stopp mindestens 60 s (`luefter_nachlauf_ms`), darüber hinaus wie
  bisher, solange > 40 °C. Tests angepasst/ergänzt (`test_nachlauf_kalt`),
  alle ok. Box-Schalter: im Entwicklungsbuild aus (PA13/PA14 = SWD) –
  Vorgehen mit Nutzer klären.
  Box-Schalter (Nutzerentscheidung Variante 1): `E1_BOX_SCHALTER` jetzt ON,
  Aktivierung erst nach `E1_SWD_FENSTER_MS` (30 s) in `e1_hal_box()`.
  `flash_gemeinsam.sh`: hält den Kern per `reset halt` (SYSRESETREQ) an,
  wartet sonst bis 60 s auf das Fenster nach einem Neustart; RST1-Weg nur
  noch mit `E1_ANHALTEN=taster`. Tests ok, noch nicht geflasht.
* 2026-11-17 (Sessionende): Auf Nutzerwunsch Originalfirmware aus dem Backup
  zurückgespielt (`wiederherstellen.sh`, kompletter Flash, „Verified OK“),
  damit das Gerät nutzbar bleibt. v0.7.5 (Box-Schalter mit SWD-Fenster,
  Lüfter-Nachlauf 1 min) ist gebaut, aber noch nicht am Gerät getestet.
  Nächstes Flashen: Originalfirmware sperrt SWD → BOOT0-Brücke (bewährt)
  oder `E1_ANHALTEN=taster`.
* 2026-11-17: Nutzer: eigene Firmware heizte am Gerät anfangs zu schnell.
  Sollwert-Rampe 5 °C/min eingebaut (`rampe_schritt` in kammer.c, Start ab
  letzter Ist-Temperatur, auch beim Fortsetzen). Test `test_rampe` (starke
  Ersatzheizung 30 °C/min: nach 2 min 31–37 °C, kein Überschwingen über
  61,5 °C bei Soll 60). Alle Tests ok. v0.7.6, noch nicht geflasht.
* 2026-11-17: Plan WLAN-Modul `esp32/README.md` (ESP32-S3-Zero; Phase 1
  UART-Steuerung, Phase 2 Update als USB-Stick-Nachbildung über den
  Chitu-Bootloader, Phase 3 Recovery über den ROM-Bootloader mit BOOT0/NRST).
* 2026-11-17: WLAN Phase 1, STM32-Seite: Konsolenbefehle start/pause/weiter/
  quittieren und `st` (@S-Zeilen) in `e1_konsole.c`, Test
  `test_konsole_maschine`; alle Tests ok. Nächster Schritt: ESP-IDF-Projekt
  `esp32/` (ESP-IDF v5.5.3 unter ~/esp/esp-idf vorhanden).
* 2026-11-17: ESP-IDF-Projekt `esp32/` (ESP32-S3, IDF 5.5.3): Protokoll-Parser
  mit Host-Test, UART-Link-Task (Status alle 2 s, Befehlsschlange), WLAN mit
  Hotspot-Fallback, HTTP-API + Testseite, MQTT + HA-Discovery, OTA. Build ok
  (0,93 MB, 38 % frei), ungetestet. `sh esp32/test.sh`.
* 2026-11-17: WLAN-Modul erweitert: Ersteinrichtung über Hotspot (Captive-
  Portal-DNS, Netzsuche, Speichern erst nach Erfolg, Hotspot 2 min danach
  aus), Weboberfläche im Display-Stil (Montserrat-Teilmenge), Phase 2
  USB-Stick-Nachbildung (`e1_update.c`, esp_tinyusb ~1.7, FAT `usbstick`),
  GZH-Prüfung `e1_gzh.c` (Host-Test), `gzh_packen.py` mit CRC32-Schlüssel.
  Alle Tests ok, ESP-Build 1,04 MB. Ungetestet am Gerät.
* 2026-11-17: Nutzer: Update nur über UART. USB-Stick-Nachbildung entfernt
  (esp_tinyusb raus). Neu: `e1_an3155.c` (AN3155, Host-Test gegen
  nachgebildeten Bootloader), `e1_stm32.c` (BOOT0 GPIO6, NRST GPIO7 Open-
  Drain, UART 8E1, Sektoren ab 0x08008000, Vergleich, Backup lesen/hoch-/
  runterladen, Wiederherstellen), Partitionen OTA 2×1,25 MB + `bilder` 1 MB.
  Tests ok, Build 0,97 MB. Ungetestet am Gerät.
* 2026-11-18: Review UART-Flash-Strecke (`e1_an3155.c`, `e1_stm32.c`,
  Übergabe in `e1_link.c`, Upload/Download in `e1_web.c`). AN3155-Protokoll
  (Prüfsummen, Erase-Formate, Timeouts, Sync/NACK) korrekt. Behoben:
  „Backup erstellen“ ließ das alte Backup bis zum Ende gültig, obwohl die
  Partition schon gelöscht war → bei Abbruch galt ein halbes Backup als
  gültig (Download/Wiederherstellen inkl. Sektor 0); jetzt vorher ungültig.
  Upload macht die Länge vor dem Löschen ungültig (Stromausfall). Installieren
  und Wiederherstellen prüfen die Vektortabelle in der Partition erneut.
  Backup-Download bricht bei Lesefehler ohne Abschluss-Chunk ab (keine
  abgeschnittene Datei, die vollständig wirkt). Tests + ESP-Build ok.
* 2026-11-18: Veröffentlichung entschieden (STATUS.md). Display-Startsequenzen
  aus dem Original ersetzt: eine eigene Minimalsequenz für ILI9488, ST7796
  und ILI9486 (Reset, Sleep Out 120 ms, COLMOD 0x55, MADCTL MY|MX|MV|BGR,
  Normal Mode, Display On), sonst Werksvorgaben. ILI9486 hatte im Original
  MADCTL 0xA8 plus SS in 0xB6; SS spiegelt wie MX die native X-Achse, daher
  gleiche Ausrichtung erwartet (ungetestet). Am Gerät zu prüfen: Bild,
  Ausrichtung, Farben, Kontrast/Flimmern (Gamma, VCOM, Bildrate jetzt
  Werkswerte). Veröffentlichungsprüfung ohne Befund. Tests ok.
* 2026-11-18: Checkliste `esp32/INBETRIEBNAHME.md` (Teil A ohne Netz: ESP per
  USB, STM32 über ST-Link-3V3, Backup lesen und mit PC-Backup vergleichen,
  Installieren, Zurückspielen als Notweg-Test; Teil B Einbau mit festem
  5-V-Step-down, Heizungsprüfung im ROM-Bootloader über Temperaturanstieg).
  Review restliche ESP-Firmware: Oberfläche setzt Texte nur per textContent
  (keine XSS über SSIDs), DNS-Antworten in Puffergrenzen. Behoben: Einstellungen
  speichern und ESP-OTA lösen keinen Neustart mehr aus, solange der STM32
  geflasht wird (`e1_stm32_aktiv()`); MQTT ignoriert gespeicherte Befehle
  (retained `start` hätte nach jedem Neustart gestartet). README: Hotspot
  kommt nur beim Start zurück. Nutzer: keine Anmeldung, kein CSRF-Schutz,
  festes Hotspot-Passwort bleiben (bewusst). Tests + ESP-Build ok.
* 2026-11-18: Review Schutzlogik STM32 (schutz.c, regler.c, kammer.c,
  Heizungs-ISR TIM4, Watchdog, Fault-Handler, Sensor-Plausibilität). Ablauf
  schlüssig: ungültige Messung → Leistung sofort 0, Sensorfehler nach 5 s,
  Heizungs-ISR schaltet ohne frischen Wert nach 1 s ab, Fault-Handler
  Heizung aus, Watchdog 2 s. Behoben: Watchdog wird nur noch gefüttert, wenn
  auch die TIM4-ISR läuft (sonst bliebe PB8/PB9 auf dem letzten Pegel).
  Restrisiken: hängender Sensor mit plausiblem Wert nur über das
  Aufheiz-Fenster erkennbar (Platzhalter bis ~7 min blind); durchlegierter
  Triac per Firmware nicht abschaltbar. Messplan in `firmware/README.md`
  („Regler- und Schutzwerte am Gerät ermitteln“), inkl. Prüfung auf
  Thermosicherung.
* 2026-11-18: Ereigniszeilen `@E<k> start|fertig|fehler f=<n>|box` in der
  Konsole (Test `test_konsole_ereignisse`), ESP wertet sie aus (Host-Test
  `test_ereignis`) und meldet sie per MQTT als Home-Assistant-Event-Entität.
  Alle Tests + ESP-Build ok.
* 2026-11-18: Eigener Bootloader, Phase 1 (`firmware/boot/`): Kennblock bei
  +0x200 in jedem Abbild (`core/src/kennblock.c`, Test `test_kennblock`;
  `werkzeuge/kennblock.py` setzt Länge/CRC in bin und elf, Test
  `test_kennblock.py`), Linkerskript parametrisiert (Bootloader 32 KiB),
  Display-Ansteuerung nach `platform/stm32f401/lcd_geraet.c` ausgelagert
  (Firmware und Bootloader). Bootloader 6,2 KiB: Heizung/Lüfter aus,
  Anwendung prüfen, starten oder Fehlerbildschirm (eigene 5×7-Schrift).
  QEMU: startet e1_firmware, hält ohne bzw. mit beschädigter Anwendung.
  Installation: `flashen.sh bootloader`, ESP „Bootloader“ (Upload mit
  Kennblock-Prüfung, Host-Test, Partition `bilder` 0x78000). Tests ok.
  Erkenntnis: Firmware + eingebetteter Bootloader > 0x38000 (GZH-Grenze) →
  eigenes Installationsprogramm für Phase 3.
* 2026-11-18: Bootloader Phase 2: Submodule TinyUSB 0.21.0 und FatFs
  (`stm32_mw_fatfs` r0.16_stm32cube_20260904). USB-Host (OTG-FS, ohne
  VBUS-Erkennung → PA9 bleibt UART), FatFs nur lesend/8.3/ohne exFAT,
  `E1_FW.BIN` stückweise prüfen (`e1_bildpruef_*`, Host-Test), dann
  Sektoren ab 0x08008000 löschen/schreiben (`flash_intern.c`, Sektor 0–1
  gesperrt), CRC im Flash prüfen. Ohne angeschlossenes Gerät nach 0,4 s
  weiter. Bootloader 23,2 KiB. QEMU-Proben ok (USB dort nicht nachgebildet).
  `test.sh` legt `build/arm-boot/E1_FW.BIN` an.
* 2026-11-18: exFAT im Bootloader (Nutzerentscheidung): FF_FS_EXFAT 1,
  FF_USE_LFN 1 (statisch), `ffunicode.c`; Bootloader 26,6 KiB (+3,3 KiB),
  RAM +1,2 KiB.
* 2026-11-18: Bootloader Phase 3: Installationsprogramm `e1_bootinstaller`
  (`boot/installer.c`, eingebetteter Bootloader über `werkzeuge/bin_als_c.py`,
  Flash-Sperre per `E1_FLASH_GESCHUETZT_BIS` nur dort aufgehoben). Schreibt
  Sektor 0–1 (3 Versuche, CRC), startet neu; schon aktuell → Meldung ohne
  Neustart. `test.sh` legt `build/arm-boot/umstieg/` (update.GZH +
  E1_FW.BIN) an. QEMU-Probe `installationsprogramm` ok (endet mangels
  Flash-Emulation mit Schreibfehler, wie erwartet). 33,6 KiB.
* 2026-11-18: Voreinstellungen zusammengefasst (Nutzerwunsch): Materialien
  mit gleichen Werten in einer Zeile – PLA / TPU / PVA, PETG, ABS / ASA,
  PA (Nylon) / PC; passt auf eine Seite, Blättern ausgeblendet. PETG auf
  60 °C · 6 h (Nutzerwunsch).
* 2026-11-18: Auto-Trocknen entfernt (Nutzerentscheidung): `auto_trocknen.c/.h`,
  Einstellungsfelder, Steuerungszeilen „Auto-Trocknen“/„Start ab Feuchte“,
  Texte, Simulator-Taste F. Einstellungsformat bleibt (Bit 16, Bytes 4–7
  frei), damit gespeicherte Einstellungen gültig bleiben. Test jetzt: feuchte
  Box startet nie von selbst. `test_touch_auto` → `test_touch`.
* 2026-11-18: Steuerung und System zu einer Seite „System“ (Zahnrad)
  zusammengelegt (Nutzerwunsch), Navigation jetzt 4 Symbole. Zwei
  Blätterseiten unten wie bei den Voreinstellungen: 1. Silent,
  Box-Erkennung, Display aus, Temperatureinheit; 2. Sprache, Zeitformat,
  Firmware-Update, Kalibrieren, Firmware-Version (langer Druck: Diagnose,
  zurück auf Seite 2). Test `test_system_seiten`, Bildschirmfotos neu
  (`06_system_1/2`).
* 2026-11-18: Stopp-Dialog fragt, welche Box beendet wird (Nutzerwunsch):
  Box 1, Box 2, Beide, Abbrechen; nicht beendbare Boxen ausgegraut. Test
  `test_stopp_auswahl`, Bildschirmfoto `13_dialog_stopp`.
* 2026-11-18: Startseite neu (Nutzerwunsch): Box 1 und 2 nebeneinander als
  Karten mit allen Werten (Antippen = Einstellen für diese Box), kein
  Umschalten mehr. Unten Start, Pause, Stopp für beide Boxen, jeweils mit
  Auswahl Box 1 / Box 2 / Beide / Abbrechen (nur mögliche wählbar; Start
  setzt Pausen fort). Startfehler aus dem Dialog heraus werden nach dem
  Ereignis gezeichnet (`dialog_spaeter`). Tests `test_pause_und_stopp`
  (neu), `test_start_beide_fehler`; Bildschirmfotos neu.
* 2026-11-18: Voreinstellung antippen öffnet Auswahl wie Start/Pause/Stopp
  (Nutzerwunsch): „<Name> übernehmen?“ mit Werten, Box 1 / Box 2 / Beide /
  Abbrechen; setzt die Vorgabe der gewählten Box(en), startet nicht, danach
  Startseite. Auswahldialog wächst bei langem Titel mit. Test erweitert,
  Bildschirmfoto `14_dialog_preset`.
* 2026-11-18: Einstellen ohne Checkboxen (Nutzerwunsch): oben Box 1 / Box 2
  als Knöpfe (wählt die Box, lädt ihre Werte), unten „Übernehmen“ statt
  „Starten“ – setzt die Vorgabe der gewählten Box, startet nicht, zurück zur
  Startseite. Box-Karte auf der Startseite öffnet Einstellen mit dieser Box;
  Navigation zeigt die zuletzt gewählte Box mit gespeicherten Werten. Tests
  `test_einstellen_uebernehmen`, `test_box_karte`.
* 2026-11-18: Einstellen als Overlay über der Startseite (Nutzerwunsch):
  öffnet nur über die Box-Karte, Titel „Box N“ mit ✕ (verwerfen),
  „Übernehmen“ setzt die Vorgabe und schließt. Navigation nur noch Start,
  Voreinstellungen, System. Overlay-Ebene liegt unter den Dialogen und wird
  beim Neuaufbau (Sprache) mit aufgebaut; Schließen aus dem eigenen Knopf
  verzögert (`ziel_einstellen`). LVGL-Spitze 31,5 KiB → LV_MEM_SIZE 48 KiB,
  RAM im Linkerskript 96 KiB (F401xE bestätigt); Firmware 68/96 KiB RAM.
* 2026-11-18: Seitenleiste: Symbole gleichmäßig über die Höhe verteilt.
  Simulator: `--zoom Z` und `--echt [--dpi D]` (Originalgröße 73,4 mm nach
  Monitor-DPI). Hier: 201 dpi / KDE-Skalierung 1,35 → `--echt --dpi 149`
  (SDL meldet fälschlich 130 dpi).
* 2026-11-18: Werkseinstellung der Vorgaben = PLA (50 °C · 6 h statt 4 h),
  Nutzerentscheidung „nur Werkseinstellung“: gespeicherte Vorgaben bleiben
  nach Neustart erhalten. Auch WLAN-Modul (MQTT/Weboberfläche) startet mit
  6 h.
* 2026-11-18: Grenzen im Original nachgesehen (FUN_08024e4c begrenzt den
  Sollwert auf 80 °C, keine Untergrenze außer 0 = aus; FUN_080250c8 prüft
  Stunden ≤ 100, Minuten ≤ 60, Dauer < 360001 s). Untergrenze jetzt 35 °C
  (Nutzerentscheidung, vorher eigene 30 °C). WLAN-Modul an dieselben Grenzen
  angeglichen (Protokoll vorher 0–200 °C, MQTT/Web 30 °C). Grenztests
  Konsole (34/81 °C, 6000 min) und ESP-Protokoll.
* 2026-11-18: Presets mit Herstellerangaben abgeglichen (Prusa-KB direkt,
  Bambu/Polymaker/Flashforge/Creality über Dritte; Bambu-Wiki 402). Neu:
  PLA / PVA 50 °C · 6 h, PETG / TPU 60 °C · 6 h (TPU braucht ≈ 60 °C),
  ABS / ASA 80 °C · 4 h, PA (Nylon) / PC 80 °C · 12 h (Hersteller 85–90 °C,
  Gerät max. 80 °C, daher länger). Nutzerentscheidung.
