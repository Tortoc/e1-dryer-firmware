# Flash-Backup per ST-Link (Chitu E1)

Ziel: Bevor irgendetwas an der Firmware geändert wird, den **kompletten
internen Flash** (Bootloader + Originalfirmware), den OTP-/Systembereich und
die Option Bytes des Chips **nur lesend** sichern. Die Skripte hier schreiben,
löschen und entsperren nichts (siehe [Sicherheit](#sicherheit)).

Getestet ist alles **nur offline** (Syntax, Konfiguration ohne Adapter,
Python-Tests, Ablauf gegen ein simuliertes `openocd`). Mit echter Hardware ist
noch nichts gelaufen – erste Ausführung bitte aufmerksam beobachten.

## Kurzfassung (exakte Befehle)

Im Wurzelverzeichnis des Repos:

```sh
sh hardware/backup_tools/check_setup.sh      # 1. Werkzeuge, USB, Rechte prüfen
sh hardware/backup_tools/identify.sh         # 2. Chip + Ausleseschutz lesen
sh hardware/backup_tools/dump_flash.sh       # 3. nur wenn 2. "RDP Level 0" meldet
```

Das Backup liegt danach in `hardware/backup/<Datum-Uhrzeit>/` (nicht im Git).
Diesen Ordner zusätzlich auf einen zweiten Datenträger kopieren.

## Was du brauchst

* ST-Link-V2 (auch Klon, z. B. AZDelivery) mit 4–5 Dupont-Kabeln (Buchse–Buchse).
* Den geöffneten E1, **Netzkabel gezogen**.
* Nichts weiter: Strom kommt beim Backup vom ST-Link (Variante A).

## Schritt 0: Gerät vorbereiten (Sicherheit zuerst)

1. **Netzstecker ziehen.** Auf der Hauptplatine liegen sonst 230 V an
   (Heizungs-Triacs, Netzklemmen, unterer Platinenteil). Einige Minuten warten.
2. Die grüne 12-V-Schraubklemme bleibt so, wie sie ist – das eingebaute Netzteil
   ist ohne Netzkabel stromlos. **Kein** zusätzliches 12-V-Netzteil anschließen.
3. Beide **Sensorkabel** an `SEN1` und `SEN2` abziehen (die Box-Schalter hängen
   vermutlich an denselben MCU-Pins wie SWD und könnten stören).
4. Vor dem Anfassen der Platine kurz ein geerdetes Metallteil (Heizkörper)
   berühren (ESD).

## Schritt 1: `check_setup.sh` – Rechner vorbereiten

ST-Link per USB einstecken (noch **ohne** Kabel zur Platine) und ausführen:

```sh
sh hardware/backup_tools/check_setup.sh
```

Das Skript greift nicht auf den Chip zu. Es prüft:

| Zeile | Bedeutung | Wenn `[FEHLER]` |
|---|---|---|
| Werkzeuge | `openocd`, `python3`, `sha256sum` vorhanden | Paket installieren |
| OpenOCD-Konfiguration | `e1_readonly.cfg`/`e1_procs.tcl` laden fehlerfrei, keine Flash-Bank | Dateien wurden verändert → aus Git wiederherstellen |
| ST-Link per USB | `lsusb` sieht `0483:3748` (ST-LINK/V2) o. ä. | anderes Kabel/USB-Port, kein Hub; `sudo dmesg \| tail` |
| Zugriffsrechte | `/dev/bus/usb/…` les-/schreibbar | udev-Regeln neu laden (Befehl steht in der Ausgabe), ST-Link neu einstecken |
| Ablageordner | `hardware/backup/` ist gitignored | `.gitignore` prüfen |
| Selbstprüfung | Tests inkl. Suche nach verbotenen Befehlen bestehen | **nicht weitermachen**, Befund melden |

Am Ende steht `Ergebnis: bereit` oder die Zahl der Fehler.

## Schritt 2: Verkabelung (Variante A: Strom vom ST-Link)

Grafik: [`../st-link_anschluss.png`](../st-link_anschluss.png). Die Lage der
Pins ist aus Fotos **abgeleitet, nicht gemessen** (siehe `../README.md`).
Der Debug-Header sitzt einreihig unter dem MCU-Kühlkörper; auf der Vorderseite
ist **Pin 1 = `RST` links** (Seite Display-Flachstecker), **Pin 9 = `3V3`
rechts** (Seite grüne 12-V-Klemme).

ST-Link vorher vom USB **abziehen**, dann verbinden:

| Header-Pin | Siebdruck | ST-Link-V2-Pin (Gehäusebeschriftung) |
|---|---|---|
| 1 | `RST` | `RST` |
| 2 | `GND` | `GND` |
| 3 | `TX` | – frei lassen |
| 4 | `RX` | – frei lassen |
| 5 | `BOOT0` | – frei lassen (nur Notweg, siehe Fehlersuche) |
| 6 | `TCK` | `SWCLK` |
| 7 | `GND` | (zweites `GND`, optional) |
| 8 | `DIO` | `SWDIO` |
| 9 | `3V3` | `3.3V` |

* **Niemals den `5.0V`-Pin des ST-Link anschließen.**
* Pinbelegung des ST-Link-Klons **auf dessen Gehäuse ablesen** (typisch:
  `RST, SWCLK, SWIM, SWDIO, GND, GND, 3.3V, 3.3V, 5.0V, 5.0V`; `SWIM` bleibt frei).
* Erst wenn alles steckt, den ST-Link in den USB-Port stecken. Die Platine
  bekommt dann 3,3 V und die Originalfirmware startet kurz – das ist normal.

## Schritt 3: `identify.sh` – Chip und Ausleseschutz lesen

```sh
sh hardware/backup_tools/identify.sh
```

Ablauf: OpenOCD verbindet „under reset“ (NRST gezogen) mit 480 kHz, bei
Misserfolg mit 100 kHz, hält den Kern direkt am Reset-Vektor an (die
Originalfirmware führt keinen Befehl aus) und liest nur diese Register:

| Ausgabe | Adresse | Bedeutung |
|---|---|---|
| `Reset+Halt: OK (Zustand: halted)` | – | Kern angehalten, alles gut |
| `DBGMCU_IDCODE` | `0xE0042000` | Chipfamilie. `DEV_ID 0x413` = STM32F405/407 (oder GD32F405/407-Klon), `0x419` = F42x/43x usw. `UNBEKANNT` = kein STM32F4 → **kein Abzug** |
| `CPUID` | `0xE000ED00` | Prozessorkern; erwartet `Cortex-M4` |
| `Flashgröße` | `0x1FFF7A22` | interner Flash in KiB (z. B. 512 oder 1024) |
| `UID` | `0x1FFF7A10` | eindeutige Seriennummer des Chips (privat, nicht veröffentlichen) |
| `FLASH_OPTCR` | `0x40023C14` | Option-Register; daraus das RDP-Byte |
| `RDP-Byte 0xaa` | | **Level 0**: kein Ausleseschutz → weiter mit Schritt 4 |
| `RDP-Byte 0xcc` | | **Level 2**: dauerhaft gesperrt, Auslesen unmöglich |
| anderes RDP-Byte | | **Level 1**: Ausleseschutz aktiv, Flash nicht lesbar |
| `Watchdog: HARDWARE` | | Watchdog läuft ab Reset; die Skripte frieren ihn beim Halt ein |
| `Schreibschutz-Sektoren` | | per Option Byte schreibgeschützte Sektoren (nur Info) |

Exitcode: `0` = STM32F4-kompatibel + RDP Level 0, `3` = Level 1, `4` = Level 2,
`5` = kein (plausibler) STM32F4, `6` = keine Verbindung. Jede Ausführung
schreibt ein Log nach `hardware/backup/logs/identify_<Zeit>.log`.

**Bei RDP Level 1: nichts weiter tun und Befund melden.** Der Wechsel von
Level 1 auf Level 0 („Unlock“) **löscht den gesamten Flash** inklusive
Bootloader und Originalfirmware unwiderruflich. Kein Skript hier bietet das an.

## Schritt 4: `dump_flash.sh` – Backup ziehen

```sh
sh hardware/backup_tools/dump_flash.sh
```

1. Prüft erneut Chip und RDP (wie Schritt 3) und bricht ab, wenn nicht
   „STM32F4-kompatibel + Level 0“.
2. Liest in **zwei getrennten OpenOCD-Sitzungen** jeweils:
   * internen Flash ab `0x08000000` (Größe aus dem Register),
   * OTP-/Systembereich `0x1FFF7800`, 528 Bytes,
   * Option Bytes `0x1FFFC000`, 16 Bytes.
3. Vergleicht die SHA-256-Werte beider Durchgänge. Nur wenn alles identisch
   ist, entstehen die endgültigen Dateien.
4. Schreibt die Auswertung von `analyze_dump.py` nach `analyse.txt`.

Dauer: bei 1 MiB und 480 kHz geschätzt 1–5 Minuten je Durchgang (nicht
gemessen). Ergebnisordner `hardware/backup/<JJJJMMTT-hhmmss>/`:

| Datei | Inhalt |
|---|---|
| `flash.bin` | kompletter interner Flash (Bootloader `0x0–0x7FFF` + Anwendung ab `0x8000`) |
| `otp.bin`, `optionbytes.bin` | OTP-/Systembereich, Option Bytes |
| `*_pass1.bin`, `*_pass2.bin` | Rohdaten beider Durchgänge (Beleg) |
| `metadaten.txt` | Datum, openocd-Version, Takt, IDCODE, CPUID, UID, OPTCR, RDP, Größen, SHA-256 |
| `SHA256SUMS` | prüfbar mit `cd hardware/backup/<Ordner> && sha256sum -c SHA256SUMS` |
| `identify.txt`, `openocd*.log` | Klartext-Kennung und vollständige Logs |
| `analyse.txt`, `bootloader.bin` | Auswertung und extrahierter Bootloader |

Meldet Schritt 4 `UNTERSCHIEDLICH`: Abzug **nicht** verwenden, Kabel kürzer
machen und mit niedrigerem Takt wiederholen: `E1_SPEEDS="100 50" sh hardware/backup_tools/dump_flash.sh`.

Danach: ST-Link vom USB ziehen, Kabel entfernen, Sensorkabel wieder anstecken.

## Schritt 5: `analyze_dump.py` – Auswertung lesen

Läuft automatisch; manuell: `python3 -I hardware/backup_tools/analyze_dump.py hardware/backup/<Ordner>/flash.bin`

* **Anwendung gegen Update-Payload:** `IDENTISCH` heißt, ab `0x08008000` steht
  byte für byte die entschlüsselte 1.2.0-Payload (`analysis/e1_v1.2.0_decrypted.bin`,
  194 560 Bytes). `ABWEICHUNG` mit Adressbereichen: andere Firmwareversion,
  gespeicherte Einstellungen im App-Bereich oder Lesefehler.
* **Nach dem Payload-Ende:** Bytes ≠ 0xFF dort deuten auf gespeicherte Daten
  (z. B. Einstellungen) hin.
* **Bootloader:** SHA-256 und Byte-Vergleich mit dem Community-Referenz-
  bootloader (`analysis/community_boot_reference.bin`). `IDENTISCH` oder
  „x von 32768 Bytes gleich“. Der Bootloader liegt zusätzlich als `bootloader.bin` vor.
* **Vektortabellen:** Stackpointer im SRAM und Reset-Vektor als Thumb-Adresse
  im jeweiligen Bereich → `plausibel`. `UNPLAUSIBEL` bei Bootloader **und**
  Anwendung deutet auf einen Lesefehler.
* **Freie Bereiche / leere Sektoren:** wo im Flash nur `0xFF` steht
  (Sektorlayout STM32F4: 4×16, 1×64, 7×128 KiB; bei Klonen ggf. anders).

Das sind reine Bytebefunde – keine Aussage über Funktion oder darüber, ob sich
ein Abbild zum Zurückschreiben eignet.

## Fehlersuche

**„keine Verbindung bei 480/100 kHz“, `Error: open failed`**
→ ST-Link wird nicht gefunden: `check_setup.sh` ausführen (USB, Rechte).

**`Error: init mode failed (unable to connect to the target)` o. ä.**
1. Verkabelung prüfen: SWCLK↔`TCK` (Pin 6), SWDIO↔`DIO` (Pin 8), GND↔`GND`,
   3.3V↔`3V3`. Vertauschte TCK/DIO sind der häufigste Fehler.
2. Takt senken: `E1_SPEEDS="100 50 25" sh hardware/backup_tools/identify.sh`.
   Kurze Kabel (< 15 cm) verwenden.
3. **RST-Leitung:** Bei manchen ST-Link-V2-Klonen ist der `RST`-Pin nur für
   STM8 (SWIM) verdrahtet und zieht NRST beim STM32 nicht. Dann läuft die
   Originalfirmware an und belegt vermutlich PA13/PA14 als Box-Eingänge →
   SWD bricht ab. Abhilfe von Hand: Taster `RST1` neben der MCU **gedrückt
   halten**, `identify.sh` starten und den Taster etwa 1 s nach der Meldung
   „Verbindungsversuch …“ loslassen.
   **Am E1 bestätigt (2026-11-17):** Der RST-Pin des verwendeten Klons zieht
   NRST nicht. Dann `E1_RESET_MANUELL=1` setzen (für `identify.sh` und
   `dump_flash.sh`): Statt `reset halt` (gäbe nur C_HALT frei, die Firmware
   liefe an) wird der Vector Catch gesetzt und bis 30 s auf den Halt
   gewartet. RST1 gedrückt halten, Skript starten, nach ~5 s loslassen. Ist
   der Kern schon angehalten, entfällt der Taster; er bleibt zwischen den
   Sitzungen angehalten, solange der ST-Link Strom liefert.
4. **BOOT0-Notweg** (wenn 3. nicht hilft): ST-Link vom USB ziehen, eine
   Drahtbrücke von Header-Pin 5 `BOOT0` nach Pin 9 `3V3` stecken (zusätzlich
   zum 3.3V-Kabel), ST-Link einstecken, Skripte normal ausführen. Mit BOOT0
   high startet beim Einschalten bzw. bei jedem Reset der ROM-Bootloader von
   ST statt der Originalfirmware; SWD bleibt frei, der Flash ist weiter unter
   `0x08000000` lesbar. Die Brücke während der ganzen Sitzung stecken lassen
   (jeder Reset fragt BOOT0 neu ab) und danach **entfernen**. Hinweis: Ist
   `BOOT1`/PB2 auf der Platine high, startet stattdessen aus dem SRAM – für
   das Auslesen unkritisch, aber dann ist die Kernzustandsanzeige wenig aussagekräftig.
5. Spannung bricht ein (Verbindung reißt mitten im Abzug ab): Der ST-Link-Klon
   liefert nur wenig Strom. Andere USB-Buchse am Rechner versuchen; wenn es
   nicht reicht, später Variante B (separates 12-V-Netzteil, `3V3` frei,
   **nie beides zugleich**, siehe `../README.md`).

**„ACHTUNG: Kein (plausibler) STM32F4 erkannt“**
Der Chip ist evtl. ein Klon mit abweichender Kennung (z. B. AT32F4 oder
APM32), oder ein Register wurde falsch gelesen. Kein Abzug wird gestartet.
Log-Datei (`hardware/backup/logs/…`) unverändert weitergeben; die Skripte
werden dann angepasst. GD32F4-Klone melden meist dieselben Werte wie
STM32F405/407 und werden deshalb als „STM32F4-kompatibel“ erkannt; deren
Sektorlayout oberhalb 1 MiB kann abweichen (betrifft nur die Anzeige leerer Sektoren).

**Warnung über alte ST-Link-Firmware:** für das Auslesen meist unkritisch.
Ein Firmware-Update des ST-Link ist für das Backup nicht nötig.

## Sicherheit

* **Kein Skript schreibt, löscht oder entsperrt.** Es kommen keine Befehle wie
  `stm32f4x unlock`, `stm32f4x lock`, `stm32f4x options_write`,
  `stm32f4x mass_erase`, `flash erase_*`, `flash write_*`, `program`,
  `st-flash write/erase` vor.
* Strukturelle Absicherung: `e1_readonly.cfg` definiert **keine Flash-Bank**.
  Ohne Flash-Treiber gibt es die Flash- und Option-Byte-Befehle in der
  OpenOCD-Sitzung gar nicht; gelesen wird mit `read_memory`/`dump_image`.
* Einzige Schreibzugriffe: Debug-Register zum Anhalten (`reset halt`,
  Vector Catch) und `DBGMCU_APB1_FZ` (`0xE0042008`, Watchdog im Halt
  einfrieren, nur nach erkannter STM32F4-Kennung). Beides betrifft weder
  Flash noch Option Bytes.
* `test_analyze_dump.py` prüft das automatisch (Mustersuche in allen Skripten,
  Konfiguration ohne Flash-Bank, Schreiben nur über `e1_rmw32` auf `0xE0042008` und `0xE000EDFC`) und läuft in
  `check_setup.sh` und `rekonstruktion/test_all.sh` mit.
* Abzüge, Logs und UID sind proprietär bzw. privat: Ablage nur unter
  `hardware/backup/` (gitignored), nicht veröffentlichen.

## Dateien

| Datei | Zweck |
|---|---|
| `check_setup.sh` | Werkzeuge, OpenOCD-Konfiguration, USB, udev, Selbstprüfung |
| `identify.sh` | Kennung + RDP lesen (Klartext + Log) |
| `dump_flash.sh` | zweifacher Abzug, Vergleich, Metadaten, Auswertung |
| `common.sh` | gemeinsame Shell-Funktionen (OpenOCD-Aufruf, Taktrückfall) |
| `e1_readonly.cfg` | OpenOCD-Zielkonfiguration ohne Flash-Bank, connect under reset, tolerante CPUTAPID |
| `e1_procs.tcl` | Tcl-Prozeduren `e1_identify`, `e1_dump` (nur Lesen) |
| `e1_idinfo.py` | Auswertung IDCODE/CPUID/Flashgröße/UID/OPTCR → Klartext, Exitcode |
| `analyze_dump.py` | Offline-Auswertung eines Abzugs |
| `test_analyze_dump.py` | Offline-Tests (synthetische Daten, simuliertes openocd, Sicherheitsprüfung) |

Umgebungsvariablen: `E1_SPEEDS` (Takte in kHz, Standard `"480 100"`),
`E1_BACKUP_ROOT` (Ablage, Standard `hardware/backup`).

Tests: `python3 -I hardware/backup_tools/test_analyze_dump.py`.

## Arbeitsstand

* 2026-11-15: Gerüst angelegt.
* 2026-11-15: Erledigt: `check_setup.sh`, `identify.sh`, `dump_flash.sh`,
  `common.sh`, `e1_readonly.cfg`, `e1_procs.tcl`, `e1_idinfo.py`,
  `analyze_dump.py`, `test_analyze_dump.py` (27 Tests bestanden, inkl.
  simuliertem Abzug), Anleitung. OpenOCD lädt die Konfiguration ohne Adapter
  fehlerfrei; Fehlerbild ohne ST-Link ist `Error: open failed` (erwartet).
  shellcheck ist nicht installiert, nur `sh -n` geprüft.
* Offen: erster Lauf mit echtem ST-Link (Takt, NRST-Verhalten des Klons,
  tatsächliche Dauer); Verhalten von `read_memory` über HLA bei RDP Level 1
  (erwartet: Register lesbar, Flash nicht) ist nicht praktisch geprüft.

## Auswertung des Backups

```sh
sh hardware/backup_tools/auswerten.sh            # neuestes Backup
sh hardware/backup_tools/auswerten.sh hardware/backup/<Zeitstempel>
```

Nur lesend und offline: Prüfsummen, `analyze_dump.py` (Bootloader
ausschneiden, Vergleich mit Community-Referenz), `bootloader_pruefen.py`
(installierte Originalversion 1.1.5/1.1.8/1.2.0, Bootloader-Merkmale für den
USB-Stick-Weg: `update.GZH`, Magic, XOR-Startwert, App-Adresse, USB-MSC;
Erfolgskennzeichen bei `0x08007FFC`) und Ghidra-Import des Bootloaders mit
Pseudocode-Export (`SeedVectors.java` + `SeedThumbPointers.java`, findet auch
nur über Zeiger erreichbare Funktionen). Ergebnis: `auswertung.txt`,
`bootloader.bin`, `bootloader_decompiled.c` im Backup-Ordner (nicht im Repo).
Test mit synthetischem Abzug: `python3 -I hardware/backup_tools/test_bootloader_pruefen.py`.
