/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef E1_LCD_ILI_H
#define E1_LCD_ILI_H

#include <stdint.h>

/*
 * Display-Controller 480×320 am 16-Bit-8080-Bus (ILI9488, ST7796, ILI9486;
 * Erkennung über Read ID4 0xD3). Eigene Startsequenz nach den Datenblättern:
 * Software-Reset, Sleep Out, RGB565, Querformat, Display On; sonst
 * Werksvorgaben. Am Gerät geprüft werden kann nur der ILI9488.
 */
typedef enum {
  E1_LCD_UNBEKANNT = 0,
  E1_LCD_ILI9488,
  E1_LCD_ST7796,
  E1_LCD_ILI9486
} e1_lcd_typ_t;

typedef struct {
  void (*befehl)(void *ctx, uint8_t befehl);
  void (*daten)(void *ctx, uint16_t wert);
  uint16_t (*lesen)(void *ctx);
  void (*warten_ms)(void *ctx, uint32_t ms);
  void *ctx;
} e1_lcd_bus_t;

#define E1_LCD_BREITE 480u
#define E1_LCD_HOEHE 320u

/* Liest die ID (Befehl 0xD3) und ordnet sie zu. */
e1_lcd_typ_t e1_lcd_erkennen(const e1_lcd_bus_t *b, uint16_t *id);
/* Startsequenz (für alle Typen gleich, auch für unbekannte). */
void e1_lcd_init(const e1_lcd_bus_t *b, e1_lcd_typ_t typ);
/* Schreibfenster setzen und Speicher-Schreiben (0x2C) beginnen. */
void e1_lcd_fenster(const e1_lcd_bus_t *b, uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1);
const char *e1_lcd_name(e1_lcd_typ_t typ);

#endif
