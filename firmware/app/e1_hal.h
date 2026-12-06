/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef E1_HAL_H
#define E1_HAL_H

/*
 * Hardware-Schnittstelle der Anwendung. Zwei Umsetzungen:
 *  - platform/stm32f401/hal_geraet.c (E1)
 *  - sim/hal_sim.c (PC: Ersatzkammer, SDL bzw. kopflos)
 * Kammer-Index k: 0 = Box 1, 1 = Box 2.
 */
#include <stdbool.h>
#include <stdint.h>

#include "e1/kennblock.h"
#include "e1/touch_kal.h"

uint32_t e1_hal_millis(void);

/* Sensor: Messung auslösen; nach ≥ 20 ms Ergebnis abholen (4 Rohbytes). */
bool e1_hal_sensor_ausloesen(unsigned k);
bool e1_hal_sensor_abholen(unsigned k, uint8_t roh[4]);

/* Box-Schalter: true = Box steht auf dem Sockel. */
bool e1_hal_box(unsigned k);

/* Ausgänge. Die Heizung schaltet die HAL selbst ab, wenn länger als 1 s
 * kein neuer Wert kommt. */
void e1_hal_heizung(unsigned k, uint16_t promille);
void e1_hal_luefter(unsigned k, uint8_t prozent);

void e1_hal_watchdog(void);

/* Hintergrundlicht des Displays */
void e1_hal_hintergrundlicht(bool an);

/* Diagnose: Ausgänge unbekannter Funktion (0 = PB10, 1 = PB13) und eine
 * Textzeile mit Hardwaredaten (Takt, Chip, Display, SPI-Flash, Touch). */
void e1_hal_sonderausgang(unsigned nr, bool an);
/* Eigener E1-Bootloader installiert (Kennblock bei 0x08000200)? Er sucht
 * E1_FW.BIN auf dem USB-Stick, der Chitu-Bootloader update.GZH. */
bool e1_hal_eigener_bootloader(void);
/* Dieses Abbild im Flash gegen seinen Kennblock prüfen (CRC-32 über das
 * ganze Abbild, ~0,15 s). Damit prüft das WLAN-Modul nach dem Installieren,
 * statt den Flash über den ROM-Bootloader zurückzulesen. */
e1_kb_ergebnis_t e1_hal_bild_pruefen(e1_kennblock_t *kb);
/* Heizung aus und Neustart (Bootloader prüft dann den USB-Stick). */
void e1_hal_neustart(void);
void e1_hal_diagnose(char *puffer, unsigned groesse);

/* Serielle Konsole (Debug-Header, 115200 8N1): empfangenes Zeichen, -1
 * (nichts da) oder E1_HAL_KONSOLE_FEHLER (vor dem nächsten Zeichen gingen
 * Zeichen verloren: Überlauf, Rahmen- oder Störungsfehler); Text senden
 * ("\n" wird zu CR LF). */
#define E1_HAL_KONSOLE_FEHLER (-2)
int e1_hal_konsole_lesen(void);
void e1_hal_konsole_schreiben(const char *text);

/* Externer SPI-Flash (Einstellungen) */
bool e1_hal_flash_lesen(uint32_t adr, uint8_t *ziel, uint32_t n);
bool e1_hal_flash_schreiben(uint32_t adr, const uint8_t *quelle, uint32_t n);
bool e1_hal_flash_loeschen(uint32_t sektor_adr);
/* Sprachressourcen: eigener Bereich; kein Löschen unbekannter Daten. */
bool e1_hal_sprachflash_lesen(uint32_t adr, uint8_t *ziel, uint32_t n);
bool e1_hal_sprachflash_schreiben(uint32_t adr, const uint8_t *quelle, uint32_t n);
bool e1_hal_sprachflash_loeschen(uint32_t sektor_adr);

/* Touch: Kalibrierung für die LVGL-Eingabe, Rohwerte für die Kalibrierung. */
void e1_hal_touch_kalibrierung(const e1_touch_kal_t *k);
bool e1_hal_touch_roh(uint16_t *x, uint16_t *y);
bool e1_hal_touch_kalibrierung_noetig(void);

#endif
