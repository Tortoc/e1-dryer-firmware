/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef E1_FLASH_INTERN_H
#define E1_FLASH_INTERN_H

/* Interner Flash des STM32F401 (Sektoren 16/16/16/16/64/128… KiB).
 * Schreibt bewusst nur ab E1_FLASH_GESCHUETZT_BIS (Standard 0x08008000,
 * Anwendung) – Sektor 0–1 mit dem Bootloader sind gesperrt; nur das
 * Installationsprogramm hebt die Sperre auf. 32-Bit-Zugriffe. */
#include <stdbool.h>
#include <stdint.h>

/* Alle Sektoren löschen, die [adresse, adresse+laenge) berühren. */
bool e1_flash_loeschen(uint32_t adresse, uint32_t laenge);
/* n Byte (Vielfaches von 4, adresse 4-Byte-ausgerichtet) schreiben. */
bool e1_flash_schreiben(uint32_t adresse, const uint8_t *d, uint32_t n);
void e1_flash_sperren(void);

#endif
