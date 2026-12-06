/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "e1/sensor.h"

#include <stdbool.h>
#include <string.h>

static uint32_t wort(const uint8_t *b) {
  return ((uint32_t)b[0] << 8) | b[1];
}

e1_sensor_status_t e1_sensor_umrechnen(const uint8_t roh[4],
                                       e1_messwert_t *wert) {
  bool alle_ff = true;
  bool alle_00 = true;
  for (unsigned i = 0; i < 4u; ++i) {
    if (roh[i] != 0xFFu) alle_ff = false;
    if (roh[i] != 0x00u) alle_00 = false;
  }
  if (alle_ff || alle_00) return E1_SENSOR_KEINE_ANTWORT;

  /* Gleiche Ganzzahlfolge wie im Original (Abschneiden durch >> 16). */
  const int32_t t = (int32_t)((wort(&roh[0]) * 16500u) >> 16) - 4000;
  const int32_t rf = (int32_t)((wort(&roh[2]) * 10000u) >> 16);
  if (t > E1_SENSOR_T_MAX_C100) return E1_SENSOR_ZU_HEISS;
  if (t < E1_SENSOR_T_MIN_C100) return E1_SENSOR_UNPLAUSIBEL;
  wert->temperatur_c100 = t;
  wert->feuchte_p100 = rf;
  return E1_SENSOR_OK;
}

bool e1_sensor_eingefroren(e1_sensor_wache_t *w, const uint8_t roh[4], bool heizbetrieb,
                           uint32_t jetzt_ms) {
  if (!heizbetrieb) {
    w->aktiv = false;
    return false;
  }
  if (!w->aktiv || memcmp(w->roh, roh, sizeof w->roh) != 0) {
    memcpy(w->roh, roh, sizeof w->roh);
    w->seit_ms = jetzt_ms;
    w->aktiv = true;
    return false;
  }
  return jetzt_ms - w->seit_ms >= E1_SENSOR_EINGEFROREN_MS;
}
