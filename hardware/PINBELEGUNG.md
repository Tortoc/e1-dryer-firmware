# Pinbelegung Chitu E1 (Hypothesen)

Zusammenführung der statischen Firmwareanalyse (Payload v1.2.0, SHA-256
`9cc257f4…8f2d`, Basis `0x08008000`) mit den Fotobefunden aus `README.md`.
**Nichts davon ist gemessen.** Pinnamen setzen das STM32F4-Registerlayout
voraus (GPIOA `0x40020000`, GPIOB `0x40020400`, … GPIOH `0x40021C00`); der
MCU-Typ ist unbestätigt. Adressen gelten nur für diese Firmwareversion.

Thumb-Belege: `../analysis/pinbelegung/pin_init_asm.txt`, reproduzierbar mit
`sh analysis/pinbelegung/export_pin_asm.sh analysis/pinbelegung/pin_init_asm.txt`
(prüft den Payload-Hash; Teil von `rekonstruktion/test_all.sh`). Weitere
Quellen: `../analysis/BEFUNDE.md`, `../analysis/gpio_table.json`,
`../analysis/steuerpfad/README.md`, `../analysis/sensor_fault_qemu/README.md`,
`../analysis/output_*_qemu/README.md`, `../analysis/interlock_qemu/README.md`.

**Sicherheitsgrad:** *hoch* = direkt im Thumb-Code belegt (Register, Pinmaske,
Ablauf), Zuordnung zur Funktion eindeutig; *mittel* = Code belegt den Pin,
Funktion/Steckverbinder aus Zusammenhang oder Siebdruck erschlossen;
*niedrig* = Indiz oder mehrere konkurrierende Deutungen. „hoch“ heißt immer
nur: so steht es in der Firmware – nicht, dass die Platine so verdrahtet ist.

## Kurzfazit

* **Display:** kein FSMC, sondern 16-Bit-8080-Parallelbus per GPIO-Bitbang:
  Daten `PC0–PC15`, `PA4` = RS, `PA2` = WR, `PA1` = RD, `PA0` = vermutlich
  Hintergrundbeleuchtung. Controller „ilixxxx“ (480×320).
* **Sensoren:** zwei getrennte Bitbang-I²C-Busse: Kammer 1 `PA5` (SCL) /
  `PA15` (SDA, Open-Drain), Kammer 2 `PA7` (SCL) / `PA8` (SDA, Open-Drain).
* **Box-Schalter:** `PA14` (Kammer 1) und `PA13` (Kammer 2) werden in `main`
  sehr früh (`0x0802ad80`) als **Eingang mit Pull-up** initialisiert → SWD
  ist danach weg. Das bestätigt den Befund aus `BEFUNDE.md` auf Code-Ebene.
* **Ausgänge:** alles GPIO-Software-PWM (101 Stufen im TIM4-Interrupt), kein
  Timer-Ausgangspin: `PB8`/`PB9` = Reglerausgänge (→ vermutlich Optotriacs
  der Heizungen), `PB12`/`PB14` = 100/70-%-Ausgänge je Kammer (→ vermutlich
  Lüfter), `PB13` gemeinsamer Ausgang, `PB15`-Slot ohne Schreiber, `PB10`
  konfiguriert, aber ohne gefundenen Schreiber.
* **SPI-Flash:** SPI3 auf `PB3` (SCK) / `PB4` (MISO) / `PB5` (MOSI), CS `PB6`.
* **USB:** OTG-FS-Host auf `PA11`/`PA12` (AF10), Interrupt OTG_FS.
* **UART:** USART1 `PA9`/`PA10` (AF7), 115200 Baud im Konstruktor.
* **Touch:** Firmware enthält zwei Varianten (resistiv per SPI-Bitbang
  `PH1`/`PB2`/`PA3`/`PA6` und kapazitiv per I²C-Bitbang `PD13`/`PB15`/`PD11`);
  welche verbaut ist, ist offen.
* **MCU-Indizien:** SYSCLK 84 MHz (HSE 25 MHz, PLL M=25 N=336 P=4 Q=7), kein
  FSMC, nur OTG-FS genutzt → passt gut zu **STM32F401** (oder F411); F405/407
  bzw. GD32-Klon nicht ausgeschlossen. IDCODE klärt das beim Backup.

## Tabelle

Konfiguration = Parameter des StdPeriph-`GPIO_Init` (`0x0800a534`):
Modus (IN/OUT/AF), Ausgangstyp (PP = Push-Pull, OD = Open-Drain), Pull
(PU/PD/–). „Tab. i“ = Eintrag i der RAM-GPIO-Tabelle `0x200003a0` (12 Byte:
Port, Maske, Startpegel, Modus, Pull, Typ), initialisiert von `0x0800efa8`.

| Pin | vermutete Funktion | Steckverbinder/Bauteil | Konfiguration / Evidenz (Adresse/Datei) | Sicherheit | Prüfweg nach Backup |
|---|---|---|---|---|---|
| `PA0` | Hintergrundbeleuchtung Display EIN/AUS (alternativ LCD-CS) | `J1` (Display-FPC) | OUT PP PU, im LCD-Init auf 0 (`0x08009fe8`); `main` schaltet über `0x0800d480` erst 0 (`0x0802ad74`), nach der Initialisierung 1 (`0x0802ae58`) | mittel | ODR Bit 0 vor/nach Displaystart (V2); Durchgang `J1` |
| `PA1` | LCD RD (low-aktiv) | `J1` | OUT PP PU; Lesezyklus `0x0800d4b4`: PA1 0→1, danach `GPIOC_IDR` | mittel | MODER/ODR (V2) |
| `PA2` | LCD WR (low-aktiv) | `J1` | OUT PP PU; Schreibzyklus `0x0800d6a0`/`0x0800d714`: PA2 0→1 nach Daten auf `GPIOC_ODR` | mittel | wie oben |
| `PA4` | LCD RS/DC (0 = Befehl, 1 = Daten) | `J1` | `0x0800d6a0` setzt 0 (Befehl), `0x0800d714` setzt 1 (Daten); Befehle `0x11`/`0x29` bei `0x08019e16` | mittel | wie oben |
| `PC0–PC15` | LCD-Datenbus 16 Bit (8080) | `J1` | alle 16 Pins OUT PP PU (`0x08009fe8`), zum Lesen IN PU (`0x0800d4b4`); Literal `0x40020814` (ODR) | mittel | `GPIOC_MODER` = `0x55555555` erwartet (V2). Folge: `PC14/PC15` belegt → kein 32-kHz-LSE-Quarz |
| `PA3` | Touch resistiv: MOSI (Bitbang) | `J1`? | OUT PP PU (`0x0800fa48`); Bitbang `0x0800f9e8`, Befehle `0x90`/`0xD0`, 12-Bit-Ergebnis (`0x0800f970`) → XPT2046-artig; Text „Calibration failed“ | niedrig (Variante aktiv?) | ODR-Wechsel bei Berührung (V2) |
| `PB2` | Touch resistiv: CLK; zugleich **BOOT1** | `J1`? / Boot-Beschaltung | OUT PP PU (`0x0800fa48`), Takt in `0x0800f9e8` | niedrig | BOOT1-Pegel beim Reset ist nur per Messung prüfbar |
| `PA6` | Touch resistiv: MISO | `J1`? | IN PU (`0x0800fa48`), gelesen in `0x0800f9e8` (IDR Bit 6) | niedrig | IDR bei Berührung (V2) |
| `PH1` | Touch resistiv: CS (low-aktiv) | `J1`? | OUT PP PU, vor Transfer 0, danach 1 (`0x0800f98e`/`0x0800f9c0`). **Nur nutzbar, wenn HSE im Bypass läuft** (PH1 = OSC_OUT) | niedrig | `Y1` ansehen (2-poliger Quarz oder 4-poliger Oszillator?); `GPIOH_MODER` (V2) |
| `PD13` | Touch kapazitiv: SCL (Bitbang) | `J1`? | OUT PP PU (`0x0800a064`), Takt in `0x08010194–0x080103a0` | niedrig (Variante aktiv?) | `GPIOD_MODER` (V2); nur bei ≥ LQFP100 vorhanden |
| `PB15` | Touch kapazitiv: SDA (MODER-Umschaltung, IDR Bit 15) | `J1`? | OUT PP PU (`0x0800a064`); auch Tab. 10, dessen Wert `O+0x1380` nirgends geschrieben wird (Suche Thumb-Listing) | niedrig | wie oben |
| `PD11` | Touch kapazitiv: RST | `J1`? | Reset-Puls 0→1 (`0x0800a0c4`, `0x0800a5e4`); Register `0x00`/`0xA4` (FT6x36-artig) bzw. `0x8140` = „911“ (GT911) | niedrig | wie oben |
| `PA5` | Sensorbus Kammer 1: SCL | `SEN1` (Siebdruck `HUMADC1` ↔ Sensorplatine `SCL`) | OUT PP PU (`0x0800ca20`); Bitband `decode_gpio_bitband.py`; Kanal 0 → `0x08009594` → `0x0800f4a8` → `0x0800cbdc` | hoch (Firmware), mittel (Stecker) | Durchgang `SEN1`-Pin ↔ MCU-Seite; ODR-Takt beim Lesen (V2) |
| `PA15` | Sensorbus Kammer 1: SDA (Open-Drain) | `SEN1` (`HUMPWR1` ↔ `SDA`) | OUT **OD** ohne Pull (`0x0800ca20`), Richtung per MODER Bit 31:30 (`0x0800cbe8`), IDR Bit 15 | hoch / mittel | wie oben |
| `PA7` | Sensorbus Kammer 2: SCL | `SEN2` (`HUMADC2` ↔ `SCL`) | OUT PP PU (`0x0800ca20`), Bitband `0x4240029c` | hoch / mittel | wie oben |
| `PA8` | Sensorbus Kammer 2: SDA (Open-Drain) | `SEN2` (`HUMPWR2` ↔ `SDA`) | OUT OD ohne Pull, MODER Bit 17:16 (`0x0800ca74`), IDR Bit 8 | hoch / mittel | wie oben |
| `PA14` | Box-Schalter Kammer 1 (gesetztes Bit = Box fehlt) **und SWCLK** | `SEN1` `LIM3` ↔ `SWITCH`; Debug-Header `TCK` | Tab. 4: IN PU; `0x0802a6a0(0)`; Init `0x0800efa8` aus `main` `0x0802ad80` (vierter Aufruf nach Reset) | mittel (Funktion), hoch (Umschaltung auf GPIO) | Durchgang `LIM3` ↔ Header `TCK`; SWD-Verlust nach Start beobachten |
| `PA13` | Box-Schalter Kammer 2 **und SWDIO** | `SEN2` `LIM4`; Header `DIO` | Tab. 5: IN PU; `0x0802a6a0(1)` | mittel / hoch | Durchgang `LIM4` ↔ `DIO` |
| `PD2` | Eingang mit Pull-up, kein Leser gefunden | `LIM1`/`LIM2`? | Tab. 2: IN PU; `0x08026724` wird nur mit 4/5 aufgerufen | niedrig | IDR beim Betätigen von `LIM1`/`LIM2` (V2) |
| `PB7` | wie `PD2` | `LIM1`/`LIM2`? | Tab. 3: IN PU | niedrig | wie oben |
| `PB8` | Reglerausgang Kanal 0 → vermutlich Optotriac → Heizung Kammer 1 | `U4`/`U2` (MOC3063) → `U5`/`U3` → `OUT1`/`OUT2` | Tab. 0: OUT PP, Start 0; Wert `O+0x1384`, nur von der Skalierung `0x08026fe4`/`0x08027020` geschrieben; Vergleich `0x0801c8b8` | mittel | **nur ohne Netz:** ODR bei Trocknungsstart (V2); Durchgang `PB8`-Netz ↔ MOC-Pin 1/2 |
| `PB9` | Reglerausgang Kanal 1 → Heizung Kammer 2 | wie oben | Tab. 1; `O+0x1388`, Schreiber `0x080270d6`/`0x08027112` | mittel | wie oben |
| `PB12` | 100/70-%-Ausgang Kammer 1 (Start setzt 100 oder 70 je `S+0xd8`) → vermutlich Kammerlüfter | `FAN1`/`FAN2` (Q5/Q6/Q9–Q11) | Tab. 7: OUT PP PU; `O+0x1374` (`0x08029836` u. a.) | niedrig–mittel | welcher Lüfter läuft bei Start (V2, ohne Netz) |
| `PB14` | 100/70-%-Ausgang Kammer 2 → vermutlich Kammerlüfter | `FAN1`/`FAN2` | Tab. 9; `O+0x137c` (`0x080298ca` u. a.) | niedrig–mittel | wie oben |
| `PB13` | gemeinsamer Ausgang: 0 bei Start Kammer 1, 100 bei Stopp bzw. Solltemperatur erreicht, 60-s-Zyklen | `FAN3`, `LED` oder `EXT`? | Tab. 8; `O+0x1378` (`0x08029844`, `0x08029b30`, `0x0801d124`) | niedrig | wie oben |
| `PB10` | Ausgang ohne gefundenen Schreiber | `LED`/`EXT`/`FAN3`? | Tab. 6: OUT PP PU, Start 0 | niedrig | ODR über alle Betriebsarten (V2) |
| `PB3` | SPI3 SCK (AF6) | `U11` (SOIC-8, „…Q32…“) | `0x08019e34`: AF6; JTDO/SWO-Pin, für SWD irrelevant | hoch (Firmware), mittel (U11) | `GPIOB_AFRL` Nibble 3 = 6 (V2) |
| `PB4` | SPI3 MISO (AF6) | `U11` | wie oben; NJTRST-Pin | hoch / mittel | wie oben |
| `PB5` | SPI3 MOSI (AF6) | `U11` | wie oben | hoch / mittel | wie oben |
| `PB6` | SPI-Flash CS (GPIO, low-aktiv) | `U11` | OUT PP PU, Ruhe 1 (`0x08019e70`); Lesen `0x0800f590`, JEDEC-Vergleich `0xef4016` | hoch / mittel | Durchgang U11-Pin 1 |
| `PA9` | USART1 TX (AF7) | Header `TX`; evtl. auch `SCRN`/`UART`-Footprint | `0x08013614` (AF7), `0x0800a4cc`; IRQ 37 im Vektor; Baudrate `115200` bei `0x08027376`. Achtung: `0x08013614(0)` kann PA9 als GPIO schalten (Bedingung offen) | mittel | USB-UART-Adapter 115200 8N1 an `TX` (Meldung „UART%d init OK“?) |
| `PA10` | USART1 RX (AF7) | Header `RX` | wie oben; Empfang `0x0801b814` (`M105`) | mittel | wie oben |
| `PA11` | USB OTG FS D− (AF10) | USB-C | `0x08011fc8`: AF10, 100 MHz; IRQ 67 = OTG_FS; Kernbasis `0x50000000` (`0x08012612`) | hoch (Firmware), mittel (USB-C) | `GPIOA_AFRH` = A bei eingestecktem Stick (V2) |
| `PA12` | USB OTG FS D+ (AF10) | USB-C | wie oben | hoch / mittel | wie oben |
| `PH0`/`PH1` | HSE 25 MHz (`Y1`) | `Y1` | PLL M=25 (`0x0800f11a`); HSEBYP-Bit wird gesetzt (`0x0800f0e0`, `0x0800fb34`) → evtl. Oszillator statt Quarz | mittel | Bauform `Y1`; `RCC_CR` Bit 18 lesen |
| `NRST` | Reset | Header `RST`, Taster `RST1` | Foto | mittel | erfolgreiches „connect under reset“ |
| `BOOT0` | Bootmodus | Header `BOOT0` | Foto | mittel | BOOT0-Notweg (`backup_tools/README.md`) |

### Peripherie ohne eigene Pins

| Block | Befund | Evidenz | Sicherheit |
|---|---|---|---|
| TIM4 | Takt des 101-Stufen-Ausgangsvergleichs (Index 1 der Timertabelle, Vektor 46 = TIM4_IRQ) | `BEFUNDE.md`, `0x0800feb8` | mittel |
| TIM2, TIM1_UP/TIM10 | Interrupt-Handler vorhanden (IRQ 28, 25) | Vektortabelle `0x080080b0`, `0x080080a4` | niedrig (Zweck offen) |
| Timer-Ausgangspins | **keine** `GPIO_PinAFConfig`-Aufrufe für Timer-AFs (nur AF6, AF7, AF10) → kein Hardware-PWM | Aufrufstellen von `0x0800a5ac` | mittel |
| IWDG | Prescaler 6 (/256), Reload 2000 → ca. 16 s bei 32 kHz (LSI-Toleranz ~11–30 s); Start per Software, Nachladen `0x08027f3c` | `0x0801ab08`, `0x0800cd74–0x0800cdb8` | hoch |
| SysTick | 84000 → 1 ms bei 84 MHz | `BEFUNDE.md` | mittel |
| ADC | kein ADC-Basisliteral gefunden → ADC ungenutzt (Siebdruck `HUMADC`/`TMPADC` nur Altbenennung) | Literalsuche | mittel |
| I²C-Peripherie | ungenutzt; alle I²C-Busse per Bitbang | Literalsuche, Sensor-/Touchcode | mittel |
| FSMC | ungenutzt (kein `0x6xxxxxxx`/`0xA0000000`) | Literal- und Immediate-Suche | mittel |
| USART6 | nur in der Bibliothekstabelle `{USART1, USART6}` (`0x08010590`), keine Pin-Konfiguration | `0x08010590` | niedrig |
| EXTI9_5 | Handler `0x0800990c` löscht nur Pending-Bits; keine EXTI-/SYSCFG-Konfiguration gefunden | Vektor 39 | niedrig |
| DMA2 Stream 0 | Registerzugriffe `0x080096f8`, `0x08009838` (Zweck offen, evtl. Speicher-zu-Speicher) | Literal | niedrig |

### MCU-Indizien

* SYSCLK 84 MHz (PLL P=4), USB 48 MHz (Q=7) – typische F401-Einstellung.
  Ein F405/407 liefe meist mit 168 MHz (P=2).
* Display per GPIO statt FSMC, nur OTG-FS genutzt – beides passt zu Chips
  ohne FSMC/OTG-HS (F401/F411), schließt größere aber nicht aus.
* Initialer Stackpointer `0x2000ff80` → mindestens 64 KiB SRAM.
* Anwendung endet bei `0x08037800` → mindestens 256 KiB Flash.
* `PD11`/`PD13` würden ein ≥ 100-Pin-Gehäuse voraussetzen – aber nur, wenn
  die kapazitive Touch-Variante tatsächlich verdrahtet ist.
* Erwartung für `identify.sh`: DEV_ID `0x423` (F401xB/C) oder `0x433`
  (F401xD/E); bei `0x413` F405/407 bzw. GD32-Klon.

## Verifikationsplan (mit ST-Link)

Abkürzungen: **V-A** = Versorgung 3,3 V vom ST-Link (nur Backup), **V2** =
Variante B (12 V an der grünen Klemme, `3V3` frei). **Immer Netzstecker
gezogen** – ohne Netz sind die Triacs stromlos, ein eingeschalteter
Heizungsausgang bewirkt dann nur den Strom durch die Optotriac-LED.

### Grenzen

* `PA13`/`PA14` sind SWD **und** Box-Eingänge. Nach `0x0800efa8` (in `main`
  bei `0x0802ad80`, also kurz nach Reset) ist SWD unter der Originalfirmware
  weg. Deren GPIO-Funktion lässt sich daher **nicht** per SWD beobachten, nur
  per Durchgangsmessung oder später mit eigener Firmware (UART-Ausgabe).
* Ein geschlossener Box-Schalter zieht SWCLK/SWDIO über `LIM3`/`LIM4` nach
  GND. Bei SWD-Sitzungen Boxen abnehmen (Schalter offen) oder Sensorkabel ab.
* Der Bootloader (`0x08000000–0x08007FFF`) läuft vor der App; ob er
  `PA13`/`PA14` schon umschaltet, ist unbekannt (nach dem Backup analysierbar).
* Der IWDG läuft nach dem Start (~16 s). Vor jedem längeren Halt
  `mmw 0xE0042008 0x1800 0` (DBGMCU_APB1_FZ, Watchdog im Halt einfrieren).
* Lesen von Registern (`mdw`) ist bei laufendem Kern möglich und ändert
  nichts. Alle Schreibbefehle unten (`mww` auf RAM bzw. GPIO-BSRR) verändern
  das Verhalten der laufenden Firmware bis zum nächsten Reset, aber **nie**
  Flash oder Option Bytes. Sie gehören bewusst nicht in `backup_tools/`.

### Schritt 1 – beim Backup (V-A)

`identify.sh` liefert DEV_ID, Flashgröße → MCU-Familie. Danach
`analyze_dump.py`: stimmt die App mit der Payload überein, gelten alle
Adressen dieser Datei auch für das Gerät. Den Bootloader `bootloader.bin`
anschließend auf GPIO-/RCC-Zugriffe untersuchen (gleiche Methode wie hier).

### Schritt 2 – Zustand vor dem Umschalten (V2)

OpenOCD manuell starten (gleiche Konfiguration wie `backup_tools`, Telnet
für interaktive Befehle):

```sh
cd hardware/backup_tools
openocd -s . -f interface/stlink.cfg -c "transport select hla_swd" \
  -c "set E1_SPEED 480" -f e1_readonly.cfg -f e1_procs.tcl \
  -c "bindto 127.0.0.1" -c "telnet_port 4142" -c init
# zweites Terminal: telnet 127.0.0.1 4142   (bzw. nc 127.0.0.1 4142)
```

Hinweis: `telnet_port` nach dem `-f e1_readonly.cfg` setzen, das dort
deaktivierte Telnet wird dadurch wieder eingeschaltet. Port 4142 statt des
OpenOCD-Standards 4444 (Portblock des Projekts 4140: Telnet 4142, GDB 4143). In der Telnet-Sitzung:

```
reset halt
mmw 0xE0042008 0x1800 0
bp 0x0802ad80 2 hw        ;# Aufruf der GPIO-Tabellen-Init in main
resume
# nach ~1 s:  halt  (bzw. Halt am Breakpoint abwarten)
```

Wird der Breakpoint erreicht: SWD überlebt den Bootloader. Jetzt den
Registerabzug unten ausführen (Zustand nach Takt- und UART/Backlight-Init).

### Schritt 3 – Firmware mit erhaltenem SWD laufen lassen (V2, RAM-Eingriff)

Am Breakpoint `0x0800efa8` (Beginn der Tabellen-Init) die Pinmasken der
Tabelleneinträge 4/5 **im RAM** auf 0 setzen. `GPIO_Init` ändert dann
`PA13`/`PA14` nicht, SWD bleibt erhalten; die Box-Abfrage liest Maske 0 und
meldet „Box vorhanden“ → **Box-Verriegelung ist damit aus, daher nur ohne
Netz.** Ein Reset stellt alles wieder her.

```
reset halt
mmw 0xE0042008 0x1800 0
bp 0x0800efa8 2 hw
resume
# Halt am Breakpoint abwarten, dann:
mdw 0x200003d0 6          ;# erwartet: 40020000 00004000 … 40020000 00002000 …
mww 0x200003d4 0          ;# Tab. 4 (PA14) Maske 0
mww 0x200003e0 0          ;# Tab. 5 (PA13) Maske 0
rbp 0x0800efa8
resume
```

Danach läuft die Originalfirmware mit Display. Registerabzug (auch ohne
Halt möglich):

```
foreach {n b} {A 0x40020000 B 0x40020400 C 0x40020800 D 0x40020C00 E 0x40021000 H 0x40021C00} {
  set r [e1.cpu read_memory $b 32 10]
  echo [format "GPIO%s MODER=%08x OTYPER=%08x OSPEEDR=%08x PUPDR=%08x IDR=%08x ODR=%08x AFRL=%08x AFRH=%08x" \
    $n [lindex $r 0] [lindex $r 1] [lindex $r 2] [lindex $r 3] [lindex $r 4] [lindex $r 5] [lindex $r 8] [lindex $r 9]]
}
mdw 0x40023830 1 ; mdw 0x40023834 1 ; mdw 0x40023840 1 ; mdw 0x40023844 1   ;# RCC AHB1/AHB2/APB1/APB2 ENR
mdw 0x40023800 3                                                             ;# RCC CR, PLLCFGR, CFGR
mdw 0x40011008 1                                                             ;# USART1 BRR
```

Erwartung laut Firmware (MODER-Feld je Pin: 00 IN, 01 OUT, 10 AF):

| Port | Erwartung |
|---|---|
| GPIOA | PA0/1/2/4 = 01, PA5/PA7 = 01, PA8/PA15 = 01 (Ruhe, OD), PA9/PA10 = 10 (AFRH 7), PA11/PA12 = 10 (AFRH A, falls USB aktiv), PA13/PA14 = 10 (SWD, dank Eingriff), PA3 = 01 und PA6 = 00 (falls resistiver Touch) |
| GPIOB | PB2 = 01 (resistiver Touch), PB3/4/5 = 10 (AFRL 6), PB6 = 01, PB7 = 00, PB8/PB9/PB10/PB12–PB15 = 01 |
| GPIOC | `MODER = 0x55555555` (Datenbus) |
| GPIOD | PD2 = 00; PD11/PD13 = 01 nur bei kapazitivem Touch |
| GPIOH | PH1 = 01 nur bei resistivem Touch und HSE-Bypass |
| RCC | `PLLCFGR` mit M=25, N=336, P=4, Q=7; `CR` Bit 18 (HSEBYP) zeigt Quarz/Oszillator |

### Schritt 4 – Zuordnungen beobachten (V2, weiter mit Schritt 3)

* **Ausgänge:** Lüfter angeschlossen lassen, in der Bedienoberfläche eine
  Trocknung starten und `mdw 0x40020414` (GPIOB ODR) mehrfach lesen. Bits
  8/9/12/13/14 mit laufenden Lüftern vergleichen. Optional bei angehaltener
  Firmware einzeln setzen/löschen über BSRR, z. B. `mww 0x40020418 0x00001000`
  (PB12 an) und `mww 0x40020418 0x10000000` (PB12 aus) – **nur ohne Netz**.
* **Sensoren:** Sensorplatine stecken (Box abgenommen), `mdw 0x40020010`
  (GPIOA IDR) wiederholt lesen; Bits 15 bzw. 8 sollten während der Abfrage
  wechseln. Zuordnung `SEN1`↔Kanal 0 über Abziehen eines Kabels prüfen
  (Anzeige der Kammer fällt auf Extremwert, siehe `sensor_fault_qemu`).
* **Touch:** beim Berühren ODR von `GPIOH`/`GPIOB` (resistiv) bzw. `GPIOD`
  (kapazitiv) beobachten.
* **USB:** Stick einstecken, `GPIOA_MODER`/`AFRH` erneut lesen.
* **UART:** USB-UART-Adapter (3,3 V) an Header `TX`/`RX`/`GND`, 115200 8N1,
  Startmeldungen mitschneiden; unabhängig von SWD.
* **LIM1/LIM2:** Schalter an `LIM1`/`LIM2` betätigen (falls vorhanden) und
  `PD2` (GPIOD IDR Bit 2) bzw. `PB7` (GPIOB IDR Bit 7) lesen.

### Schritt 5 – Durchgangsmessung (Multimeter, stromlos)

`LIM3`↔`TCK`, `LIM4`↔`DIO`; `SEN1`: `HUMADC1`/`HUMPWR1` ↔ Sensorplatine
`SCL`/`SDA`; `TMPADC1` ↔ `VCC` (Versorgung der Sensorplatine – woher?);
`PB8`/`PB9`-Netz ↔ MOC3063 `U4`/`U2` Pin 2 (Kathode) bzw. Vorwiderstand;
`FAN1…3`/`LED`/`EXT` ↔ Gate der zugehörigen Transistoren; `U11` Pin 1/2/5/6 ↔
MCU-Seite (nur über Vias erreichbar).
Nach Reset und während des Bootloaders (~1,2 s) sind `PB8`/`PB9` hochohmig:
prüfen, ob die MOC3063-Ansteuerung dann sicher aus ist (Pull-down bzw.
Vorwiderstand gegen GND, kein Pull-up).

## Offene Punkte

* ~~Touch-Variante, Y1~~ (2026-11-17 am Gerät): Y1 = Quarz (Bootloader
  RCC_CR 0x03038a83, HSEBYP 0), XPT2046 resistiv mit CS fest auf GND
  (TEMP0 ≈ 740 ohne CS-Steuerung); kapazitiv (PD13/PB15/PD11): keine Antwort.
* 2026-11-17 am Gerät (Diagnose-Seite, 1 = an): `PB12` Lüfter Kammer 1,
  `PB14` Lüfter Kammer 2, `PB13` Lüfter am Kühlkörper (laut Nutzer „des
  Chips“). `PB10`: keine Reaktion; auf der Platine ist ein Lüfter-Steckplatz
  unbestückt (vermutlich dorthin).
* Zuordnung `PB10` zu `LED`/`EXT`; Polarität
  aller Ausgänge (Start-Pegel 0 = aus angenommen, nicht belegt).
* Welcher Heizkanal `OUT1` bzw. `OUT2` ist.
* `SCRN`-Stecker und 4-poliger `UART`-Footprint: dieselbe USART1 oder unbelegt?
* Versorgung der Sensorplatine (`TMPADC`-Netz als VCC?).
* Ob der Bootloader eigene Pins nutzt oder SWD schon abschaltet. Der
  Referenz-Bootloader nutzt `PH1` als GPIO (Bitband `0x42438284`: vor dem
  Sprung und bei Updatefehlern 1) – spricht dafür, dass `PH1` als GPIO
  verfügbar ist (HSE-Bypass oder kein Quarz); Rolle (Touch-CS?) offen.
* Der Ghidra-Pseudocode wurde für diese Tabelle nicht verwendet; alle
  Angaben stammen aus dem Thumb-Listing (objdump) und dem RAM-Initialblock.

## Arbeitsstand

* 2026-11-15: Gerüst angelegt.
* 2026-11-15: Backup-Werkzeug fertig, Firmwarebefunde gesammelt.
* 2026-11-15: Lücken per Thumb-Listing geschlossen: Konfigurationsbytes der
  GPIO-Tabelle (`0x0800efa8` → `GPIO_Init`), LCD-Bus, Sensor-GPIO-Init,
  SPI3, USART1, USB-OTG-FS, Touch-Varianten, Takt, IWDG, Reihenfolge in
  `main`. Belege in `analysis/pinbelegung/pin_init_asm.txt` (Export-Skript
  mit Hash-Prüfung, in `test_all.sh` per `cmp` geprüft).
* Fertig als Hypothesensammlung; Bestätigung erst mit Backup (IDCODE,
  Bootloader) und Verifikationsplan oben.
