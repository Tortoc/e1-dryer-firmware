/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "e1/xpt2046.h"

#define BEFEHL_X 0xD0u
#define BEFEHL_Y 0x90u
#define BEFEHL_Z1 0xB0u
#define PROBEN 4u

uint16_t e1_xpt_messen(const e1_xpt_bus_t *b, uint8_t befehl) {
  for (unsigned i = 0; i < 8u; ++i) {
    b->mosi(b->ctx, (befehl & (0x80u >> i)) != 0u);
    b->warten(b->ctx);
    b->clk(b->ctx, true);
    b->warten(b->ctx);
    b->clk(b->ctx, false);
  }
  b->mosi(b->ctx, false);
  uint16_t v = 0;
  for (unsigned i = 0; i < 16u; ++i) {
    b->warten(b->ctx);
    b->clk(b->ctx, true);
    b->warten(b->ctx);
    v = (uint16_t)(((unsigned)v << 1) | (b->miso(b->ctx) ? 1u : 0u));
    b->clk(b->ctx, false);
  }
  return (uint16_t)((v >> 3) & 0x0FFFu); /* Busy-Bit, 12 Datenbits, 3 Nullen */
}

static bool mittel(const uint16_t p[PROBEN], uint16_t *ergebnis) {
  uint16_t lo = p[0], hi = p[0];
  uint32_t summe = 0;
  for (unsigned i = 0; i < PROBEN; ++i) {
    if (p[i] < lo) lo = p[i];
    if (p[i] > hi) hi = p[i];
    summe += p[i];
  }
  if ((int32_t)hi - (int32_t)lo > E1_XPT_STREUUNG_MAX) return false;
  *ergebnis = (uint16_t)(summe / PROBEN);
  return true;
}

bool e1_xpt_lesen(const e1_xpt_bus_t *b, uint16_t *x, uint16_t *y) {
  b->cs(b->ctx, false);
  const uint16_t z1 = e1_xpt_messen(b, BEFEHL_Z1);
  /* 0xFFF: MISO dauerhaft 1 (kein/anderer Controller) -> nie „gedrückt“ */
  bool ok = z1 >= E1_XPT_DRUCK_MIN && z1 < 0x0FFFu;
  uint16_t px[PROBEN], py[PROBEN];
  if (ok) {
    for (unsigned i = 0; i < PROBEN; ++i) {
      px[i] = e1_xpt_messen(b, BEFEHL_X);
      py[i] = e1_xpt_messen(b, BEFEHL_Y);
    }
    /* nach den Proben erneut Druck prüfen: Loslassen während der Messung */
    const uint16_t z1b = e1_xpt_messen(b, BEFEHL_Z1);
    ok = z1b >= E1_XPT_DRUCK_MIN && z1b < 0x0FFFu && mittel(px, x) && mittel(py, y) &&
         *x > 0u && *x < 0x0FFFu && *y > 0u && *y < 0x0FFFu;
  }
  b->cs(b->ctx, true);
  return ok;
}
