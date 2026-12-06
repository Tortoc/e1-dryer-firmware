/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef E1_STM32_H
#define E1_STM32_H

/*
 * Firmware-Update des E1 nur über UART (Nutzerentscheidung 2026-11-17):
 * ROM-Bootloader des STM32 (AN3155) über dieselbe USART1 wie die Konsole,
 * dazu BOOT0 (Header-Pin 5) und NRST (Header-Pin 1) vom ESP.
 *
 *   Firmware   e1_firmware.bin (für 0x08008000) hochladen → „Installieren“:
 *              nur die Anwendungssektoren ab 0x08008000 werden gelöscht und
 *              beschrieben, der Chitu-Bootloader bleibt.
 *   Backup     kompletten Flash (512 KiB) lesen und herunterladen.
 *   Wiederherstellen  Backup (gelesen oder hochgeladen) komplett zurück-
 *              schreiben, z. B. die Originalfirmware.
 *   Bootloader eigenen Bootloader (firmware/boot, mit Kennblock) in Sektor
 *              0–1 schreiben; ersetzt den Chitu-Bootloader.
 *
 * Ablauf jeweils: Konsole pausieren → UART 8E1 → BOOT0 = 1, NRST-Puls →
 * Sync, Get, Get ID (muss 0x433 sein) → löschen/schreiben/lesen mit
 * vollständigem Vergleich → BOOT0 = 0, NRST-Puls → Konsole wieder 8N1.
 * Ohne Konsolenverbindung (kaputte Firmware) bleibt das Update möglich.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "cJSON.h"

typedef enum { E1_DATEI_FIRMWARE, E1_DATEI_BACKUP, E1_DATEI_BOOTLOADER } e1_datei_t;

void e1_stm32_start(void);

/* Hochladen in Stücken (Größe vorab bekannt); ende: NULL oder Fehlertext. */
const char *e1_stm32_datei_beginnen(e1_datei_t art, size_t groesse);
bool e1_stm32_datei_daten(const uint8_t *d, size_t n);
const char *e1_stm32_datei_ende(void);

/* Liest das Backup zum Herunterladen (NULL, wenn keins vorhanden). */
bool e1_stm32_backup_lesen(size_t pos, uint8_t *d, size_t n);
size_t e1_stm32_backup_groesse(void);

/* true, solange ein Auftrag den STM32 im ROM-Bootloader hält. */
bool e1_stm32_aktiv(void);

/* Aufträge (asynchron); NULL oder Grund der Ablehnung. */
const char *e1_stm32_installieren(void);
const char *e1_stm32_backup_erstellen(void);
const char *e1_stm32_wiederherstellen(void);
/* Eigenen Bootloader (e1_bootloader.bin, ≤ 32 KiB) nach 0x08000000. */
const char *e1_stm32_bootloader_installieren(void);

/* {"aktiv":bool,"aktion":…,"schritt":…,"prozent":n,"fehler":bool,
 *  "firmware":Byte,"backup":Byte,"e1_version":…} */
void e1_stm32_status_json(cJSON *ziel);

#endif
