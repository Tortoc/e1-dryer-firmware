/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "e1/i2c_soft.h"

static void halb(const e1_i2c_t *b) { b->warten(b->ctx); }

void e1_i2c_start(const e1_i2c_t *b) {
  b->sda(b->ctx, true);
  halb(b);
  b->scl(b->ctx, true);
  halb(b);
  b->sda(b->ctx, false);
  halb(b);
  b->scl(b->ctx, false);
  halb(b);
}

void e1_i2c_stop(const e1_i2c_t *b) {
  b->sda(b->ctx, false);
  halb(b);
  b->scl(b->ctx, true);
  halb(b);
  b->sda(b->ctx, true);
  halb(b);
}

bool e1_i2c_schreiben(const e1_i2c_t *b, uint8_t wert) {
  for (unsigned i = 0; i < 8u; ++i) {
    b->sda(b->ctx, (wert & (0x80u >> i)) != 0u);
    halb(b);
    b->scl(b->ctx, true);
    halb(b);
    b->scl(b->ctx, false);
  }
  b->sda(b->ctx, true);
  halb(b);
  b->scl(b->ctx, true);
  halb(b);
  const bool ack = !b->sda_lesen(b->ctx);
  b->scl(b->ctx, false);
  halb(b);
  return ack;
}

uint8_t e1_i2c_lesen(const e1_i2c_t *b, bool ack) {
  uint8_t wert = 0;
  b->sda(b->ctx, true);
  for (unsigned i = 0; i < 8u; ++i) {
    halb(b);
    b->scl(b->ctx, true);
    halb(b);
    wert = (uint8_t)(((unsigned)wert << 1) | (b->sda_lesen(b->ctx) ? 1u : 0u));
    b->scl(b->ctx, false);
  }
  b->sda(b->ctx, !ack);
  halb(b);
  b->scl(b->ctx, true);
  halb(b);
  b->scl(b->ctx, false);
  b->sda(b->ctx, true);
  halb(b);
  return wert;
}

void e1_i2c_freigeben(const e1_i2c_t *b) {
  b->sda(b->ctx, true);
  for (unsigned i = 0; i < 9u; ++i) {
    b->scl(b->ctx, false);
    halb(b);
    b->scl(b->ctx, true);
    halb(b);
  }
  e1_i2c_stop(b);
}

bool e1_hdc_konfigurieren(const e1_i2c_t *b) {
  e1_i2c_start(b);
  /* Register 0x02 = 0x1000: Mode 1 (T und RH nacheinander), 14 Bit */
  const bool ok = e1_i2c_schreiben(b, 0x80) && e1_i2c_schreiben(b, 0x02) &&
                  e1_i2c_schreiben(b, 0x10) && e1_i2c_schreiben(b, 0x00);
  e1_i2c_stop(b);
  return ok;
}

bool e1_hdc_ausloesen(const e1_i2c_t *b) {
  e1_i2c_start(b);
  const bool ok = e1_i2c_schreiben(b, 0x80) && e1_i2c_schreiben(b, 0x00);
  e1_i2c_stop(b);
  return ok;
}

bool e1_hdc_abholen(const e1_i2c_t *b, uint8_t roh[4]) {
  e1_i2c_start(b);
  if (!e1_i2c_schreiben(b, 0x81)) { /* NACK: Messung noch nicht fertig oder kein Sensor */
    e1_i2c_stop(b);
    return false;
  }
  for (unsigned i = 0; i < 4u; ++i) roh[i] = e1_i2c_lesen(b, i < 3u);
  e1_i2c_stop(b);
  return true;
}
