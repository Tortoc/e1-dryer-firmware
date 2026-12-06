# Eigener Bootloader

Ersetzt den Chitu-Bootloader in Sektor 0–1 (`0x08000000`–`0x08007FFF`,
32 KiB). Die Anwendung bleibt bei `0x08008000`: Derselbe Build läuft hinter
beiden Bootloadern (wichtig für die Erstinstallation per `update.GZH`).
Nutzerentscheidung 2026-11-18.

Stand: **Phase 1–3 fertig, am Gerät ungetestet** (QEMU-Startprobe ok; USB
bildet QEMU nicht nach). 26,6 KiB von 32 KiB.

## Ablauf beim Start

1. Heizung (PB8/PB9) als Allererstes aus, dann Lüfter PB10–PB14 aus –
   anders als beim Chitu-Bootloader keine ungesteuerte Phase.
2. USB-Stick: Ist nach 0,4 s kein Gerät angeschlossen, geht es sofort
   weiter; sonst bis 4 s auf das Einbinden warten. `E1_FW.BIN` im
   Hauptverzeichnis erst vollständig lesen und prüfen (Größe, Kennblock,
   CRC), nur wenn gültig und anders als die installierte Firmware:
   Sektoren ab `0x08008000` löschen, schreiben, danach CRC im Flash prüfen.
   Fortschritt auf dem Display. Sektor 0–1 sind im Treiber gesperrt.
3. Anwendung per Kennblock prüfen (Kennung, Art, Startadresse, Länge,
   CRC-32) und starten. Sonst Meldung auf dem Display („KEINE FIRMWARE“ +
   Grund) und auf einen Stick warten (Einstecken genügt, kein Neustart).

## Update per USB-Stick

* Stick mit FAT16, FAT32 oder exFAT (Werkszustand großer Sticks); Groß-/
  Kleinschreibung des Dateinamens egal.
* `firmware/build/arm-boot/E1_FW.BIN` (= volle Variante
  `build/arm-voll/e1_firmware.bin` mit allen Sprachen samt CJK, legt
  `test.sh` an) ins Hauptverzeichnis kopieren. Die kompakte
  `build/arm-boot/e1_firmware.bin` geht ebenso.
* Stick einstecken, Trockner neu starten (Diagnose-Seite „Neustart“,
  Konsole `neustart` oder aus/ein). Steckt der Stick weiter, meldet der
  Bootloader beim nächsten Start „FIRMWARE AKTUELL“ und startet normal.
* Abhängigkeiten: TinyUSB 0.21.0 (MIT, Host + Mass Storage, DWC2 ohne
  VBUS-Erkennung, damit PA9 UART bleibt) und FatFs R0.16 aus
  `stm32_mw_fatfs` (BSD-3), nur lesend, mit exFAT und langen Dateinamen.
  exFAT: Microsoft hat die Spezifikation 2019 offengelegt und die Patente
  über das Open Invention Network für Linux freigegeben – formal nicht
  ausdrücklich für Mikrocontroller-Firmware; bewusst in Kauf genommen.

Ein abgebrochenes Update hinterlässt eine Anwendung mit falscher CRC: Der
Bootloader startet sie nicht, sondern wartet auf den Stick. Der
ROM-Bootloader von ST (BOOT0) bleibt immer als Notweg.

## Kennblock

`core/include/e1/kennblock.h`: 36 Byte fest bei Offset `0x200` jedes Abbilds
(Anwendung, Bootloader, Lebenszeichen) mit Kennung `E1KB`, Art, Länge,
CRC-32, Startadresse und Version. `werkzeuge/kennblock.py` setzt Länge und
CRC nach dem Bauen in `.bin` und `.elf`; `kennblock.py pruefen <bin>` zeigt
ihn an. Der Chitu-Bootloader ignoriert den Block.

**Folge:** Hinter dem eigenen Bootloader startet nur Firmware mit Kennblock
(eigene ab 0.12.0). Zurück zur Originalfirmware nur über ein komplettes
Backup (`wiederherstellen.sh` bzw. ESP „Backup komplett zurückspielen“),
das auch den Chitu-Bootloader zurückbringt.

## Installieren

* **ST-Link:** `sh firmware/werkzeuge/flashen.sh bootloader`.
* **WLAN-Modul:** Weboberfläche → Einstellungen (Zahnrad) → „Firmware“ → Bootloader: `e1_bootloader.bin`
  hochladen (Prüfung: Kennblock Art Bootloader, Adresse `0x08000000`,
  ≤ 32 KiB) → „Installieren“ (ROM-Bootloader, mit Vergleich).
* **Installationsprogramm** `e1_bootinstaller` (`boot/installer.c`) für
  Nutzer ohne ESP/ST-Link: Anwendung für `0x08008000` mit eingebettetem
  Bootloader. Umstieg mit **einem** Stick: `build/arm-boot/umstieg/`
  (`update.GZH` = Installationsprogramm, `E1_FW.BIN` = Firmware) ins
  Hauptverzeichnis, einstecken, Trockner neu starten:
  1. Chitu-Bootloader installiert `update.GZH` und startet das
     Installationsprogramm.
  2. Es schreibt den Bootloader nach Sektor 0–1 (bis zu 3 Versuche, CRC
     geprüft; „NICHT AUSSCHALTEN“, ~1 s) und startet neu.
  3. Der eigene Bootloader findet `E1_FW.BIN` und installiert die Firmware.

  Ist der eingebettete Bootloader schon installiert, meldet es
  „BOOTLOADER AKTUELL“ und wartet (kein Neustart-Kreislauf). Späteres
  Bootloader-Update: Installationsprogramm als `E1_FW.BIN` (oder per ESP
  „Installieren“), danach wieder die Firmware als `E1_FW.BIN`.
  Eingebettet in die normale Firmware geht nicht: Sie wäre dann größer als
  die Grenze `0x38000` von `update.GZH`.

Bricht das Schreiben über den ROM-Bootloader ab, einfach wiederholen. Fällt
beim Installationsprogramm der Strom aus, nur noch über BOOT0 zu retten.

## Phasen

1. ✓ Kennblock + CRC, Grundgerüst (Heizung aus, prüfen, starten,
   Fehlerbildschirm mit eigener 5×7-Schrift), QEMU-Startprobe
   (`eigener_bootloader`, `bootloader_ohne_anwendung`,
   `bootloader_kaputte_anwendung`), Installation per ST-Link und ESP.
2. ✓ USB-Stick-Update (`usb_stick.c`, `flash_intern.c`, Prüfung der
   Datei stückweise: `e1_bildpruef_*`, Test `test_kennblock`).
3. ✓ Installationsprogramm `e1_bootinstaller` (+ `umstieg/update.GZH`),
   QEMU-Probe `installationsprogramm` (Start und Selbstprüfung; QEMU
   schreibt den Flash nicht).
