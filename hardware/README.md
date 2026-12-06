# Hardware-Inventur Chitu E1

Ziel: Grundlage für eine eigene, quelloffene Firmware (siehe `../FORTSCHRITT.md`,
Abschnitt „Neues Ziel und Hardwareplan“). Alle Angaben unten stammen aus Fotos
und sind **Sichtbefunde/Hypothesen**, keine Messungen, solange nichts anderes
vermerkt ist.

Weiterführend: `backup_tools/README.md` (Flash-Backup per ST-Link, nur lesend)
und `PINBELEGUNG.md` (Pin-Hypothesen aus Firmware + Fotos, Verifikationsplan).

## Fotos

| Datei | Inhalt | SHA-256 |
|---|---|---|
| `fotos/01_innenraum_gesamt.png` | Innenraum von oben, Deckel ab (3732×2799) | `abbca6ffc6e4b6083940a44bda768434c69852309ec3291c461a864084450271` |
| `fotos/02_sensorplatine_rueckseite.png` | Sensorplatine, Rückseite mit Steckerbeschriftung (657×875) | `b4f31ea965e372b26c42a5042be1a19c06056f2b0fd890f8bedfe2aad35534a6` |
| `fotos/03_sensorplatine_vorderseite.png` | Sensorplatine, Vorderseite mit Sensor und Schalter (657×875) | `f9b7f0bd6c6957d1380c24c6324b58d1412e9f03b189560aa415fb0aff4de7ad` |
| `fotos/04_hauptplatine_vorne_gesamt.png` | Hauptplatine eingebaut, ganze Vorderseite (657×875) | `027ffe5f6f138deff1d4236a3dd15eeef22b82331bcbe9f04f6d77ff302f1f44` |
| `fotos/05_hauptplatine_vorne_oben.png` | Hauptplatine oberer Teil: Stecker, USB-C, MCU, Flash (657×875) | `687e436b35398088a3aae6223f569a08257b813a7cb261324360023fe49a7f7e` |
| `fotos/06_hauptplatine_vorne_unten.png` | Hauptplatine unterer Teil: Optotriacs, Triacs, Netzklemmen (657×875) | `a93700712fcccff04467cd838dbab1f7b3f03c212860bc92f722eadd6243917a` |
| `fotos/07_hauptplatine_hinten_gesamt.png` | Rückseite gesamt (1165×875) | `986197070d2037d813eb9b3116de839af63a09b78300a135fd75e7989e0726dc` |
| `fotos/08_hauptplatine_hinten_logik.png` | Rückseite Logikteil, Header-Beschriftung (1165×875) | `c9d8b42a982cc76fa9b57260a542f725393a48be5e57d4a5bd9de248ee186c3d` |
| `fotos/09_hauptplatine_hinten_netz.png` | Rückseite Netzteil-/Triacbereich (1165×875) | `4ef38082b514c970742bf7bb0cae5c581762992d565f1d6fa648cbf43934b741` |
| `fotos/10_esp32_s3_zero.png` | WLAN-Modul ESP32-S3-Zero, Oberseite (650×866); markiert: `esp32_modul_markiert.png` | `903723f2f2106d7f5574d6f56f60aec048166d9e419726f5d8d83b0f76049bf0` |
| `fotos/11_step_down.png` | Step-down 12 V → 5 V (Mini560-Bauart), Oberseite (650×866); markiert: `step_down_markiert.png` | `78c3ecd937ae6274de5ab988c7fc5536f5f8b463f451411af9956278019ea5d3` |
| `fotos/12_step_down_rueckseite.png` | Step-down Rückseite: IN+/IN− oben, OUT+/OUT− unten, Pfeil IN → OUT (650×866) | `6f5aa83016920b288f2d7de0f7838c84d6762023e15c44136a308cad8d8d0325` |

## Sichtbefunde aus Foto 02/03: Sensorplatine (2026-11-15)

* Trägerplatine `PJ0004_TMPHUM_V1.4.0` (Datumscode-artig „2611“), darauf
  senkrecht eingelötete Sensor-Tochterplatine `PX0009_TMPHUMSENS V1.0.0`
  (4 Lötpunkte `H1`).
* **5-poliger Stecker, Siebdruck: `SCL`, `SDA`, `VCC`, `GND`, `SWITCH`.**
  → Bestätigt den I²C-artigen Sensorbus der Firmwareanalyse (2 Signalleitungen)
  und zusätzlich eine Schalterleitung je Kammer. Kabel am Stecker 5-adrig?
  (Foto 01 zeigt 4 Farben rot/schwarz/gelb/blau – Aderzahl/-zuordnung prüfen.)
* `U1` auf der Tochterplatine: kleines DFN-Gehäuse mit sichtbarer Sensoröffnung
  (gelbliches Fenster), C1/C2 daneben. Passt zu einem Temperatur-/Feuchtesensor
  wie HDC1080 (Firmware: Adresse 0x40, HDC1080-ähnliche Umrechnung).
  Beschriftung im Foto nicht lesbar → Typ weiterhin Hypothese.
* `SW1`: SMD-Schalter mit zwei Lötfahnen an der Platinenkante →
  **Hypothese: Box-Anwesenheitsschalter** („Place Box 1/2 on the base properly!“,
  Firmware-Eingang über `0x08026724`/`0x0802a6a0`, siehe
  `../analysis/interlock_qemu/README.md`).
* Bestückung: R1/R2 (evtl. I²C-Pull-ups), R3–R5, C3–C5 sowie ein 5-poliger
  Footprint ohne erkennbare Bestückung bzw. nicht eindeutig erkennbar.

### Wichtige Folgerung für SWD

Die statische Analyse (`../analysis/BEFUNDE.md`, Abschnitt GPIO-Tabelle) ordnet
die zwei überwachten Eingänge aus `0x0802a6a0` den Pins **PA14 und PA13** zu –
das sind die **SWD-Pins (SWCLK/SWDIO)**. Zusammen mit dem jetzt sichtbaren
`SWITCH`-Signal ist wahrscheinlich: Die Originalfirmware schaltet die SWD-Pins
zur Laufzeit auf GPIO um und liest dort die Box-Schalter. Folgen:
* **Am Gerät bestätigt (2026-11-17):** Schon der Original-Bootloader schaltet
  PA13/PA14 über seine GPIO-Tabelle (`0x08000b7c`, 11 Pins: PB8, PB9, PD2,
  PB7, PA14, PA13, PB10, PB12–PB15) um; SWD reißt ~ab dem Bootloader-Start ab.
  Die eigene Firmware setzt PA13/PA14 beim Start zurück auf SWD.
* Bei laufender Originalfirmware wird sich der ST-Link vermutlich **nicht**
  verbinden. Nötig: „Connect under reset“ (NRST-Leitung des ST-Link an NRST
  der Platine) oder BOOT0 auf High (dann startet der ROM-Bootloader statt der
  App, SWD bleibt aktiv). NRST/BOOT0-Zugang auf der Platine suchen.
* Beim Auslesen beide Sensorkabel abziehen, damit die Schalter die
  SWD-Leitungen nicht belasten.
* Eigene Firmware: Box-Schalter und SWD-Debugging teilen sich die Pins;
  Entwicklungsbuilds müssen das Umschalten abschaltbar machen.
* Noch zu bestätigen: Durchgangsmessung `SWITCH`-Ader → MCU-Pin bzw. Pad.

## Sichtbefunde aus Foto 01 (2026-11-15)

**Gesamtaufbau**
* Hauptplatine links, Siebdruck `PJ0001_DYBOX V1.2.0`.
* Netzteil Mitte: Aoyuan `PLS-35-12`, Eingang 100–240 V AC, Ausgang 12 V DC / 3 A.
  Klemmen L, N, PE, −V, +V.
* Rechts außen: Netzeingang (vermutlich Kaltgerätebuchse mit Schalter/Sicherung)
  mit Flachsteckern; von dort rote/schwarze Leitungen zu Netzteil und Hauptplatine.
* Zwei Trockenkammern (graue Luftkanäle) mit je einem Radiallüfter
  COOLCOX `BF5020H12D`, 12 V DC, 0,40 A.
* Je Kammer eine kleine grüne Platine mit 4-adrigem Kabel (rot/schwarz/gelb/blau)
  zur Hauptplatine → **Hypothese: Temperatur-/Feuchtesensor-Platinen** der
  Kanäle 0/1 (passt zur Firmwareanalyse: I²C-artiger Bus, HDC1080-ähnliche
  Umrechnung, Adresse 0x40; 4 Adern = VCC, GND, SDA, SCL – Belegung ungeprüft).
* Heizelemente selbst nicht sichtbar (vermutlich in den grauen Luftkanälen).

**Hauptplatine, oberer Bereich (Kleinspannung)**
* Steckverbinder mit Siebdruck (teilweise lesbar): `SEN1`, `SEN2` (Sensorkabel
  stecken dort), `EXT`, `LIM…`, `FAN1+`, `FAN2+`, `FAN3+`.
* Grüne 2-polige Schraubklemme: 12-V-Einspeisung vom Netzteil (rot/schwarz).
* Elkos 100 µF/35 V und 220 µF/10 V, Spule „100“ → vermutlich Schaltregler
  12 V → 3,3/5 V.
* Breiter FPC-/Flachbandstecker links → vermutlich Display/Touch.
* Daneben ein IC unter einem kleinen Aluminium-Kühlkörper → **vermutlich die
  MCU** (bleibt drauf; Identifikation per SWD-IDCODE). Firmwareanalyse spricht
  für Cortex-M4 (STM32F4-kompatibel), Bestätigung offen.
* Ein 8-poliges IC (SOIC-8) im mittleren Bereich → Kandidat für den externen
  SPI-Flash (Firmware vergleicht JEDEC-ID `0xef4016` = Winbond W25Q32, 4 MiB).
  Beschriftung nicht lesbar.

**Hauptplatine, unterer Bereich (vermutlich Netzspannung!)**
* Zwei Bauteile im TO-220-Gehäuse auf Kühlkörpern, Siebdruck in der Nähe
  `OUT1`/`OUT2` → **Hypothese: Triacs oder SSR-artige Schaltstufen für zwei
  230-V-Heizungen**. Darüber kleinere ICs (evtl. Optotriacs zur Ansteuerung).
* Siebdruck `AC_N`, `JT1`; Schraubklemmen mit roten Ringkabelschuhen,
  X-Kondensator (grauer Quader), Widerstand, orangefarbenes Bauteil
  (evtl. Varistor/Thermosicherung) → Netzteil der Heizungen auf der Platine.
* **Folgerung (Hypothese): Die Heizungen laufen mit 230 V AC und werden auf der
  Hauptplatine geschaltet.** Bei SWD-Arbeiten daher: Gerät vom Netz trennen und
  die Platine stattdessen über die grüne 12-V-Klemme aus einem separaten
  12-V-Netzteil versorgen. Dann liegt keine Netzspannung auf der Platine.

## Sichtbefunde aus Foto 04–06: Hauptplatine Vorderseite (2026-11-15)

**Steckverbinder (Siebdruck)**
* Oben links: `SCRN` (vermutlich Display-Nebenanschluss), `LIM1`, `LIM2`
  (Namensrest aus 3D-Druckerelektronik; Funktion offen – evtl. ungenutzt).
* `SEN1`, `SEN2`: **5-adrige** Sensorkabel (blau, weiß, gelb, schwarz, rot) →
  passt zum 5-poligen Stecker der Sensorplatine (`SCL/SDA/VCC/GND/SWITCH`).
  Farbzuordnung noch nicht gemessen.
* **USB-C-Buchse sitzt direkt auf der Hauptplatine** (oben Mitte), daneben
  Sicherung `FU1` (Aufdruck „1110“, vermutlich rückstellbare PTC-Sicherung)
  und C53/C54. Ob die Datenleitungen zur MCU (USB-OTG-FS, PA11/PA12) gehen und
  ob nur Host-Betrieb (USB-Stick) möglich ist, ist offen.
* Rechts: mehrere 2-polige Stecker (Lüfter `FAN1+…FAN3+`, `LED`, `EXT`),
  jeweils mit Transistor (Q5, Q6, Q9–Q11 …) und Freilaufdiode (D…) → Low-Side-
  geschaltete 12-V-Lasten. Ein dritter kleiner Lüfter (COOLCOX, 30-mm-Klasse,
  12 V) ist oben im Gehäuse sichtbar.
* Grüne Schraubklemme: 12-V-Eingang.

**Logikbereich**
* MCU unter Kühlkörper (Bezeichnung verdeckt), daneben Quarz `Y1`.
* **Taster `RST1`** neben der MCU → NRST ist dort zugänglich (für
  „Connect under reset“ mit dem ST-Link; Pad des Tasters, Gegenseite = GND).
* SOIC-8 `U11` rechts neben der MCU, Aufdruck unscharf (Hersteller-Logo +
  „…Q32…“-artig) → **sehr wahrscheinlich 32-Mbit-SPI-NOR-Flash (4 MiB)** für
  Schriften/Bilder; passt zur Firmware (Größenzweig 4 MiB). Hersteller offen.
* `U8` (SOT-223) mit L2 „100“, C23 220 µF/10 V, C17 100 µF/35 V → Spannungs-
  regelung 12 V → 3,3 V (Schaltregler + LDO, Details offen).
* `J1`: breiter FPC-Stecker zum Display (Flachbandkabel, AWM 20624).
* **Einreihige Stiftleiste (ca. 9–10 Pins) unter der MCU, Siebdruck in der Nähe
  `JP10`/`JP9`** → **Kandidat für Programmier-/Debug-Header (SWD, ggf. UART,
  BOOT0)**. Pinbeschriftung auf der Vorderseite nicht lesbar → Rückseite bzw.
  Durchgangsmessung nötig.

**Netzspannungsbereich (Heizungen)**
* `U4`, `U2`: 6-polige Optokoppler mit Aufdruck „3063“ → **MOC3063**
  (Optotriac mit Nulldurchgangserkennung, 600 V). Bestätigt: Die MCU steuert
  die Heizungen galvanisch getrennt über Optotriacs an.
* `U5`, `U3`: TO-220-Bauteile auf Kühlkörpern → **Triacs** (Typ verdeckt).
* Gelbes Bauteil bei `R2`, Widerstand `R3`, grauer X-Kondensator, `JP11`
  → Snubber/Entstörung.
* Klemmen `AC-L-OUT1`, `N-OUT2` u. a. → **Heizungen 230 V AC, je Kanal ein
  Triac.** Wegen der Nulldurchgangs-Optotriacs ist nur Vollwellen-Paketsteuerung
  möglich (keine Phasenanschnittsteuerung) – passt zum 101-Phasen-Zyklus des
  Original-Ausgangsvergleichs (`0x0801c8b8`).

**Folgerung für die eigene Firmware:** Heizung = langsames Ein/Aus bzw.
Schwingungspaket-PWM pro Kanal auf zwei GPIOs (Optotriac-LED), Lüfter =
Low-Side-MOSFETs. Schutzlogik muss bei Fehler beide Optotriac-Ausgänge sicher
abschalten; ein hängender Ausgang bedeutet volle 230-V-Heizleistung.

## Sichtbefunde aus Foto 07–09: Hauptplatine Rückseite (2026-11-15)

**Debug-/Programmier-Header (die einreihige Stiftleiste bei `JP9/JP10`),
Siebdruck auf der Rückseite, Reihenfolge von oben:**

| Pin | Siebdruck | Bedeutung | ST-Link-V2-Anschluss |
|---|---|---|---|
| 1 | `RST` | NRST der MCU | `RST` |
| 2 | `GND` | Masse | `GND` |
| 3 | `TX` | UART-TX der MCU (vermutl. USART1 PA9) | – (USB-UART-Adapter RX) |
| 4 | `RX` | UART-RX der MCU (vermutl. USART1 PA10) | – (USB-UART-Adapter TX) |
| 5 | `BOOT0` | Boot-Modus (High beim Reset → ROM-Bootloader) | ggf. per Brücke an 3V3 |
| 6 | `TCK` | SWCLK (PA14) | `SWCLK` |
| 7 | `GND` | Masse | `GND` |
| 8 | `DIO` | SWDIO (PA13) | `SWDIO` |
| 9 | `3V3` | 3,3-V-Versorgung der Platine | nur bei Versorgung über den ST-Link (Variante A), sonst frei |

Pinnummern zählen von `RST` aus; quadratische Pads (Pin-1-Markierung) sind bei
`BOOT0` und `3V3` zu sehen – Zählrichtung vor dem Anschließen per Durchgang
(GND-Pins gegen 12-V-Minus) bestätigen.

**Stromversorgung beim Auslesen (Entscheidung 2026-11-15)**
* **Variante A (empfohlen fürs Flash-Backup):** 3,3 V vom ST-Link an `3V3`
  (Pin 9), Gerät vom Netz, kein 12-V-Netzteil. Vorteile: keine zweite
  Stromquelle nötig, Lüfter-/Heizungsstufen ohne Versorgung, keine Netzspannung.
  Bedingungen: Sensorkabel abziehen, „connect under reset“ nutzen (MCU bleibt im
  Reset bzw. angehalten → geringer Strombedarf), SWD-Takt bei Problemen
  reduzieren. Der ST-Link-Klon liefert über seinen kleinen Spannungsregler nur
  begrenzten Strom (typisch ~100–150 mA verlässlich); startet die Original-App
  mit Display, kann die Spannung einbrechen → instabile Verbindung. 3,3 V speisen
  dabei rückwärts in den Ausgang des Platinenreglers (`U8`); das ist bei solchen
  Platinen üblich und unkritisch, aber nicht gemessen.
* **Variante B:** 12 V an der grünen Klemme aus separatem Netzteil, `3V3` frei.
  Nötig später für Tests mit laufender Firmware, Display und Lüftern.
* **Nie beides gleichzeitig**, und nie mit eingestecktem Netzkabel.

**Lage auf der Vorderseite (abgeleitet, nicht gemessen)** – Grafik
`st-link_anschluss.png`, erzeugt mit `python3 -I hardware/werkzeuge/annotate_debug_header.py`
(die Bild-Skripte in `hardware/werkzeuge/` erzeugen mit `--englisch ZIEL` englische Fassungen fürs Wiki):
* Die 9 Stifte stehen auf der Vorderseite einreihig unter dem MCU-Kühlkörper
  (bei `JP9/JP10`). **Pin 1 = `RST` links (Seite Display-Flachstecker `J1`),
  Pin 9 = `3V3` rechts (Seite grüne 12-V-Klemme / Diode `D14`).**
* Herleitung: Beim Umdrehen der Platine wird Rückseite-links → Vorderseite-oben
  und Rückseite-oben → Vorderseite-links. Gegenprobe an drei Merkmalen:
  USB-C/`SEN1`/`SEN2` (Rückseite links, Vorderseite oben), 12-V-Klemmenpads
  (Rückseite unten am Header-Ende `3V3`, Vorderseite rechts neben Pin 9),
  Optotriac-Footprints (Rückseite neben `RST`-Ende bzw. `3V3`-Ende ↔
  Vorderseite `U4` unter Pin 1–3 bzw. `U2` unter Pin 6–8). Alle drei stimmen.
* Kein Multimeter verfügbar (2026-11-15), daher keine Durchgangsprüfung. Risiko
  gering, weil nur RST/GND/SWCLK/SWDIO verbunden werden und `3V3` frei bleibt;
  eine erfolgreiche SWD-Verbindung (IDCODE lesbar) bestätigt die Zuordnung
  nachträglich.
* Pinpositionen in der Grafik von Hand aus Foto 06 bestimmt (Skript, Konstante
  `PINS_X`).

**Folgerungen**
* SWD (TCK/DIO), Reset und BOOT0 sind **vollständig herausgeführt** → kein
  Löten an der MCU nötig, Kühlkörper bleibt drauf.
* Wenn die Originalfirmware PA13/PA14 als GPIO nutzt: ST-Link mit
  „connect under reset“ (RST verbunden) **oder** BOOT0 beim Einschalten auf 3V3
  → ROM-Bootloader, App startet nicht, SWD bleibt frei.
* Alternative ohne ST-Link: BOOT0 high + USB-UART-Adapter (3,3 V) an TX/RX →
  STM32-ROM-Bootloader per `stm32flash` (Auslesen nur ohne Ausleseschutz RDP).
* Zusätzlicher 4-poliger Footprint `UART` oben links (unbestückt bzw.
  Lötaugen) – Belegung offen; evtl. dieselbe oder eine zweite UART (WLAN-Mod
  der Community nutzt eine UART).

**Sensorstecker auf der Rückseite (Siebdruck je 5 Pins):**
* `SEN1`: `HUMADC1`, `HUMPWR1`, `TMPADC1`, `GND`, `LIM3`
* `SEN2`: `HUMADC2`, `HUMPWR2`, `TMPADC2`, `GND`, `LIM4`
* Die Namen deuten auf eine **ältere/alternative Analog-Sensorvariante**
  (Thermistor-ADC, geschaltete Feuchteversorgung). Die verbaute Sensorplatine
  ist aber digital (`SCL/SDA/VCC/GND/SWITCH`). Bei 1:1-Kabel ergäbe sich
  `HUMADC↔SCL`, `HUMPWR↔SDA`, `TMPADC↔VCC`, `GND↔GND`, `LIM↔SWITCH` –
  **unbestätigt, per Durchgangsmessung prüfen**. Die Firmware-Analyse fand
  einen Bit-Bang-I²C-Bus (GPIO), was zu umgewidmeten ADC-Pins passt.
* `LIM3`/`LIM4` = Box-Schalter. Hypothese aus der Firmware: Box-Eingänge an
  PA13/PA14 (= `DIO`/`TCK`). **Prüfbar ohne Strom:** Durchgang `SEN1`-Pin
  `LIM3` ↔ Header `TCK`/`DIO`, ebenso `LIM4`.
* `LIM1`, `LIM2` (je `S − +`): weitere Schaltereingänge, Funktion offen.

**Netzteil (rechter Teil)**: Netzspannungsbereich durch **Frässchlitze**
(Kriechstreckenverlängerung) vom Logikteil getrennt, breite Leiterbahnen zu den
Triacs/Klemmen. Bestätigt die Trennung 230 V ↔ Kleinspannung.

## Offene Fragen / benötigte Fotos

1. ~~Hauptplatine von oben~~ weitgehend erledigt (Foto 04–06). Noch offen:
   Typenaufdruck der Triacs `U5/U3` (seitlich) und von `U11` (scharf, nah).
   Ursprünglich: Hauptplatine senkrecht von oben, formatfüllend und scharf (Siebdruck lesbar),
   besonders: Steckerbeschriftungen, SOIC-8-Beschriftung, ICs bei `OUT1/OUT2`,
   Beschriftung der TO-220-Bauteile (seitlich fotografieren).
2. ~~Rückseite der Hauptplatine~~ erledigt (Foto 07–09).
   Ursprünglich: Rückseite der Hauptplatine (dafür abschrauben, Kabel vorher fotografieren):
   Suche nach SWD-Pads (`SWDIO/DIO`, `SWCLK/CLK`, `GND`, `3V3`, ggf. `NRST`) und
   UART-Pads (`TX`, `RX`).
3. Display-/Frontplatine (beide Seiten; USB-C sitzt nicht dort, sondern auf der
   Hauptplatine) – niedrige Priorität.
4. ~~Sensorplatine nah~~ erledigt (Foto 02/03); Sensorchip-Beschriftung
   bleibt unlesbar – optional Makrofoto von `U1`.
5. ~~NRST/BOOT0~~ erledigt: Debug-Header `RST GND TX RX BOOT0 TCK GND DIO 3V3`.
6. Typenschild/Aufdruck der Heizelemente (Leistung, Spannung), falls zugänglich.
7. Durchgangsmessungen – **derzeit kein Multimeter verfügbar**, zurückgestellt (Gerät stromlos!): `LIM3`/`LIM4` ↔ `TCK`/`DIO`;
   Sensorkabel-Adern ↔ `SEN1`-Pins; Header-GND ↔ 12-V-Minus.
