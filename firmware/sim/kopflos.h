/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef E1_KOPFLOS_H
#define E1_KOPFLOS_H

#include <stdint.h>

#include "lvgl.h"

/* LVGL-Display ohne Fenster (480×320, RGB565) für Tests und Bildschirmfotos. */
lv_display_t *e1_kopflos_init(void);
/* Zeit vorrücken und LVGL-Timer ausführen. */
void e1_kopflos_zeit(uint32_t ms);
/* Gesamten Bildschirm neu zeichnen. */
void e1_kopflos_zeichnen(void);
/* Bild als PPM (P6) speichern; 0 bei Erfolg. */
int e1_kopflos_ppm(const char *pfad);

#endif
