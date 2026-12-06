/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "e1/schutz.h"

void e1_schutz_init(e1_schutz_t *s, const e1_schutz_param_t *param,
                    uint32_t jetzt_ms) {
  s->param = *param;
  e1_schutz_neustart(s, jetzt_ms);
}

void e1_schutz_neustart(e1_schutz_t *s, uint32_t jetzt_ms) {
  s->letzte_gueltige_ms = jetzt_ms;
  s->ueberschwinger_scharf = false;
  s->fenster_aktiv = false;
  s->fenster_start_ms = jetzt_ms;
  s->fenster_ref_c100 = 0;
  s->fenster_energie = 0;
  s->letzter_ms = jetzt_ms;
}

/* Zeitschritte für die Energiesumme begrenzen (z. B. nach Blockaden). */
#define DT_MAX_MS 5000u

e1_fehler_t e1_schutz_pruefen(e1_schutz_t *s, uint32_t jetzt_ms,
                              bool messung_gueltig, int32_t ist_c100,
                              int32_t soll_c100, uint16_t leistung_promille) {
  const e1_schutz_param_t *p = &s->param;
  uint32_t dt_ms = jetzt_ms - s->letzter_ms;
  if (dt_ms > DT_MAX_MS) dt_ms = DT_MAX_MS;
  s->letzter_ms = jetzt_ms;

  if (!messung_gueltig) {
    if (jetzt_ms - s->letzte_gueltige_ms > p->sensor_timeout_ms) {
      return E1_FEHLER_SENSOR;
    }
    return E1_FEHLER_KEINER;
  }
  s->letzte_gueltige_ms = jetzt_ms;

  if (ist_c100 > p->t_absolut_max_c100) return E1_FEHLER_UEBERTEMPERATUR;

  if (soll_c100 <= 0) {
    s->ueberschwinger_scharf = false;
    s->fenster_aktiv = false;
    return E1_FEHLER_KEINER;
  }

  if (ist_c100 <= soll_c100 + p->ueberschwinger_max_c100) {
    s->ueberschwinger_scharf = true;
  } else if (s->ueberschwinger_scharf) {
    return E1_FEHLER_UEBERTEMPERATUR;
  }

  if (ist_c100 >= soll_c100 - p->aufheiz_band_c100) {
    s->fenster_aktiv = false;
    return E1_FEHLER_KEINER;
  }
  if (!s->fenster_aktiv || ist_c100 >= s->fenster_ref_c100 + p->aufheiz_anstieg_min_c100) {
    /* Fenster beginnen bzw. nach ausreichendem Anstieg neu beginnen. */
    s->fenster_aktiv = true;
    s->fenster_start_ms = jetzt_ms;
    s->fenster_ref_c100 = ist_c100;
    s->fenster_energie = 0;
    return E1_FEHLER_KEINER;
  }
  s->fenster_energie += (uint64_t)leistung_promille * dt_ms;
  if (jetzt_ms - s->fenster_start_ms >= p->aufheiz_fenster_ms &&
      s->fenster_energie >= (uint64_t)p->aufheiz_leistung_min * p->aufheiz_fenster_ms) {
    return E1_FEHLER_HEIZUNG_WIRKUNGSLOS;
  }
  return E1_FEHLER_KEINER;
}
