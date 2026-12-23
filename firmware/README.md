# Eigene Firmware für den Chitu E1

Quelloffene Ersatzfirmware unter der GNU GPL v3 oder neuer
(`GPL-3.0-or-later`, Text: `LICENSE` im Repo-Root). Die Analyse der
Originalfirmware unter `analysis/` dient nur als Verhaltensspezifikation; der
Code hier ist neu geschrieben und enthält keinen Originalcode.

Vollständige Gerätefirmware: Display, Touch, Sensoren, Heizung, Lüfter,
Einstellungen, Watchdog, Oberfläche in 14 Sprachen, Konsole für das
WLAN-Modul. Sie läuft hinter dem Chitu-Bootloader. Am Gerät nicht erprobt:
eigener Bootloader und USB-Stick-Update per `update.GZH`. Pinbelegungen und
Protokolle: `hardware/PINBELEGUNG.md`.

## Aufbau

| Pfad | Inhalt |
|---|---|
| `core/` | Hardwareunabhängiger Kern (C11, ganzzahlig, keine Allokation) |
| `core/include/e1/einheiten.h` | Gemeinsame Einheiten (1/100 °C, ms, Promille) |
| `core/src/sensor.c` | Umrechnung der Sensorbytes (Formel wie Original/HDC1080) + Plausibilitätsprüfung |
| `core/src/regler.c` | PI-Regler mit Anti-Windup |
| `core/src/schutz.c` | Sensorfehler, Übertemperatur, wirkungslose Heizung (Thermal Runaway) |
| `core/src/kammer.c` | Ablauf je Kammer: Bereit → Trocknen ⇄ Pause → Fertig, verriegelnder Fehlerzustand |
| `core/src/heiztakt.c` | Schwingungspaketsteuerung (Sigma-Delta) für die Triac-Heizung |
| `core/src/einstellungen.c`, `speicher.c` | Einstellungen (festes Byteformat, Prüfung) und ausfallsicheres Speichern (2 Sektoren, CRC-32) |
| `core/src/sprachpaket.c`, `sprachspeicher.c` | Sprachpaket prüfen, laden und im externen SPI-Flash installieren |
| `ressourcen/` | Sprachpaket erzeugen und über den Debug-UART übertragen |
| `core/src/touch_kal.c` | Drei-Punkt-Kalibrierung des resistiven Touch |
| `core/src/i2c_soft.c`, `xpt2046.c`, `lcd_ili.c` | Protokolle: Software-I²C + HDC1080, XPT2046, Display-Startsequenz (eigene, nach Datenblatt) |
| `app/e1_app.c`, `app/e1_hal.h` | Anwendung (Messzyklus 100 ms, Ausgänge, Auto, Einstellungen, Watchdog) und Hardware-Schnittstelle |
| `app/main.c` | Gerätefirmware `e1_firmware` |
| `app/lebenszeichen.c` | Erstes Testbild `e1_lebenszeichen` (nur Takt/Log, Heizung aus) |
| `platform/stm32f401/hal_geraet.c` | Geräte-HAL: Display 8080, Touch, Sensoren, TIM4-Ausgänge, SPI-Flash, IWDG, Box-Schalter |
| `sim/hal_sim.c` | PC-HAL (Ersatzkammern, simulierter Flash) |
| `werkzeuge/flashen.sh`, `wiederherstellen.sh` | Flashen nur mit geprüftem Backup; Original zurückspielen |
| `werkzeuge/qemu_startprobe.sh` | Startprobe in QEMU (`netduinoplus2`): direkt und hinter einem Ersatz-Bootloader mit `CPSID i`; prüft Start, Hauptschleife und Konsole (braucht `qemu-system-arm`, läuft in `test.sh` mit, falls vorhanden) |
| `werkzeuge/veroeffentlichung_pruefen.py` | Vor einer Veröffentlichung: SPDX-Köpfe, Originaldateien, Verdacht auf Chitu-Ableitungen, Herkunft von Bildern (läuft in `test.sh` mit) |
| `boot/` | Eigener Bootloader (ersetzt den Chitu-Bootloader, `boot/README.md`) |
| `werkzeuge/sbom_erzeugen.py` | SBOM `sbom.cdx.json` (CycloneDX 1.6) erzeugen: Submodule, Schriften, ESP-IDF-Bibliotheken, Toolchain-Laufzeit; braucht ausgecheckte Submodule und das gebaute WLAN-Modul. `test_sbom.py` (in `test.sh`) prüft Version und Submodul-Commits der eingecheckten Datei |
| `werkzeuge/kennblock.py` | Kennblock (Länge, CRC) nach dem Bauen setzen bzw. prüfen |
| `werkzeuge/gzh_packen.py` | Eigene Firmware ins Chitu-Updateformat `update.GZH` verpacken (für den USB-Stick-Weg über den Original-Bootloader) |
| `tests/` | Host-Tests inkl. thermischer Ersatzkammer (`test_kammer.c`) |
| `platform/stm32f401/` | Plattformschicht: Takt, SysTick, Debugausgabe, sicherer Zustand, Fault-Handler, Linkerskript |
| `ui/` | Bedienoberfläche (LVGL): Seiten, Dialoge, 14 Sprachen, `lv_conf.h` |
| `ui/logo/` | Startbild-Logo: Vorlage (vom Projektinhaber), Konverter `erzeuge_logo.py`, erzeugtes `e1_logo.c` (A4) |
| `ui/schriften/` | Schriften mit Umlauten und Symbolen, erzeugt von `erzeuge_schriften.py` |
| `ui/bilder/` | Bildschirmfotos aus `e1_bildschirmfotos` |
| `sim/` | PC-Simulator (SDL2), Ersatzkammer, kopfloses Display, Bildschirmfotos |
| `werkzeuge/lies_log.sh` | RAM-Logpuffer per ST-Link lesen (ohne Reset, nur lesend) |
| `cmake/arm-none-eabi.cmake` | Cross-Toolchain Cortex-M4F |
| `third_party/` | Git-Submodule, feste Tags: CMSIS_6 v6.4.0 (Apache-2.0), cmsis-device-f4 v2.6.11 (Apache-2.0), stm32f4xx-hal-driver v1.8.6 (BSD-3, nur LL-Header genutzt), LVGL v9.6.0 (MIT) |

## Bauen und testen

```sh
git submodule update --init      # einmalig, holt third_party/
sh firmware/test.sh
```

Baut den Kern für den Host mit ASan/UBSan, führt alle Tests aus (`ctest`) und
baut anschließend die Gerätefirmware mit `arm-none-eabi-gcc`
(`firmware/build/arm/e1_firmware.elf` und `.bin`). Nötig: CMake ≥ 3.20, GCC,
`arm-none-eabi-gcc` mit newlib-nano, Python 3.

Startadresse: `-DE1_FLASH_START=0x08000000` (Standard, ersetzt den
Original-Bootloader; nur für die QEMU-Startprobe) oder `0x08008000` (hinter
dem Original-Bootloader; setzt VTOR entsprechend). **Festlegung
(2026-11-17):** Das Gerät bekommt `0x08008000` (`firmware/build/arm-boot/`).
Der Bootloader des Geräts ist laut Flash-Backup byte-gleich mit der
Community-Referenz und bleibt erhalten; der Rückweg zum Original geht damit
auch per USB-Stick.

## Bedienoberfläche

Eigene Elemente statt der Chitu-Grafiken, ohne Navigationsleiste.
Startseite: Box 1 und Box 2 nebeneinander als Karten über die ganze Breite
(oben Name und Status gleich groß – 20 px, in Sprachen mit zu langen
Statustexten beide 14 px –, Ist, Soll, Feuchte, Restzeit h:m:s; der
Stift-Knopf neben der Restzeit oder ein langer Druck auf die Karte öffnet das
Einstellen-Overlay für diese Box), darunter vier gleich breite Knöpfe:
Start, Pause und Stopp für beide Boxen und rechts das Zahnrad (Seite
System; dort sitzt an derselben Stelle Home zurück zur Startseite). Kurzes
Antippen einer Karte wählt die Box aus (blauer Rahmen; erneut antippen hebt die
Auswahl auf, die andere Karte wechselt sie; die Auswahl bleibt nach der
Aktion bestehen). Kurz gedrückt wirken Start, Pause und Stopp dann direkt auf
diese Box; ohne Auswahl, wenn die Aktion für sie nicht möglich ist, und bei
langem Druck fragen sie „Box 1 / Box 2 / Beide“ (große Knöpfe, ✕ rechts oben
bricht ab), wählbar ist nur, wofür die
Aktion möglich ist (Start setzt pausierte Läufe fort; schlägt ein Start
fehl, z. B. ohne Box, folgt ein Hinweis). Einstellen-Overlay (über der
Startseite, Titel „Box N“ mit ✕ = verwerfen; „Übernehmen“ setzt die Vorgabe
dieser Box ohne Start und schließt, bei laufendem oder pausiertem Lauf
gelten Temperatur und Dauer sofort, die Dauer als neue Restzeit;
nach Ablauf („Fertig“) wird die Box wieder „Bereit“;
oben die Voreinstellung mit ‹ › (im Kreis, setzt Temperatur und Dauer; passen
die Werte zu keiner Voreinstellung, steht dort „Benutzerdefiniert“;
Voreinstellungen sind eigene Richtwerte nach Hersteller-/Fachangaben,
Materialien mit gleichen Werten in einer Zeile: PLA / PVA 50 °C · 6 h,
PETG / TPU 60 °C · 6 h, ABS / ASA 80 °C · 4 h, PA / PC 80 °C · 12 h);
Temperatur 35–80 °C in 5- oder 1-°C-Schritten bzw. bei Anzeige in °F in
10- oder 5-°F-Schritten (Einstellung Temperaturschritt, im Raster der
Anzeige-Einheit, z. B. 47 → 50 bzw. 45, 103 °F → 110 bzw. 100), Dauer als eine Zeile
h:mm in 30- oder 10-min-Schritten mit Übertrag (Einstellung Zeitschritt, im
Raster: 6:00 → 6:30 → 7:00; mindestens ein Schritt, höchstens 99:30 bzw.
99:50); große −/+-Knöpfe mit Wiederholung beim Gedrückthalten, weil
der resistive Touch Wischgesten schlecht erkennt; Antippen eines Werts öffnet
in derselben Tafel ein Tastenfeld 0–9 mit ⌫, ✓ und ✕: der alte Wert steht
grau hinterlegt und wird von der ersten Ziffer ersetzt, ✓ nur im erlaubten
Bereich (Temperatur in der Anzeige-Einheit, bei °F 95–176; Dauer bis vier
Ziffern als h:mm, die letzten zwei sind die Minuten, 0:01–99:59; ein Wert
außerhalb steht rot), ohne Schrittraster; der Wert gilt erst mit „Übernehmen“). Seite System (Zahnrad, drei Blätterseiten, unten ‹ 1/3 › und Home; das
Zahnrad öffnet immer Seite 1): 1. Temperatur & Zeit mit „Box 1“/„Box 2“
(öffnet das Einstellen-Overlay dieser Box über der Startseite),
Temperatureinheit °C/°F – Standard °C,
Temperaturschritt fein/grob – Standard grob, d. h. 5 °C bzw. bei Anzeige in
°F 10 °F (fein: 1 °C bzw. 5 °F; die Beschriftung folgt der Einheit; gilt
auch für die Weboberfläche), Zeitschritt 10/30 min – Standard 30 min (gilt
auch für die Weboberfläche); 2. Sprache (DE, EN, FR,
ES, IT, PT, TR, CS, PL, UK, EL; in der vollen Variante zusätzlich ZH
vereinfacht, JA, KO), Display aus
nach nie/1/5/10/30 min – Standard nie (im Dunkeln weckt eine Berührung nur,
ohne etwas auszulösen, eine neue Meldung weckt ebenfalls), Silent,
Box-Erkennung ein/aus – Standard ein; 3.
Firmware-Update (der Hinweis nennt `E1_FW.BIN`, wenn der eigene Bootloader
installiert ist – erkannt an dessen Kennblock bei `0x08000200` –, sonst
`update.GZH`), Touch kalibrieren, Adresse des WLAN-Moduls (vom Modul
gemeldet, im Hotspot mit Vorsatz „Hotspot“, sonst „–“), Version/Lizenz
(langer Druck: Diagnose).
Dialoge: Fehler (muss quittiert werden), fertig („Die Heizung wurde
abgeschaltet.“), Box während eines Laufs abgenommen („Box N: Nicht erkannt.
Heizung wurde deaktiviert.“, OK; der Lauf ist beendet), Start nicht möglich,
Start/Pause/Stopp-Auswahl (s. o.). Die Oberfläche bedient nur `e1_kammer_t`.

Startbild: `e1_ui_startbild_zeigen(ui, ms)` legt Logo und Version für die
angegebene Zeit über die Oberfläche (Simulator/Gerät: 2 s). Das Logo ist ein
reines Alphabild (A4, 142×160 px, 11.360 Byte Flash) und wird beim Zeichnen
eingefärbt. Es besteht aus 20 Pixel hohen Streifen, damit LVGL jeweils nur
einen kleinen Zwischenpuffer für die A8-Darstellung benötigt. Neu erzeugen
mit `python3 -I firmware/ui/logo/erzeuge_logo.py
[HÖHE]` (entfernt per Schwellwert/Medianfilter die Störflecken der Vorlage).

Box-Erkennung aus: Die Kammer gilt immer als vorhanden, ein Lauf endet beim
Abnehmen nicht. Sitzt der Sensor in der Box, greift dann nach 5 s der
Sensor-Timeout (Fehler, Heizung aus).

```sh
./firmware/build/host/e1_simulator                 # Fenster, Maus = Touch
./firmware/build/host/e1_simulator --zoom 1        # Pixel 1:1 (480×320)
./firmware/build/host/e1_simulator --echt --dpi 149  # Originalgröße (73,4 mm breit);
                                                   # DPI = Monitor-DPI / Skalierung
./firmware/build/host/e1_bildschirmfotos ZIEL      # PPM ohne Fenster
./firmware/build/host/e1_bildschirmfotos ZIEL en   # dasselbe auf Englisch (Wiki)
python3 -I firmware/sim/ppm_zu_png.py ZIEL/*.ppm   # → PNG
```

Simulator-Tasten: `1`/`2` Box ab/auf, `Q`/`W` Sensor defekt, `H`/`J` Heizung
ohne Wirkung, `T` Triac durchlegiert, `+`/`-` Tempo ×1/×10/×60/×600.
SDL2 ist nur für den Simulator nötig (fehlt es, wird er übersprungen).

Speicher: Der aktuelle Geräte-Build zeigt Flash- und RAM-Belegung beim Linken
an. Das Logo belegt 11.360 Byte Flash; die 28-px-Schrift enthält nur Ziffern,
Einheiten und Symbole. Der Simulator meldet seine LVGL-Heap-Spitze beim
Erzeugen der Bildschirmfotos. Weitere Reserven: Schriften kompakter darstellen
oder in den SPI-Flash auslagern.

Schriften (Lizenztexte in `ui/schriften/lizenzen/`): Montserrat Medium und
FontAwesome 5 Free (SIL OFL 1.1), griechische Zeichen aus DejaVu Sans
(Bitstream Vera License), jeweils aus dem LVGL-Submodul. Mit Pillow in das LVGL-Format umgewandelt
(`python3 -I firmware/ui/schriften/erzeuge_schriften.py`), ohne Kerning.

### Varianten: kompakt und voll

Nutzerentscheidung 2026-11-20 (CJK passt nicht ins SPI-Sprachpaket, die
Erstinstallation per `update.GZH` braucht kein CJK):

| Variante | Build | Sprachen | Größe | Installation |
| --- | --- | --- | --- | --- |
| kompakt | `build/arm-boot/` (`E1_SPI_SPRACHEN=ON`, `E1_CJK=OFF`) | DE/EN intern, 9 weitere aus dem SPI-Paket | ≈ 204 KB, < `0x38000` (≈ 24 KB Reserve) | `update.GZH` (Chitu-Bootloader), ST-Link (`flashen.sh firmware`), ESP |
| voll | `build/arm-voll/` (`E1_SPI_SPRACHEN=OFF`, `E1_CJK=ON`) | alle 14 intern, inkl. Chinesisch (vereinfacht), Japanisch, Koreanisch | ≈ 281 KB von 480 KiB | `E1_FW.BIN` (eigener Bootloader), ST-Link (`flashen.sh firmware-voll`), ESP |

CJK-Schriften: `ui/schriften/e1_schrift_cjk_14.c`/`_20.c` aus Source Han
Sans SC (Adobe, SIL OFL 1.1, aus dem LVGL-Submodul), nur die in
`e1_texte.c` verwendeten 405 Zeichen; sie hängen als LVGL-Fallback an
`e1_schrift_14/20` und werden nur mit `E1_CJK` gebaut. Japanische Kanji
erscheinen in chinesischen Glyphenformen (eine Schrift für alle drei
Sprachen); die Übersetzungen sind maschinell erstellt und von
Muttersprachlern zu prüfen. Die kompakte Variante bietet CJK nicht an, auch
nicht mit SPI-Paket.

Größe (2026-11-20): Gerätefirmware mit LTO (`E1_LTO`, nur Firmware,
Oberfläche und LVGL; Bootloader, Installationsprogramm und Kern ohne) und
ohne ARGB8888-Zeichenpfade in LVGL: kompakt 219,7 → 203,6 KB, voll 298,2 →
281,4 KB. Die volle Variante hat keinen SPI-Sprachpuffer (RAM 72,1 → 68,8
KB). Mit LTO prüfen, dass die Vektortabelle auf die eigenen Handler zeigt
(`TIM4_IRQHandler`, `USART1_IRQHandler`), z. B. mit `arm-none-eabi-nm`.

### Sprachpaket im SPI-Flash (kompakte Variante)

Der Geräte-Build (`E1_SPI_SPRACHEN=ON`, Standard für ARM) enthält Deutsch und
Englisch im internen Flash. Die übrigen Texte kommen aus einem separaten
Sprachpaket im SPI-Flash. Ohne gültiges Paket bleiben Deutsch und Englisch
verfügbar; die übrigen Sprachen sind in der Auswahl gesperrt. Der Simulator
enthält standardmäßig alle Texte intern (`E1_SPI_SPRACHEN=OFF`); der separate
Host-Test mit `ON` prüft den SPI-Weg. Die Schriftbitmaps verbleiben im
internen Flash; das Paket enthält nur Texte der Sprachen bis Griechisch
(`E1_SPRACHEN_PAKET`, Format unverändert).

`sh firmware/test.sh` erzeugt `firmware/build/sprachpaket.bin`. Nach der
Installation der dazugehörigen Gerätefirmware kann das Paket über einen
USB-UART-Adapter am Debug-Header übertragen werden:

```sh
python3 -I firmware/ressourcen/installiere_sprachen.py /dev/ttyUSB0 firmware/build/sprachpaket.bin
```

Den passenden seriellen Port einsetzen. Trocknung und Diagnose müssen beendet
sein; ein ESP und ein USB-UART-Adapter dürfen nicht gleichzeitig denselben
UART benutzen. Die Übertragung und der SPI-Flash sind am Gerät nicht erprobt.
Weder der Firmware-Build noch dieser Test installiert etwas auf dem Gerät.

Der Bereich `0x3F2000`–`0x3FDFFF` enthält zwei 24-KiB-Plätze. Vor dem
Beschreiben prüft die Firmware den gesamten Zielplatz auf `0xFF`: fremde Daten
werden nicht automatisch überschrieben. Nach vollständiger Übertragung prüft
sie Länge, CRC und jeden Sprachblock; erst danach wird das Paket aktiviert.
Bei Unterbrechung bleibt ein bisher gültiges Paket erhalten. Die Lage ist
für die Original-Firmware nicht abschließend am Gerät bestätigt; deren
SPI-Flash ist im vorhandenen STM32-Backup nicht enthalten.

Ein abgebrochener Vorgang belegt den begonnenen Platz. Ein erkannter,
inaktiver E1-Platz kann bei vorhandenem gültigem aktiven Paket ausdrücklich
freigegeben und anschließend neu beschrieben werden:

```sh
python3 -I firmware/ressourcen/installiere_sprachen.py /dev/ttyUSB0 firmware/build/sprachpaket.bin --freigeben 0
```

`0` oder `1` ist der freizugebende **inaktive** Platz. Die Konsole zeigt mit
`sprach status` den aktiven Platz; die Firmware verweigert das Löschen aktiver
oder nicht als E1-Sprachplatz erkennbarer Daten. Ohne gültiges aktives Paket
ist keine automatische Freigabe möglich. Ein Stromausfall während des letzten
Löschschritts kann einen Platz unbrauchbar zurücklassen; fremde Daten werden
auch dann nicht automatisch gelöscht.

## Gerätefirmware (`e1_firmware`)

* Ablauf: Plattform (Heizung aus, Takt) → Geräte-HAL (Ausgänge, Sensoren,
  SPI-Flash, Display mit ID-Erkennung, Touch) → LVGL → Anwendung → Startbild →
  Watchdog → Hauptschleife.
* Display: Controller per ID (Befehl `0xD3`) erkannt: ILI9488, ST7796 oder
  ILI9486 mit den Startsequenzen des Originals; unbekannt → ILI9488.
* Touch: XPT2046 (resistiv). Erster Start ohne Kalibrierung → Kalibrier-
  bildschirm (3 Kreuze); später unter System. Die kapazitive Variante des
  Originals (FT6x36/GT911) ist nicht umgesetzt; am Gerät antwortet dort
  nichts. Am Gerät ist Y1 ein Quarz (PH1 = OSC_OUT) und der XPT2046-CS
  offenbar fest auf GND: Die Firmware steuert CS dann nicht und prüft die
  Anwesenheit über den Temperaturkanal (Log „Touch XPT2046 (CS fest)“).
* Sensoren: HDC1080-kompatibel, je Box eigener Software-I²C-Bus; bei
  Fehlern Bus freitakten und neu konfigurieren.
* Heizung: TIM4 (10 kHz), Schwingungspaket alle 10 ms; ohne frischen Wert
  (> 1 s) schaltet die Interruptroutine selbst ab. Lüfter: Software-PWM 100 Hz,
  100 % bzw. 70 % (Silent).
* Einstellungen: SPI-Flash `0x3FE000`–`0x3FFFFF` (zwei Sektoren); Schreiben
  und Löschen sind außerhalb dieses Bereichs gesperrt (Chitu-Daten bleiben).
  Annahme: Chitu nutzt diesen Bereich nicht (Ressourcen bis `0x3EFFFF`,
  Einstellungen bei `0x3F0000`).
* Watchdog: IWDG 2 s nominal (≥ 1,36 s), gefüttert nur aus dem 100-ms-Regelzyklus; steht
  beim Debuggen.
* Box-Schalter (PA13/PA14 = SWD) nur mit `-DE1_BOX_SCHALTER=ON`; ohne gelten
  beide Boxen als vorhanden.
* Diagnose: langer Druck auf die Firmware-Zeile unter System (nur ohne
  laufende Trocknung). Zeigt Takt, IDCODE, Flashgröße, Display-ID, SPI-Flash-
  ID, Touch, Sensor-Rohbytes, Box-Schalter, Touch-Rohwerte; Knöpfe schalten
  PB10/PB12/PB13/PB14 einzeln (Heizung bleibt gesperrt) – für die Zuordnung
  von Lüftern/LED/EXT ohne Multimeter. Lüfter lassen sich nur zusätzlich
  einschalten: Verlangt eine Kammer Kühlung (warm, Nachlauf, Fehler), bleibt
  ihr Lüfter bzw. der Kühlkörper-Lüfter an.
* Serielle Konsole: Debug-Header TX/RX (USART1 PA9/PA10), 115200 8N1, z. B.
  `picocom -b 115200 /dev/ttyUSB0` mit einem 3,3-V-USB-UART-Adapter (TX↔RX
  gekreuzt, GND verbinden). Befehle: `status` (auch `M105`), `diag`,
  `touch`, `stopp 1|2`, `test an|aus`, `ausgang PB10|PB12|PB13|PB14 an|aus`,
  `neustart`, `bild` (Abbild im Flash gegen den Kennblock prüfen, für das
  WLAN-Modul), `sprache [<kürzel>]` (Display-Sprache lesen/setzen, z. B.
  `sprache fr`), `sprachen` (wählbare Kürzel), `einstellung [<name> <wert>]`
  (Seite System: `silent`/`box` 0|1, `display` 0|1|5|10|30, `einheit` c|f,
  `tempschritt` 1|5, `zeitschritt` 10|30;
  gespeichert wie am Display), `wlan [hotspot] <IP>|-` (Adresse des
  WLAN-Moduls für System, Seite 3; das Modul meldet sie alle 10 s, ohne
  Meldung gilt sie nach 60 s als unbekannt; `wlan` allein zeigt sie),
  `version`, `hilfe`. Ein Start per Konsole
  merkt Soll und Dauer als Vorgabe der Box. Kein Startbefehl: über die Konsole wird
  nie geheizt. Der Testmodus sperrt die Heizung, geht nur ohne laufende
  Trocknung und endet beim Start einer Trocknung oder nach 5 min ohne
  Testbefehl (`test`, `ausgang`; Statusabfragen zählen nicht). Gehen beim
  Empfang Zeichen verloren (Puffer voll, Überlauf, Rahmenfehler), wird die
  Zeile mit `Fehler: Empfangsfehler` verworfen; davor steht eine Zeile
  `# RX ORE=… FE=… NE=… voll=…` mit den Zählern je Fehlerart. Das
  Rauschbit NE allein verwirft kein Zeichen (am Gerät mit WLAN-Modul bei
  etwa jedem dritten Zeichen gesetzt, Wert trotzdem korrekt). Im SDL-Simulator: Befehle im
  Terminal eingeben.

### Installation per USB-Stick (am Gerät nicht erprobt)

`sh firmware/test.sh` erzeugt zusätzlich `firmware/build/arm-boot/update.GZH`:
die Firmware für `0x08008000` im Chitu-Format (Packer-Test: alle drei
Originalupdates werden byte-gleich neu verpackt; Prüfwort per
`analysis/verify_gzh_integrity.py` bestätigt). Ob der Bootloader des Geräts
genauso arbeitet wie der Community-Referenz-Bootloader: ja, laut Flash-Backup
(2026-11-17) byte-gleich. Der Referenz-Bootloader sucht bei **jedem Start** ~1,2 s nach
einem USB-Stick mit `update.GZH` (Datei < `0x38000` Byte) – siehe
`analysis/community_boot/README.md`. Dann gilt: Stick mit `update.GZH`
einstecken und neu starten (in der eigenen Firmware: System →
„Firmware-Update“ → Neustart); zurück zum Original genauso mit der
Original-`update.GZH`.

### Flashen im Entwicklungsalltag

Die Gerätefirmware liest die Box-Schalter an PA13/PA14 (= SWD) seit 0.17.6
**sofort nach dem Start** wie das Original (`E1_SWD_FENSTER_MS=0`); SWD ist
dann gesperrt. Normaler Weg ist das WLAN-Modul (ROM-Bootloader über UART,
siehe `esp32/README.md`). ST-Link-Notweg: BOOT0-Brücke (Header-Pin 5 an
3,3 V, Neustart), dann
`E1_RESET_MANUELL=1 sh firmware/werkzeuge/flashen.sh firmware`.
Wer per SWD entwickeln will, baut mit `-DE1_SWD_FENSTER_MS=30000`: Dann
bleibt SWD 30 s nach dem Start frei; meldet `flashen.sh` „SWD gesperrt“,
das Gerät aus- und wieder einschalten, `lies_log.sh` nur in diesem Fenster.

### Erster Gerätetest (nach dem Backup)

1. Backup mit `hardware/backup_tools/dump_flash.sh` (Prüfsummen ok).
2. `sh firmware/test.sh` (baut alles).
3. **Netzstecker ziehen.** `E1_RESET_MANUELL=1 sh firmware/werkzeuge/flashen.sh lebenszeichen`
   (ST-Link-Klon zieht NRST nicht: nach der Bestätigung RST1 halten, nach
   ~5 s loslassen), dann
   `sh firmware/werkzeuge/lies_log.sh firmware/build/arm-boot/e1_lebenszeichen.elf`
   → Takt, IDCODE, Flashgröße prüfen.
4. `E1_RESET_MANUELL=1 sh firmware/werkzeuge/flashen.sh firmware` → Startbild,
   Kalibrierung, Messwerte. Log: `lies_log.sh firmware/build/arm-boot/e1_firmware.elf`
   (Display-ID, SPI-Flash, Sensoren).
5. Diagnose-Seite (langer Druck auf die Firmware-Zeile): Display-/Flash-ID,
   Sensorwerte, Touch-Rohwerte prüfen; PB10/PB12/PB13/PB14 einzeln schalten
   und notieren, welcher Lüfter bzw. welche LED reagiert (12 V, ohne Netz).
   Ohne Display/Touch dasselbe über die serielle Konsole (`diag`,
   `test an`, `ausgang …`), falls ein USB-UART-Adapter vorhanden ist.
6. Heizung erst nach Prüfung von Polarität/Zuordnung PB8/PB9 und nur unter
   Aufsicht mit Netz testen.
7. Zurück zum Original: `E1_RESET_MANUELL=1 sh firmware/werkzeuge/wiederherstellen.sh`
   oder per USB-Stick mit der Original-`update.GZH` (1.1.8).

## Gerätefirmware „Lebenszeichen“

* Setzt als Erstes `PB8`/`PB9` (vermutete Heizungsausgänge) als Ausgang auf 0.
  Begründung: Die Originalfirmware setzt sie beim Start ebenfalls auf 0
  (GPIO-Tabelle, Startwert 0), also ist 0 = aus. Gleiches in allen
  Fault-Handlern.
* Takt wie Original: HSE 25 MHz → PLL 84 MHz (USB 48 MHz). Startet der Quarz
  nicht, wird HSE-Bypass versucht, dann HSI; die Quelle wird gemeldet.
* Meldet Version, Taktquelle, `DBGMCU_IDCODE`, Flashgröße und UID über USART1
  (`TX`/`RX` am Header, 115200 8N1) und in den RAM-Logpuffer, danach jede
  Sekunde „lebt N s“.
* Lässt `PA13`/`PA14` als SWD (liest keine Box-Schalter), damit
  `werkzeuge/lies_log.sh` den Log ohne USB-UART-Adapter lesen kann.

**Flashen erst, wenn das Flash-Backup vollständig und geprüft ist** – das
überschreibt die Originalfirmware.

## Abweichungen vom Original (gewollt)

* Sensor: `ff ff ff ff`/`00 00 00 00` und unplausible Werte werden als Fehler
  erkannt statt als 124 °C angezeigt. Werte über 120 °C gelten in jedem
  Zustand als Übertemperatur. Liefert ein Sensor beim Heizen 2 min lang
  byte-gleiche Rohwerte, gilt er als festhängend (Sensorfehler; Zeit
  `E1_SENSOR_EINGEFROREN_MS` ist ein Platzhalter, Rauschen am Gerät prüfen).
* Schutz: Sensor-Timeout, absolute Temperaturgrenze (auch im Leerlauf, z. B.
  durchlegierter Triac), Überschwingergrenze, Erkennung wirkungsloser Heizung.
  Letztere summiert die ausgegebene Energie: Fehler, wenn seit Fensterbeginn
  mindestens `aufheiz_fenster_ms` vergangen sind und so viel Energie floss
  wie in dieser Zeit mit `aufheiz_leistung_min`, ohne +1 °C. Schwankende
  Leistung verlängert das Fenster nur. Fehler verriegeln und müssen
  quittiert werden.
* Kühlkörper-Lüfter läuft auch, solange eine Kammer im Fehler steht oder
  wärmer als 40 °C ist – so auch nach einem Neustart mitten im Lauf.
* Kammerlüfter: beim Trocknen und bei Fehlern voll (Silent 70 %), im
  Nachlauf (Pause, nach dem Lauf, Box abgenommen, warme Kammer) gedrosselt
  auf `E1_APP_LUEFTER_LEISE_PROZENT` (50 %) bis ≤ 40 °C, mindestens 1 min
  nach dem Lauf; neu an erst über 42 °C.
* Fehlgeschlagenes Speichern der Einstellungen wird bis zu 3-mal im Abstand
  von 1 min wiederholt.
* Pause und abgenommene Box schalten die Heizung im nächsten Zyklus ab; nach
  dem Wiederaufsetzen der Box wird nicht automatisch weitergeheizt.
* Der Regler arbeitet je Kammer mit eigenem Zustand (Original teilt ihn).
* Sollwert-Rampe: Der wirksame Sollwert steigt ab der Kammertemperatur mit
  höchstens 5 °C/min (`rampe_c100_pro_min`, Nutzerwunsch 2026-11-17: am Gerät
  heizte die Firmware anfangs zu schnell, Filament gefährdet); gilt auch beim
  Fortsetzen nach einer Pause, dabei wird der Integralanteil verworfen.

## Annahmen und Platzhalter

* Reglerparameter und Schutzgrenzen in `e1_kammer_param_standard()` sind
  Platzhalter; sie müssen am Gerät gemessen/eingestellt werden. Die
  Ersatzkammer in den Tests (3 °C/min bei voller Leistung, Zeitkonstante
  2000 s) ist frei angenommen. Messplan unten.

### Regler- und Schutzwerte am Gerät ermitteln

Aufzeichnung über das WLAN-Modul (Statuszeile alle 2 s: Temperatur,
Heizleistung, Zustand), z. B. im Verlauf von Home Assistant. Immer unter
Aufsicht, Box leer und geschlossen, Raumtemperatur notieren.

1. **Hardware-Schutz ansehen (stromlos):** Sitzt an den Heizungen eine
   Thermosicherung oder ein Bimetallschalter? Ein durchlegierter Triac lässt
   sich per Firmware nicht abschalten (sie meldet nur Übertemperatur und
   lässt die Lüfter laufen). Ohne Hardware-Schutz die Grenzen strenger wählen.
2. **Aufheizkurve:** Start mit 80 °C. Ablesen: Anstieg bei voller Leistung
   (`p` = 1000, falls die Heizung der Rampe von 5 °C/min nicht folgen kann),
   Totzeit nach dem Einschalten, Überschwingen und Schwankung am Sollwert.
   Dasselbe bei 50 °C.
3. **Regler** (`kp`, `ki`): Ziel Überschwingen < 2 °C, Schwankung < ±1 °C.
4. **Schutzwerte ableiten:**
   * `aufheiz_fenster_ms`: Zeit für +1 °C bei voller Leistung im
     ungünstigsten Fall (kalte Kammer, Lüfter an) plus Totzeit, mit
     Reserve. So kurz wie möglich: Ein hängender Sensor mit plausiblem Wert
     fällt nur über diese Prüfung auf (bis dahin heizt die Kammer blind,
     mit den Platzhaltern bis ~7 min).
   * `ueberschwinger_max_c100`: gemessenes Überschwingen plus Reserve.
   * `t_absolut_max_c100`: unter der Grenze des Box-Materials, höchstens
     Soll-Maximum + Überschwinger-Grenze.
5. **Sensorrauschen:** Mit `diag` die Rohbytes beim Heizen und bei ruhigem
   Sollwert mehrfach ablesen. Die unteren Bits müssen sich laufend ändern,
   sonst `E1_SENSOR_EINGEFROREN_MS` erhöhen oder die Prüfung anpassen.
6. **Fehlertests:** Sensor im Lauf abstecken → Sensorfehler nach 5 s,
   Heizung aus. Box abnehmen → Lauf endet. Sensor aus der Kammer an die
   Raumluft legen (Soll 80 °C) → „Heizung wirkungslos“ innerhalb des
   Fensters. Sensor im Lauf mit warmer Luft über Soll + Grenze bringen →
   Übertemperatur, verriegelt bis Quittieren.
7. Werte in `e1_kammer_param_standard()` eintragen, Tests anpassen.
