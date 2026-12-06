/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "e1/lcd_ili.h"

#include <stddef.h>

/* MADCTL (0x36), Bits laut Datenblatt (ILI9488/ILI9486/ST7796 gleich) */
#define MADCTL_MY 0x80u  /* Zeilenadressen umkehren */
#define MADCTL_MX 0x40u  /* Spaltenadressen umkehren */
#define MADCTL_MV 0x20u  /* Zeilen/Spalten tauschen: Querformat */
#define MADCTL_BGR 0x08u /* Panel mit BGR-Farbfilter */

/* COLMOD (0x3A): DPI und DBI je 16 Bit/Pixel (RGB565) */
#define COLMOD_16BIT 0x55u

typedef struct {
  uint8_t befehl;
  uint8_t anzahl;
  uint8_t pause_ms;
  uint8_t daten[1];
} schritt_t;

/*
 * Eigene Minimalsequenz nach den Datenblättern, für alle drei Controller
 * gleich: Nach dem Software-Reset gelten die Werksvorgaben für Spannungen,
 * VCOM, Bildrate, Inversion und Gamma; gesetzt wird nur, was Bus und
 * Einbaulage verlangen. Ausrichtung: Querformat in der Einbaulage des E1
 * (MY|MX|MV, am ILI9488 bestätigt), Panel mit BGR-Filter.
 */
static const schritt_t ablauf_alle[] = {
    {0x11, 0, 120, {0}}, /* Sleep Out; Datenblatt: 120 ms bis stabil */
    {0x3A, 1, 0, {COLMOD_16BIT}},
    {0x36, 1, 0, {MADCTL_MY | MADCTL_MX | MADCTL_MV | MADCTL_BGR}},
    {0x13, 0, 0, {0}},  /* Normal Display Mode */
    {0x29, 0, 20, {0}}, /* Display On */
};

e1_lcd_typ_t e1_lcd_erkennen(const e1_lcd_bus_t *b, uint16_t *id) {
  b->befehl(b->ctx, 0xD3);
  (void)b->lesen(b->ctx); /* Dummy */
  (void)b->lesen(b->ctx);
  const uint16_t hi = (uint16_t)(b->lesen(b->ctx) & 0xFFu);
  const uint16_t lo = (uint16_t)(b->lesen(b->ctx) & 0xFFu);
  const uint16_t gelesen = (uint16_t)((hi << 8) | lo);
  if (id) *id = gelesen;
  switch (gelesen) {
    case 0x9488: return E1_LCD_ILI9488;
    case 0x7796: return E1_LCD_ST7796;
    case 0x9486: return E1_LCD_ILI9486;
    default: return E1_LCD_UNBEKANNT;
  }
}

static void ablauf(const e1_lcd_bus_t *b, const schritt_t *s, size_t n) {
  for (size_t i = 0; i < n; ++i) {
    b->befehl(b->ctx, s[i].befehl);
    for (unsigned d = 0; d < s[i].anzahl; ++d) b->daten(b->ctx, s[i].daten[d]);
    if (s[i].pause_ms) b->warten_ms(b->ctx, s[i].pause_ms);
  }
}

void e1_lcd_init(const e1_lcd_bus_t *b, e1_lcd_typ_t typ) {
  (void)typ; /* gleiche Sequenz für alle erkannten Controller */
  b->befehl(b->ctx, 0x01); /* Software-Reset; Datenblatt: 120 ms bis Sleep Out */
  b->warten_ms(b->ctx, 120);
  ablauf(b, ablauf_alle, sizeof ablauf_alle / sizeof ablauf_alle[0]);
}

void e1_lcd_fenster(const e1_lcd_bus_t *b, uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1) {
  b->befehl(b->ctx, 0x2A);
  b->daten(b->ctx, (uint16_t)(x0 >> 8));
  b->daten(b->ctx, (uint16_t)(x0 & 0xFFu));
  b->daten(b->ctx, (uint16_t)(x1 >> 8));
  b->daten(b->ctx, (uint16_t)(x1 & 0xFFu));
  b->befehl(b->ctx, 0x2B);
  b->daten(b->ctx, (uint16_t)(y0 >> 8));
  b->daten(b->ctx, (uint16_t)(y0 & 0xFFu));
  b->daten(b->ctx, (uint16_t)(y1 >> 8));
  b->daten(b->ctx, (uint16_t)(y1 & 0xFFu));
  b->befehl(b->ctx, 0x2C);
}

const char *e1_lcd_name(e1_lcd_typ_t typ) {
  switch (typ) {
    case E1_LCD_ILI9488: return "ILI9488";
    case E1_LCD_ST7796: return "ST7796";
    case E1_LCD_ILI9486: return "ILI9486";
    case E1_LCD_UNBEKANNT:
    default: return "unbekannt";
  }
}
