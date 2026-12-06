/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef E1_LCD_GERAET_H
#define E1_LCD_GERAET_H

/*
 * Display des E1 am 8080-Bus (16 Bit): Daten PC0–PC15, RD PA1, WR PA2,
 * RS PA4, Hintergrundlicht PA0. Gemeinsam für Firmware und Bootloader.
 * Braucht e1_plattform_init (SysTick für Wartezeiten).
 */
#include <stdbool.h>
#include <stdint.h>

#include "e1/lcd_ili.h"

/* Pins einrichten (Licht aus), ID lesen, Startsequenz senden. */
void e1_lcd_geraet_init(void);
e1_lcd_typ_t e1_lcd_geraet_typ(void);
uint16_t e1_lcd_geraet_id(void);
const e1_lcd_bus_t *e1_lcd_geraet_bus(void);
/* Nach e1_lcd_fenster(): n Pixel (RGB565) aus p bzw. n-mal farbe. */
void e1_lcd_geraet_pixel(const uint16_t *p, uint32_t n);
void e1_lcd_geraet_fuellen(uint16_t farbe, uint32_t n);
void e1_lcd_geraet_licht(bool an);

#endif
