/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef E1_BOOT_ANZEIGE_H
#define E1_BOOT_ANZEIGE_H

/*
 * Schlichte Anzeige des Bootloaders: eigene 5×7-Pixelschrift (Großbuchstaben,
 * Ziffern, wenige Zeichen; Kleinbuchstaben werden groß dargestellt),
 * Rechtecke und ein Fortschrittsbalken. Keine Bilder, kein LVGL.
 */
#include <stdint.h>

#define BA_SCHWARZ 0x0000u
#define BA_WEISS 0xFFFFu
#define BA_GRAU 0x7BEFu
#define BA_ROT 0xF800u
#define BA_GRUEN 0x07E0u
#define BA_GELB 0xFFE0u

void ba_init(void);
void ba_rechteck(uint16_t x, uint16_t y, uint16_t b, uint16_t h, uint16_t farbe);
/* Text ab (x, y), Vergrößerung s (1 Zeichen = 6s × 8s Pixel). */
void ba_text(uint16_t x, uint16_t y, unsigned s, uint16_t farbe, const char *t);
/* Text waagerecht zentriert */
void ba_text_mitte(uint16_t y, unsigned s, uint16_t farbe, const char *t);
/* Zeile (Höhe 8s) löschen und Text zentriert schreiben */
void ba_zeile(uint16_t y, unsigned s, uint16_t farbe, const char *t);
/* Fortschrittsbalken 0..100 % */
void ba_fortschritt(unsigned prozent);

#endif
