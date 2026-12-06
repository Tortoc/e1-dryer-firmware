/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "e1/heiztakt.h"

void e1_heiztakt_init(e1_heiztakt_t *t) { t->akku = 0; }

bool e1_heiztakt_schritt(e1_heiztakt_t *t, uint16_t leistung_promille) {
  if (leistung_promille > E1_LEISTUNG_MAX) leistung_promille = E1_LEISTUNG_MAX;
  t->akku = (uint16_t)(t->akku + leistung_promille);
  if (t->akku >= E1_LEISTUNG_MAX) {
    t->akku = (uint16_t)(t->akku - E1_LEISTUNG_MAX);
    return true;
  }
  return false;
}
