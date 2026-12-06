/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "ersatzkammer.h"

#include <math.h>

void e1_ersatz_init(e1_ersatzkammer_t *e, double t_start) {
  e->t = t_start;
  e->umgebung = 22.0;
  e->a = 0.05;
  e->b = 0.0005;
  e->feuchte_basis = 48.0;
  e->heizung_defekt = false;
  e->triac_dauer_an = false;
}

void e1_ersatz_schritt(e1_ersatzkammer_t *e, uint16_t leistung_promille, double dt_s) {
  double p = leistung_promille / 1000.0;
  if (e->triac_dauer_an) p = 1.0;
  if (e->heizung_defekt) p = 0.0;
  e->t += (e->a * p - e->b * (e->t - e->umgebung)) * dt_s;
  if (e->t > 40.0 && e->feuchte_basis > 12.0) e->feuchte_basis -= 0.0004 * dt_s;
}

int32_t e1_ersatz_temperatur_c100(const e1_ersatzkammer_t *e) {
  return (int32_t)lround(e->t * 100.0);
}

int32_t e1_ersatz_feuchte_p100(const e1_ersatzkammer_t *e) {
  double rf = e->feuchte_basis * pow(2.0, -(e->t - e->umgebung) / 15.0);
  if (rf < 3.0) rf = 3.0;
  if (rf > 95.0) rf = 95.0;
  return (int32_t)lround(rf * 100.0);
}
