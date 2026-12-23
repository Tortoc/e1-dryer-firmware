/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <math.h>

#include "e1/kammer.h"
#include "pruefung.h"

/*
 * Einfache thermische Ersatzkammer (keine Messung am Gerät!):
 *   dT/dt = a * P/1000 - b * (T - T_umgebung)
 * a = 0,05 °C/s bei voller Leistung, Zeitkonstante 1/b = 2000 s.
 * Dient nur dazu, Regler und Schutzlogik im Zusammenspiel zu prüfen.
 */
typedef struct {
  double t;
  double a;
  double b;
  double umgebung;
} ersatzkammer_t;

static void kammer_schritt(ersatzkammer_t *e, uint16_t leistung, double dt_s) {
  e->t += (e->a * leistung / 1000.0 - e->b * (e->t - e->umgebung)) * dt_s;
}

static e1_eingaenge_t eingang(double t, bool gueltig, bool box) {
  e1_eingaenge_t ein;
  ein.messung_gueltig = gueltig;
  ein.ist_c100 = (int32_t)lround(t * 100.0);
  ein.box_vorhanden = box;
  ein.zu_heiss = false;
  return ein;
}

#define ZYKLUS_MS 100u

typedef struct {
  e1_kammer_t k;
  ersatzkammer_t e;
  uint32_t jetzt;
  e1_ausgaenge_t aus;
} sim_t;

static void sim_init(sim_t *s, double t_start) {
  e1_kammer_param_t p;
  e1_kammer_param_standard(&p);
  s->jetzt = 0;
  e1_kammer_init(&s->k, &p, s->jetzt);
  s->e.t = t_start;
  s->e.a = 0.05;
  s->e.b = 0.0005;
  s->e.umgebung = 25.0;
  const e1_eingaenge_t ein = eingang(s->e.t, true, true);
  s->aus = e1_kammer_zyklus(&s->k, s->jetzt, &ein);
}

/* Ein Zyklus; Messung/Box steuerbar. */
static void sim_zyklus(sim_t *s, bool gueltig, bool box) {
  s->jetzt += ZYKLUS_MS;
  kammer_schritt(&s->e, s->aus.heizung_promille, ZYKLUS_MS / 1000.0);
  const e1_eingaenge_t ein = eingang(s->e.t, gueltig, box);
  s->aus = e1_kammer_zyklus(&s->k, s->jetzt, &ein);
}

static void sim_laufen(sim_t *s, uint32_t dauer_ms) {
  for (uint32_t t = 0; t < dauer_ms; t += ZYKLUS_MS) sim_zyklus(s, true, true);
}

static void test_normaler_lauf(void) {
  sim_t s;
  sim_init(&s, 25.0);
  PRUEFE_GLEICH(e1_kammer_starten(&s.k, 6000, 120), E1_ERG_OK);
  double maximum = 0.0;
  for (uint32_t t = 0; t < 120u * 60000u - ZYKLUS_MS; t += ZYKLUS_MS) {
    sim_zyklus(&s, true, true);
    if (s.e.t > maximum) maximum = s.e.t;
    PRUEFE(s.aus.luefter_ein);
    PRUEFE(!s.aus.luefter_leise); /* beim Trocknen voll */
    if (s.k.zustand != E1_KAMMER_TROCKNEN) break;
  }
  PRUEFE_GLEICH(s.k.zustand, E1_KAMMER_TROCKNEN);
  PRUEFE(fabs(s.e.t - 60.0) < 0.5);
  PRUEFE(maximum < 63.0);
  printf("  Normallauf: Endwert %.2f °C, Maximum %.2f °C\n", s.e.t, maximum);
  sim_zyklus(&s, true, true);
  PRUEFE_GLEICH(s.k.zustand, E1_KAMMER_FERTIG);
  PRUEFE_GLEICH(s.k.rest_ms, 0);
  PRUEFE_GLEICH(s.aus.heizung_promille, 0);
  PRUEFE(s.aus.luefter_ein); /* Nachlauf, Kammer noch warm */
  PRUEFE(s.aus.luefter_leise);
  /* Abkühlen bis unter die Nachlaufgrenze */
  sim_laufen(&s, 60u * 60000u);
  PRUEFE(s.e.t < 40.0);
  PRUEFE(!s.aus.luefter_ein);
}

static void test_heizung_faellt_aus(void) {
  sim_t s;
  sim_init(&s, 25.0);
  PRUEFE_GLEICH(e1_kammer_starten(&s.k, 6000, 600), E1_ERG_OK);
  sim_laufen(&s, 60u * 60000u);
  PRUEFE_GLEICH(s.k.zustand, E1_KAMMER_TROCKNEN);
  s.e.a = 0.0; /* Heizung abgefallen */
  uint32_t dauer = 0;
  while (s.k.zustand == E1_KAMMER_TROCKNEN && dauer < 60u * 60000u) {
    sim_zyklus(&s, true, true);
    dauer += ZYKLUS_MS;
  }
  PRUEFE_GLEICH(s.k.zustand, E1_KAMMER_FEHLER);
  PRUEFE_GLEICH(s.k.fehler, E1_FEHLER_HEIZUNG_WIRKUNGSLOS);
  PRUEFE(dauer < 15u * 60000u);
  printf("  Heizungsausfall erkannt nach %u s\n", (unsigned)(dauer / 1000u));
  PRUEFE_GLEICH(s.aus.heizung_promille, 0);
  PRUEFE(s.aus.luefter_ein && !s.aus.luefter_leise); /* Fehler: voll kühlen */
  /* Verriegelt: Start erst nach Quittieren */
  PRUEFE_GLEICH(e1_kammer_starten(&s.k, 6000, 60), E1_ERG_ZUSTAND);
  PRUEFE_GLEICH(e1_kammer_stoppen(&s.k), E1_ERG_ZUSTAND);
  PRUEFE_GLEICH(e1_kammer_quittieren(&s.k), E1_ERG_OK);
  PRUEFE_GLEICH(s.k.zustand, E1_KAMMER_BEREIT);
  PRUEFE_GLEICH(s.k.fehler, E1_FEHLER_KEINER);
}

static void test_triac_durchlegiert(void) {
  /* Heizung heizt unabhängig vom Ausgang: Übertemperatur auch im Leerlauf. */
  sim_t s;
  sim_init(&s, 25.0);
  uint32_t dauer = 0;
  while (s.k.zustand == E1_KAMMER_BEREIT && dauer < 120u * 60000u) {
    s.jetzt += ZYKLUS_MS;
    dauer += ZYKLUS_MS;
    kammer_schritt(&s.e, 1000, ZYKLUS_MS / 1000.0);
    const e1_eingaenge_t ein = eingang(s.e.t, true, true);
    s.aus = e1_kammer_zyklus(&s.k, s.jetzt, &ein);
  }
  PRUEFE_GLEICH(s.k.fehler, E1_FEHLER_UEBERTEMPERATUR);
  PRUEFE(s.aus.luefter_ein);
}

static void test_ueberschwinger(void) {
  sim_t s;
  sim_init(&s, 25.0);
  PRUEFE_GLEICH(e1_kammer_starten(&s.k, 5000, 60), E1_ERG_OK);
  sim_laufen(&s, 30u * 60000u);
  s.jetzt += ZYKLUS_MS;
  const e1_eingaenge_t heiss = eingang(60.5, true, true);
  s.aus = e1_kammer_zyklus(&s.k, s.jetzt, &heiss);
  PRUEFE_GLEICH(s.k.fehler, E1_FEHLER_UEBERTEMPERATUR);
  PRUEFE_GLEICH(s.aus.heizung_promille, 0);
}

static void test_start_heisse_kammer(void) {
  sim_t s;
  sim_init(&s, 75.0);
  PRUEFE_GLEICH(e1_kammer_starten(&s.k, 5000, 120), E1_ERG_OK);
  sim_laufen(&s, 110u * 60000u);
  PRUEFE_GLEICH(s.k.zustand, E1_KAMMER_TROCKNEN);
  PRUEFE(fabs(s.e.t - 50.0) < 0.5);
}

/* Starke Heizung (30 °C/min bei voller Leistung): Die Rampe begrenzt den
 * Anstieg auf ca. 5 °C/min, das Ziel wird ohne Überschwingen erreicht. */
static void test_rampe(void) {
  sim_t s;
  sim_init(&s, 25.0);
  s.e.a = 0.5;
  PRUEFE_GLEICH(e1_kammer_starten(&s.k, 6000, 60), E1_ERG_OK);
  sim_zyklus(&s, true, true);
  PRUEFE(s.aus.heizung_promille < 100); /* sanfter Beginn */
  sim_laufen(&s, 120000);
  PRUEFE(s.e.t > 31.0 && s.e.t < 37.0); /* ca. 25 + 2 × 5 °C */
  double maximum = 0.0;
  for (unsigned i = 0; i < 300u; ++i) {
    sim_laufen(&s, 1000);
    if (s.e.t > maximum) maximum = s.e.t;
  }
  PRUEFE(fabs(s.e.t - 60.0) < 1.0);
  PRUEFE(maximum < 61.5);
  /* Fortsetzen nach Pause startet die Rampe ab der Ist-Temperatur neu */
  PRUEFE_GLEICH(e1_kammer_pausieren(&s.k), E1_ERG_OK);
  sim_laufen(&s, 600000);
  const double t_pause = s.e.t;
  PRUEFE_GLEICH(e1_kammer_fortsetzen(&s.k), E1_ERG_OK);
  sim_laufen(&s, 60000);
  PRUEFE(s.e.t < t_pause + 7.0);
}

static void test_nachlauf_kalt(void) {
  sim_t s;
  sim_init(&s, 25.0);
  PRUEFE_GLEICH(e1_kammer_starten(&s.k, 6000, 60), E1_ERG_OK);
  sim_laufen(&s, 5000);
  PRUEFE_GLEICH(e1_kammer_stoppen(&s.k), E1_ERG_OK);
  sim_laufen(&s, 55000);
  PRUEFE(s.e.t < 40.0);
  PRUEFE(s.aus.luefter_ein); /* kalt, aber noch in der Nachlaufminute */
  sim_laufen(&s, 10000);
  PRUEFE(!s.aus.luefter_ein);
}

/* Nachlauf-Lüfter: gedrosselt bis 40 °C, neu erst über 42 °C (Hysterese) */
static void test_nachlauf_grenze(void) {
  sim_t s;
  sim_init(&s, 25.0);
  e1_eingaenge_t ein;
  const double verlauf[][2] = {
      /* Temperatur, Lüfter erwartet */
      {41.0, 0}, {41.9, 0}, {42.1, 1}, {41.0, 1}, {40.1, 1}, {40.0, 0}, {41.5, 0}, {42.5, 1},
  };
  for (size_t i = 0; i < sizeof verlauf / sizeof verlauf[0]; ++i) {
    s.jetzt += ZYKLUS_MS;
    ein = eingang(verlauf[i][0], true, true);
    s.aus = e1_kammer_zyklus(&s.k, s.jetzt, &ein);
    PRUEFE_GLEICH(s.aus.luefter_ein, verlauf[i][1] != 0);
    if (s.aus.luefter_ein) PRUEFE(s.aus.luefter_leise);
  }
}

static void test_pause(void) {
  sim_t s;
  sim_init(&s, 25.0);
  PRUEFE_GLEICH(e1_kammer_starten(&s.k, 6000, 60), E1_ERG_OK);
  sim_laufen(&s, 10000);
  PRUEFE(s.aus.heizung_promille > 0);
  const uint32_t rest = s.k.rest_ms;
  PRUEFE_GLEICH(e1_kammer_pausieren(&s.k), E1_ERG_OK);
  sim_zyklus(&s, true, true);
  PRUEFE_GLEICH(s.aus.heizung_promille, 0);
  PRUEFE(s.aus.luefter_ein); /* Nachlauf 1 min */
  sim_laufen(&s, 60000);
  PRUEFE_GLEICH(s.aus.luefter_ein, s.e.t > 40.0); /* danach nur, solange warm */
  PRUEFE_GLEICH(s.k.rest_ms, rest);
  PRUEFE_GLEICH(e1_kammer_pausieren(&s.k), E1_ERG_ZUSTAND);
  PRUEFE_GLEICH(e1_kammer_fortsetzen(&s.k), E1_ERG_OK);
  sim_zyklus(&s, true, true);
  PRUEFE_GLEICH(s.k.rest_ms, rest - ZYKLUS_MS);
  sim_laufen(&s, 5000); /* Rampe beginnt bei der Ist-Temperatur */
  PRUEFE(s.aus.heizung_promille > 0);
  PRUEFE_GLEICH(e1_kammer_stoppen(&s.k), E1_ERG_OK);
  sim_zyklus(&s, true, true);
  PRUEFE_GLEICH(s.k.zustand, E1_KAMMER_BEREIT);
  PRUEFE_GLEICH(s.aus.heizung_promille, 0);
}

static void test_box_entfernt(void) {
  sim_t s;
  sim_init(&s, 25.0);
  PRUEFE_GLEICH(e1_kammer_starten(&s.k, 6000, 60), E1_ERG_OK);
  sim_laufen(&s, 10000);
  sim_zyklus(&s, true, false);
  /* Lauf beendet, Heizung sofort aus */
  PRUEFE_GLEICH(s.k.zustand, E1_KAMMER_BEREIT);
  PRUEFE(s.k.abbruch_durch_box);
  PRUEFE_GLEICH(s.k.soll_c100, 0);
  PRUEFE_GLEICH(s.k.rest_ms, 0);
  PRUEFE_GLEICH(s.aus.heizung_promille, 0);
  /* Box wieder da: kein automatisches Weiterheizen, Neustart nötig */
  sim_laufen(&s, 5000);
  PRUEFE_GLEICH(s.k.zustand, E1_KAMMER_BEREIT);
  PRUEFE_GLEICH(s.aus.heizung_promille, 0);
  PRUEFE_GLEICH(e1_kammer_starten(&s.k, 6000, 60), E1_ERG_OK);
  PRUEFE(!s.k.abbruch_durch_box);

  /* Auch ein pausierter Lauf endet */
  PRUEFE_GLEICH(e1_kammer_pausieren(&s.k), E1_ERG_OK);
  sim_zyklus(&s, true, false);
  PRUEFE_GLEICH(s.k.zustand, E1_KAMMER_BEREIT);
  PRUEFE(s.k.abbruch_durch_box);
  PRUEFE_GLEICH(s.k.soll_c100, 0);
}

static void test_box_erkennung_aus(void) {
  sim_t s;
  sim_init(&s, 25.0);
  e1_kammer_box_erkennung_setzen(&s.k, false);
  sim_zyklus(&s, true, false);
  PRUEFE(s.k.box_vorhanden);
  PRUEFE_GLEICH(e1_kammer_starten(&s.k, 6000, 60), E1_ERG_OK);
  sim_laufen(&s, 10000);
  for (int i = 0; i < 50; ++i) sim_zyklus(&s, true, false);
  PRUEFE_GLEICH(s.k.zustand, E1_KAMMER_TROCKNEN);
  PRUEFE(s.aus.heizung_promille > 0);
  /* Wieder ein: Box fehlt -> Lauf endet */
  e1_kammer_box_erkennung_setzen(&s.k, true);
  sim_zyklus(&s, true, false);
  PRUEFE_GLEICH(s.k.zustand, E1_KAMMER_BEREIT);
}

static void test_sensor_aussetzer(void) {
  sim_t s;
  sim_init(&s, 25.0);
  PRUEFE_GLEICH(e1_kammer_starten(&s.k, 6000, 60), E1_ERG_OK);
  sim_laufen(&s, 10000);
  for (uint32_t t = 0; t < 3000; t += ZYKLUS_MS) {
    sim_zyklus(&s, false, true);
    PRUEFE_GLEICH(s.aus.heizung_promille, 0);
  }
  PRUEFE_GLEICH(s.k.zustand, E1_KAMMER_TROCKNEN);
  sim_zyklus(&s, true, true);
  PRUEFE(s.aus.heizung_promille > 0);
  for (uint32_t t = 0; t < 6000; t += ZYKLUS_MS) sim_zyklus(&s, false, true);
  PRUEFE_GLEICH(s.k.zustand, E1_KAMMER_FEHLER);
  PRUEFE_GLEICH(s.k.fehler, E1_FEHLER_SENSOR);
  PRUEFE(s.aus.luefter_ein);
  PRUEFE_GLEICH(e1_kammer_quittieren(&s.k), E1_ERG_OK);
  /* Sensor weiter defekt: kein erneuter Fehler im Leerlauf, aber kein Start */
  sim_laufen(&s, 0);
  sim_zyklus(&s, false, true);
  PRUEFE_GLEICH(s.k.zustand, E1_KAMMER_BEREIT);
  PRUEFE_GLEICH(e1_kammer_starten(&s.k, 6000, 60), E1_ERG_SENSOR);
}

static void test_startpruefungen(void) {
  sim_t s;
  sim_init(&s, 25.0);
  PRUEFE_GLEICH(e1_kammer_starten(&s.k, E1_SOLL_MAX_C100 + 1, 60), E1_ERG_PARAMETER);
  PRUEFE_GLEICH(e1_kammer_starten(&s.k, E1_SOLL_MIN_C100 - 1, 60), E1_ERG_PARAMETER);
  PRUEFE_GLEICH(e1_kammer_starten(&s.k, 6000, 0), E1_ERG_PARAMETER);
  PRUEFE_GLEICH(e1_kammer_starten(&s.k, 6000, E1_DAUER_MAX_MIN + 1), E1_ERG_PARAMETER);
  PRUEFE_GLEICH(e1_kammer_stoppen(&s.k), E1_ERG_ZUSTAND);
  PRUEFE_GLEICH(e1_kammer_quittieren(&s.k), E1_ERG_ZUSTAND);
  PRUEFE_GLEICH(e1_kammer_fortsetzen(&s.k), E1_ERG_ZUSTAND);
  sim_zyklus(&s, true, false);
  PRUEFE_GLEICH(e1_kammer_starten(&s.k, 6000, 60), E1_ERG_KEINE_BOX);
  sim_zyklus(&s, true, true);
  PRUEFE_GLEICH(e1_kammer_starten(&s.k, E1_SOLL_MAX_C100, E1_DAUER_MAX_MIN), E1_ERG_OK);
  PRUEFE_GLEICH(s.k.rest_ms, E1_DAUER_MAX_MIN * 60000u);
  PRUEFE_GLEICH(e1_kammer_starten(&s.k, 6000, 60), E1_ERG_ZUSTAND);

  /* Vor dem ersten Zyklus ist nichts bekannt: kein Start. */
  e1_kammer_t k;
  e1_kammer_param_t p;
  e1_kammer_param_standard(&p);
  e1_kammer_init(&k, &p, 0);
  PRUEFE_GLEICH(e1_kammer_starten(&k, 6000, 60), E1_ERG_KEINE_BOX);
}

/* Messwert über dem plausiblen Bereich: Übertemperatur auch im Leerlauf,
 * Lüfter an (Review-Befund 12). */
static void test_zu_heiss_im_leerlauf(void) {
  sim_t s;
  sim_init(&s, 25.0);
  e1_eingaenge_t ein = eingang(25.0, false, true);
  ein.zu_heiss = true;
  s.jetzt += ZYKLUS_MS;
  s.aus = e1_kammer_zyklus(&s.k, s.jetzt, &ein);
  PRUEFE_GLEICH(s.k.zustand, E1_KAMMER_FEHLER);
  PRUEFE_GLEICH(s.k.fehler, E1_FEHLER_UEBERTEMPERATUR);
  PRUEFE(s.aus.luefter_ein);
  PRUEFE_GLEICH(s.aus.heizung_promille, 0);
}

/* Bereit ohne gültige Messung: Lüfter nach der letzten gültigen Messung
 * (Review-Befund 3). */
static void test_luefter_ohne_messung(void) {
  sim_t s;
  sim_init(&s, 50.0);
  sim_laufen(&s, 1000);
  PRUEFE(s.aus.luefter_ein);
  sim_zyklus(&s, false, true);
  PRUEFE(s.aus.luefter_ein);
  sim_init(&s, 30.0);
  sim_zyklus(&s, false, true);
  PRUEFE(!s.aus.luefter_ein);
}

/* Fortsetzen nach langer Pause: Integralanteil verworfen, sanfter Beginn
 * (Review-Befund 13). */
static void test_fortsetzen_ohne_integral(void) {
  sim_t s;
  sim_init(&s, 25.0);
  s.e.a = 0.01; /* schwache Heizung: Integral läuft hoch */
  PRUEFE_GLEICH(e1_kammer_starten(&s.k, 6000, 600), E1_ERG_OK);
  sim_laufen(&s, 30u * 60000u);
  PRUEFE(s.k.regler.integral_u > 0);
  PRUEFE_GLEICH(e1_kammer_pausieren(&s.k), E1_ERG_OK);
  sim_laufen(&s, 10u * 60000u);
  PRUEFE_GLEICH(e1_kammer_fortsetzen(&s.k), E1_ERG_OK);
  PRUEFE_GLEICH(s.k.regler.integral_u, 0);
  sim_zyklus(&s, true, true);
  PRUEFE(s.aus.heizung_promille < 100);
}

static void test_zeitueberlauf(void) {
  sim_t s;
  sim_init(&s, 25.0);
  s.jetzt = 0xFFFFFFFFu - 30000u;
  e1_kammer_init(&s.k, &s.k.param, s.jetzt);
  sim_zyklus(&s, true, true);
  PRUEFE_GLEICH(e1_kammer_starten(&s.k, 6000, 1), E1_ERG_OK);
  sim_laufen(&s, 59900);
  PRUEFE_GLEICH(s.k.zustand, E1_KAMMER_TROCKNEN);
  PRUEFE_GLEICH(s.k.rest_ms, 100);
  sim_zyklus(&s, true, true);
  PRUEFE_GLEICH(s.k.zustand, E1_KAMMER_FERTIG);
}

/* Werte im laufenden Lauf ändern: Sollwert wirkt, Dauer wird neue Restzeit */
static void test_aendern(void) {
  sim_t s;
  sim_init(&s, 25.0);
  s.e.a = 0.5;
  PRUEFE_GLEICH(e1_kammer_aendern(&s.k, 6000, 60), E1_ERG_ZUSTAND); /* Bereit */
  PRUEFE_GLEICH(e1_kammer_starten(&s.k, 6000, 60), E1_ERG_OK);
  sim_laufen(&s, 600000);
  PRUEFE(fabs(s.e.t - 60.0) < 1.0);
  PRUEFE_GLEICH(e1_kammer_aendern(&s.k, 3000, 60), E1_ERG_PARAMETER);
  PRUEFE_GLEICH(e1_kammer_aendern(&s.k, 6000, 0), E1_ERG_PARAMETER);
  PRUEFE_GLEICH(s.k.soll_c100, 6000);
  /* absenken: Heizung sofort aus, Temperatur sinkt auf den neuen Wert */
  PRUEFE_GLEICH(e1_kammer_aendern(&s.k, 4500, 240), E1_ERG_OK);
  PRUEFE_GLEICH(s.k.zustand, E1_KAMMER_TROCKNEN);
  PRUEFE_GLEICH(s.k.rest_ms, 240u * 60000u);
  sim_zyklus(&s, true, true);
  PRUEFE_GLEICH(s.aus.heizung_promille, 0);
  PRUEFE_GLEICH(s.k.rest_ms, 240u * 60000u - ZYKLUS_MS);
  sim_laufen(&s, 3600000);
  PRUEFE(fabs(s.e.t - 45.0) < 1.0);
  PRUEFE_GLEICH(s.k.zustand, E1_KAMMER_TROCKNEN); /* kein Fehler */
  /* anheben: über die Rampe auf den neuen Wert */
  PRUEFE_GLEICH(e1_kammer_aendern(&s.k, 7000, 240), E1_ERG_OK);
  sim_laufen(&s, 900000);
  PRUEFE(fabs(s.e.t - 70.0) < 1.0);
  PRUEFE_GLEICH(s.k.zustand, E1_KAMMER_TROCKNEN);
  /* pausiert: Werte gelten beim Fortsetzen */
  PRUEFE_GLEICH(e1_kammer_pausieren(&s.k), E1_ERG_OK);
  PRUEFE_GLEICH(e1_kammer_aendern(&s.k, 5000, 30), E1_ERG_OK);
  PRUEFE_GLEICH(s.k.zustand, E1_KAMMER_PAUSE);
  PRUEFE_GLEICH(s.k.rest_ms, 30u * 60000u);
  sim_laufen(&s, 60000);
  PRUEFE_GLEICH(s.k.rest_ms, 30u * 60000u);
  PRUEFE_GLEICH(e1_kammer_fortsetzen(&s.k), E1_ERG_OK);
  sim_laufen(&s, 30u * 60000u);
  PRUEFE_GLEICH(s.k.zustand, E1_KAMMER_FERTIG);
}

int main(void) {
  test_normaler_lauf();
  test_heizung_faellt_aus();
  test_triac_durchlegiert();
  test_ueberschwinger();
  test_start_heisse_kammer();
  test_nachlauf_kalt();
  test_nachlauf_grenze();
  test_rampe();
  test_pause();
  test_box_entfernt();
  test_box_erkennung_aus();
  test_sensor_aussetzer();
  test_startpruefungen();
  test_zeitueberlauf();
  test_zu_heiss_im_leerlauf();
  test_luefter_ohne_messung();
  test_fortsetzen_ohne_integral();
  test_aendern();
  return pruefung_ende("test_kammer");
}
