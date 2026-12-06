/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "szenario.h"

#define SCHRITT_MS 10u

void e1_szenario_init(e1_szenario_t *s, double t_start, const char *version) {
  e1_sim_init(t_start, false);
  e1_app_init(&s->app, version);
  e1_szenario_laufen(s, 200);
}

void e1_szenario_neustart(e1_szenario_t *s, const char *version) {
  e1_sim_init(e1_sim.ersatz[0].t, true);
  e1_app_init(&s->app, version);
  e1_szenario_laufen(s, 200);
}

void e1_szenario_laufen(e1_szenario_t *s, uint32_t dauer_ms) {
  for (uint32_t t = 0; t < dauer_ms; t += SCHRITT_MS) {
    e1_sim.jetzt_ms += SCHRITT_MS;
    e1_sim_physik(SCHRITT_MS);
    e1_app_schritt(&s->app);
  }
}
