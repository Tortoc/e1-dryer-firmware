/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "e1/kammer.h"

void e1_kammer_param_standard(e1_kammer_param_t *param) {
  param->regler.kp_promille_pro_grad = 100;
  param->regler.ki_promille_pro_grad_s = 2;
  param->schutz.t_absolut_max_c100 = 9000;
  param->schutz.ueberschwinger_max_c100 = 1000;
  param->schutz.sensor_timeout_ms = 5000;
  param->schutz.aufheiz_leistung_min = 800;
  param->schutz.aufheiz_band_c100 = 300;
  param->schutz.aufheiz_fenster_ms = 300000;
  param->schutz.aufheiz_anstieg_min_c100 = 100;
  param->luefter_nachlauf_c100 = 4000;
  param->luefter_nachlauf_ms = 60000;
  param->rampe_c100_pro_min = 500;
}

void e1_kammer_init(e1_kammer_t *k, const e1_kammer_param_t *param,
                    uint32_t jetzt_ms) {
  k->param = *param;
  k->zustand = E1_KAMMER_BEREIT;
  k->fehler = E1_FEHLER_KEINER;
  k->soll_c100 = 0;
  k->rest_ms = 0;
  k->abbruch_durch_box = false;
  k->box_erkennung = true;
  k->letzter_zyklus_ms = jetzt_ms;
  k->leistung_promille = 0;
  k->nachlauf_rest_ms = 0;
  k->kuehlen = false;
  k->rampe_m100 = 0;
  k->letzte_ist_c100 = 0;
  k->box_vorhanden = false;
  k->messung_gueltig = false;
  e1_regler_init(&k->regler, &param->regler);
  e1_schutz_init(&k->schutz, &param->schutz, jetzt_ms);
}

/* Rampe ab der aktuellen Kammertemperatur (nie über dem Sollwert). */
static void rampe_starten(e1_kammer_t *k) {
  const int32_t start = k->letzte_ist_c100 < k->soll_c100 ? k->letzte_ist_c100 : k->soll_c100;
  k->rampe_m100 = start * 1000;
}

/* Wirksamer Sollwert nach dt_ms (Rampe fortschreiben). */
static int32_t rampe_schritt(e1_kammer_t *k, uint32_t dt_ms) {
  const int32_t ziel_m100 = k->soll_c100 * 1000;
  if (k->param.rampe_c100_pro_min <= 0) return k->soll_c100;
  if (dt_ms > E1_REGLER_DT_MAX_MS) dt_ms = E1_REGLER_DT_MAX_MS;
  /* c100/min * ms / 60 = 1/100 000 °C */
  const int32_t schritt = (int32_t)((int64_t)k->param.rampe_c100_pro_min * dt_ms / 60);
  k->rampe_m100 = k->rampe_m100 + schritt < ziel_m100 ? k->rampe_m100 + schritt : ziel_m100;
  return k->rampe_m100 / 1000;
}

typedef enum { LUEFTER_AUS, LUEFTER_VOLL, LUEFTER_LEISE } luefter_t;

static luefter_t luefter_noetig(e1_kammer_t *k, const e1_eingaenge_t *ein) {
  /* Warm: bis zur Grenze kühlen, neu erst darüber plus Hysterese (sonst
   * schaltet der Lüfter an der Grenze im Sekundentakt). */
  if (ein->messung_gueltig) {
    if (ein->ist_c100 <= k->param.luefter_nachlauf_c100) {
      k->kuehlen = false;
    } else if (ein->ist_c100 > k->param.luefter_nachlauf_c100 + E1_LUEFTER_HYSTERESE_C100) {
      k->kuehlen = true;
    }
  }
  switch (k->zustand) {
    case E1_KAMMER_TROCKNEN:
      k->kuehlen = true; /* nach dem Lauf bis zur Grenze nachkühlen */
      return LUEFTER_VOLL;
    case E1_KAMMER_FEHLER:
      return LUEFTER_VOLL;
    case E1_KAMMER_BEREIT:
    case E1_KAMMER_PAUSE:
    case E1_KAMMER_FERTIG:
    default:
      if (k->nachlauf_rest_ms > 0u || k->kuehlen) return LUEFTER_LEISE;
      /* Ohne Messung nach einem Lauf vorsichtshalber weiterkühlen. */
      if (!ein->messung_gueltig && k->zustand != E1_KAMMER_BEREIT) return LUEFTER_LEISE;
      return LUEFTER_AUS;
  }
}

e1_ausgaenge_t e1_kammer_zyklus(e1_kammer_t *k, uint32_t jetzt_ms,
                                const e1_eingaenge_t *ein) {
  const uint32_t dt_ms = jetzt_ms - k->letzter_zyklus_ms;
  k->letzter_zyklus_ms = jetzt_ms;
  const bool box = !k->box_erkennung || ein->box_vorhanden;
  if (ein->messung_gueltig) k->letzte_ist_c100 = ein->ist_c100;
  k->box_vorhanden = box;
  k->messung_gueltig = ein->messung_gueltig;

  const bool heizbetrieb = k->zustand == E1_KAMMER_TROCKNEN;
  e1_fehler_t f = e1_schutz_pruefen(
      &k->schutz, jetzt_ms, ein->messung_gueltig, ein->ist_c100,
      heizbetrieb ? k->soll_c100 : 0, k->leistung_promille);
  if (ein->zu_heiss) f = E1_FEHLER_UEBERTEMPERATUR;
  /* Im Heizbetrieb führt jeder Fehler zum Abschalten, sonst nur
   * Übertemperatur (z. B. durchlegierter Triac). Sensorfehler außerhalb des
   * Heizbetriebs verhindern lediglich den Start. */
  if (k->zustand != E1_KAMMER_FEHLER && f != E1_FEHLER_KEINER &&
      (heizbetrieb || f == E1_FEHLER_UEBERTEMPERATUR)) {
    k->zustand = E1_KAMMER_FEHLER;
    k->fehler = f;
  }

  /* Box während eines Laufs abgenommen: Lauf beenden. */
  if (!box && (k->zustand == E1_KAMMER_TROCKNEN || k->zustand == E1_KAMMER_PAUSE)) {
    k->zustand = E1_KAMMER_BEREIT;
    k->abbruch_durch_box = true;
    k->soll_c100 = 0; /* wie beim Stoppen: kein Sollwert ohne Lauf */
    k->rest_ms = 0;
  }

  uint16_t leistung = 0;
  if (k->zustand == E1_KAMMER_TROCKNEN) {
    if (dt_ms >= k->rest_ms) {
      k->rest_ms = 0;
      k->zustand = E1_KAMMER_FERTIG;
    } else {
      k->rest_ms -= dt_ms;
      if (ein->messung_gueltig) {
        leistung = e1_regler_schritt(&k->regler, rampe_schritt(k, dt_ms), ein->ist_c100, dt_ms);
      }
    }
  }
  k->leistung_promille = leistung;
  /* Nachlauf: während der Trocknung voll, danach herunterzählen. */
  if (k->zustand == E1_KAMMER_TROCKNEN) {
    k->nachlauf_rest_ms = k->param.luefter_nachlauf_ms;
  } else {
    k->nachlauf_rest_ms = k->nachlauf_rest_ms > dt_ms ? k->nachlauf_rest_ms - dt_ms : 0u;
  }

  e1_ausgaenge_t aus;
  aus.heizung_promille = leistung;
  const luefter_t l = luefter_noetig(k, ein);
  aus.luefter_ein = l != LUEFTER_AUS;
  aus.luefter_leise = l == LUEFTER_LEISE;
  return aus;
}

e1_ergebnis_t e1_kammer_starten(e1_kammer_t *k, int32_t soll_c100,
                                uint32_t dauer_min) {
  if (k->zustand != E1_KAMMER_BEREIT && k->zustand != E1_KAMMER_FERTIG) {
    return E1_ERG_ZUSTAND;
  }
  if (soll_c100 < E1_SOLL_MIN_C100 || soll_c100 > E1_SOLL_MAX_C100 ||
      dauer_min == 0 || dauer_min > E1_DAUER_MAX_MIN) {
    return E1_ERG_PARAMETER;
  }
  if (!k->box_vorhanden) return E1_ERG_KEINE_BOX;
  if (!k->messung_gueltig) return E1_ERG_SENSOR;

  k->soll_c100 = soll_c100;
  k->rest_ms = dauer_min * 60000u;
  k->abbruch_durch_box = false;
  e1_regler_reset(&k->regler);
  e1_schutz_neustart(&k->schutz, k->letzter_zyklus_ms);
  rampe_starten(k);
  k->zustand = E1_KAMMER_TROCKNEN;
  return E1_ERG_OK;
}

e1_ergebnis_t e1_kammer_aendern(e1_kammer_t *k, int32_t soll_c100,
                                uint32_t dauer_min) {
  if (k->zustand != E1_KAMMER_TROCKNEN && k->zustand != E1_KAMMER_PAUSE) {
    return E1_ERG_ZUSTAND;
  }
  if (soll_c100 < E1_SOLL_MIN_C100 || soll_c100 > E1_SOLL_MAX_C100 ||
      dauer_min == 0 || dauer_min > E1_DAUER_MAX_MIN) {
    return E1_ERG_PARAMETER;
  }
  k->soll_c100 = soll_c100;
  k->rest_ms = dauer_min * 60000u;
  /* Im Heizbetrieb wie beim Fortsetzen: Integral verwerfen (sonst heizt der
   * Regler nach einer Absenkung mit der alten Leistung weiter), Rampe ab der
   * Ist-Temperatur, Aufheizprüfung für den neuen Sollwert neu beginnen.
   * Pausiert erledigt das e1_kammer_fortsetzen(). */
  if (k->zustand == E1_KAMMER_TROCKNEN) {
    e1_regler_reset(&k->regler);
    e1_schutz_neustart(&k->schutz, k->letzter_zyklus_ms);
    rampe_starten(k);
  }
  return E1_ERG_OK;
}

e1_ergebnis_t e1_kammer_pausieren(e1_kammer_t *k) {
  if (k->zustand != E1_KAMMER_TROCKNEN) return E1_ERG_ZUSTAND;
  k->zustand = E1_KAMMER_PAUSE;
  return E1_ERG_OK;
}

e1_ergebnis_t e1_kammer_fortsetzen(e1_kammer_t *k) {
  if (k->zustand != E1_KAMMER_PAUSE) return E1_ERG_ZUSTAND;
  if (!k->box_vorhanden) return E1_ERG_KEINE_BOX;
  if (!k->messung_gueltig) return E1_ERG_SENSOR;
  /* Integralanteil verwerfen, sonst heizt der Regler trotz neuer Rampe
   * sofort mit der Leistung von vor der Pause (Review-Befund 13). */
  e1_regler_reset(&k->regler);
  e1_schutz_neustart(&k->schutz, k->letzter_zyklus_ms);
  rampe_starten(k);
  k->zustand = E1_KAMMER_TROCKNEN;
  return E1_ERG_OK;
}

e1_ergebnis_t e1_kammer_stoppen(e1_kammer_t *k) {
  if (k->zustand != E1_KAMMER_TROCKNEN && k->zustand != E1_KAMMER_PAUSE &&
      k->zustand != E1_KAMMER_FERTIG) {
    return E1_ERG_ZUSTAND;
  }
  k->zustand = E1_KAMMER_BEREIT;
  k->soll_c100 = 0;
  k->rest_ms = 0;
  k->abbruch_durch_box = false;
  return E1_ERG_OK;
}

e1_ergebnis_t e1_kammer_quittieren(e1_kammer_t *k) {
  if (k->zustand != E1_KAMMER_FEHLER) return E1_ERG_ZUSTAND;
  k->zustand = E1_KAMMER_BEREIT;
  k->fehler = E1_FEHLER_KEINER;
  k->soll_c100 = 0;
  k->rest_ms = 0;
  e1_schutz_neustart(&k->schutz, k->letzter_zyklus_ms);
  return E1_ERG_OK;
}

void e1_kammer_box_erkennung_setzen(e1_kammer_t *k, bool aktiv) { k->box_erkennung = aktiv; }
