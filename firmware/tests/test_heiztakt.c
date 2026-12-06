/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "e1/heiztakt.h"
#include "pruefung.h"

static int zaehle(uint16_t leistung, int takte) {
  e1_heiztakt_t t;
  e1_heiztakt_init(&t);
  int ein = 0;
  for (int i = 0; i < takte; ++i) ein += e1_heiztakt_schritt(&t, leistung) ? 1 : 0;
  return ein;
}

int main(void) {
  PRUEFE_GLEICH(zaehle(0, 1000), 0);
  PRUEFE_GLEICH(zaehle(1000, 1000), 1000);
  PRUEFE_GLEICH(zaehle(5000, 1000), 1000); /* über Maximum begrenzt */
  for (uint16_t l = 0; l <= 1000; ++l) PRUEFE_GLEICH(zaehle(l, 1000), l);

  /* Gleichmäßige Verteilung: 50 % wechselt jeden Takt. */
  e1_heiztakt_t t;
  e1_heiztakt_init(&t);
  bool vorher = e1_heiztakt_schritt(&t, 500);
  for (int i = 0; i < 100; ++i) {
    const bool jetzt = e1_heiztakt_schritt(&t, 500);
    PRUEFE(jetzt != vorher);
    vorher = jetzt;
  }
  /* 25 %: nie zwei Einschalttakte hintereinander. */
  e1_heiztakt_init(&t);
  vorher = false;
  for (int i = 0; i < 1000; ++i) {
    const bool jetzt = e1_heiztakt_schritt(&t, 250);
    PRUEFE(!(jetzt && vorher));
    vorher = jetzt;
  }
  return pruefung_ende("test_heiztakt");
}
