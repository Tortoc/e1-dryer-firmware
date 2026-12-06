/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "e1/regler.h"
#include "pruefung.h"

int main(void) {
  const e1_regler_param_t p = {100, 2};
  e1_regler_t r;
  e1_regler_init(&r, &p);

  PRUEFE_GLEICH(e1_regler_schritt(&r, 5000, 5000, 1000), 0);
  /* 5 °C Abweichung: P = 500, I nach 1 s = 10 Promille */
  PRUEFE_GLEICH(e1_regler_schritt(&r, 5000, 4500, 1000), 510);
  PRUEFE_GLEICH(r.integral_u, 10000);
  /* Zu warm: nie negativ */
  e1_regler_reset(&r);
  PRUEFE_GLEICH(e1_regler_schritt(&r, 5000, 6000, 1000), 0);
  PRUEFE_GLEICH(r.integral_u, 0);

  /* Anti-Windup: lange Sättigung baut kein Integral auf. */
  e1_regler_reset(&r);
  for (int i = 0; i < 1000; ++i) {
    PRUEFE_GLEICH(e1_regler_schritt(&r, 8000, 2000, 1000), E1_LEISTUNG_MAX);
  }
  PRUEFE_GLEICH(r.integral_u, 0);
  PRUEFE_GLEICH(e1_regler_schritt(&r, 8000, 8100, 1000), 0);

  /* Reiner I-Regler: Integral sättigt genau bei voller Leistung. */
  const e1_regler_param_t nur_i = {0, 2};
  e1_regler_init(&r, &nur_i);
  for (int i = 0; i < 100000; ++i) (void)e1_regler_schritt(&r, 5000, 4999, 1000);
  PRUEFE_GLEICH(r.integral_u, 1000000);
  PRUEFE_GLEICH(e1_regler_schritt(&r, 5000, 5000, 1000), E1_LEISTUNG_MAX);
  e1_regler_init(&r, &p);

  /* Großer Zeitsprung wird begrenzt. */
  e1_regler_reset(&r);
  (void)e1_regler_schritt(&r, 5000, 4900, 0xFFFFFFFFu);
  PRUEFE_GLEICH(r.integral_u, 100 * 2 * (int32_t)E1_REGLER_DT_MAX_MS / 100);

  /* Negative Parameter werden als 0 behandelt. */
  const e1_regler_param_t neg = {-5, -5};
  e1_regler_init(&r, &neg);
  PRUEFE_GLEICH(e1_regler_schritt(&r, 8000, 2000, 1000), 0);
  return pruefung_ende("test_regler");
}
