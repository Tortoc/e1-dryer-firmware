/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef E1_PLATTFORM_H
#define E1_PLATTFORM_H

#include <stdbool.h>
#include <stdint.h>

/*
 * Plattformschicht für den E1 (vermutlich STM32F401, siehe
 * hardware/PINBELEGUNG.md). Alle Pinbelegungen hier sind aus der Analyse
 * abgeleitet und noch nicht am Gerät gemessen.
 *
 * Bewusst NICHT angefasst (Entwicklungsphase): PA13/PA14 sind SWD und
 * zugleich die Box-Schalter. Solange sie SWD bleiben, ist der Debugger nutzbar.
 */

typedef enum {
  E1_TAKT_HSE_QUARZ = 0, /* 25 MHz Quarz, PLL -> 84 MHz */
  E1_TAKT_HSE_BYPASS,    /* 25 MHz Oszillator, PLL -> 84 MHz */
  E1_TAKT_HSI_PLL,       /* interner RC, PLL -> 84 MHz (USB ungenau) */
  E1_TAKT_HSI_ROH        /* PLL ausgefallen: 16 MHz intern */
} e1_taktquelle_t;

/* Heizungsausgänge PB8/PB9 als Ausgang, Pegel 0 (= aus wie beim Original
 * nach dem Start). Darf jederzeit aufgerufen werden, auch aus Fault-Handlern. */
void e1_heizung_sicher_aus(void);

/* Sicherer Zustand, Takt, SysTick (1 ms) und Debugausgabe. */
void e1_plattform_init(void);

e1_taktquelle_t e1_taktquelle(void);
const char *e1_taktquelle_name(e1_taktquelle_t q);
uint32_t e1_millis(void);
/* Aktives Warten (DWT-Zykluszähler), für Bitbang-Protokolle. */
void e1_warten_us(uint32_t us);

/* Chipdaten (vom Prozessor selbst gelesen). */
uint32_t e1_chip_idcode(void);       /* DBGMCU_IDCODE: REV_ID<<16 | DEV_ID */
uint32_t e1_chip_flash_kib(void);    /* Flash-Größe laut Gerät, 0 = unbekannter Chip */
void e1_chip_uid(uint32_t uid[3]);

#endif
