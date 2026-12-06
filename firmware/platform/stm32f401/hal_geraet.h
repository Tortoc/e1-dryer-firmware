/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef E1_HAL_GERAET_H
#define E1_HAL_GERAET_H

/* Geräteseitige Ergänzungen zu e1_hal.h (nur E1). */
#include <stdbool.h>

#include "e1/lcd_ili.h"

/* Pins, Timer, SPI-Flash, Display (inkl. ID-Erkennung), Touch, Sensoren.
 * Danach sind Heizung und Lüfter aus. */
void e1_hal_geraet_init(void);
/* LVGL-Display (RGB565, Teilpuffer) und Touch-Eingabe anlegen; nach lv_init. */
void e1_hal_anzeige_init(void);
/* Hintergrundlicht (PA0); erst nach dem ersten gezeichneten Bild einschalten. */
/* Unabhängigen Watchdog starten (2 s nominal); vor der Hauptschleife. */
void e1_hal_watchdog_starten(void);

e1_lcd_typ_t e1_hal_lcd_typ(void);
bool e1_hal_touch_vorhanden(void);
bool e1_hal_flash_vorhanden(void);

#endif
