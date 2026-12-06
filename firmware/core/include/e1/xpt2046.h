/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef E1_XPT2046_H
#define E1_XPT2046_H

#include <stdbool.h>
#include <stdint.h>

/*
 * Resistiver Touch-Controller XPT2046/ADS7843 per Software-SPI (Mode 0),
 * wie im Original (Befehle 0x90/0xD0, 12-Bit-Ergebnis).
 */
typedef struct {
  void (*cs)(void *ctx, bool hoch);
  void (*clk)(void *ctx, bool hoch);
  void (*mosi)(void *ctx, bool hoch);
  bool (*miso)(void *ctx);
  void (*warten)(void *ctx);
  void *ctx;
} e1_xpt_bus_t;

#define E1_XPT_DRUCK_MIN 80u   /* Z1 darunter: nicht berührt */
#define E1_XPT_STREUUNG_MAX 60 /* größere Streuung der Proben: verwerfen */

uint16_t e1_xpt_messen(const e1_xpt_bus_t *b, uint8_t befehl);
/* true und gemittelte Rohwerte (0..4095), wenn sicher berührt. */
bool e1_xpt_lesen(const e1_xpt_bus_t *b, uint16_t *x, uint16_t *y);

#endif
