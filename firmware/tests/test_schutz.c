/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "e1/kammer.h"
#include "e1/schutz.h"
#include "pruefung.h"

static e1_schutz_param_t standard(void) {
  e1_kammer_param_t kp;
  e1_kammer_param_standard(&kp);
  return kp.schutz;
}

int main(void) {
  const e1_schutz_param_t p = standard();
  e1_schutz_t s;

  /* Sensor: Ausfall bis zum Timeout toleriert, danach Fehler. */
  e1_schutz_init(&s, &p, 1000);
  PRUEFE_GLEICH(e1_schutz_pruefen(&s, 2000, true, 2500, 0, 0), E1_FEHLER_KEINER);
  PRUEFE_GLEICH(e1_schutz_pruefen(&s, 2000 + p.sensor_timeout_ms, false, 0, 0, 0), E1_FEHLER_KEINER);
  PRUEFE_GLEICH(e1_schutz_pruefen(&s, 2001 + p.sensor_timeout_ms, false, 0, 0, 0), E1_FEHLER_SENSOR);
  PRUEFE_GLEICH(e1_schutz_pruefen(&s, 3000 + p.sensor_timeout_ms, true, 2500, 0, 0), E1_FEHLER_KEINER);

  /* Absolute Grenze gilt auch ohne Heizbetrieb. */
  e1_schutz_init(&s, &p, 0);
  PRUEFE_GLEICH(e1_schutz_pruefen(&s, 10, true, p.t_absolut_max_c100, 0, 0), E1_FEHLER_KEINER);
  PRUEFE_GLEICH(e1_schutz_pruefen(&s, 20, true, p.t_absolut_max_c100 + 1, 0, 0), E1_FEHLER_UEBERTEMPERATUR);

  /* Überschwinger: Start mit heißer Kammer erlaubt, erst nach Erreichen
   * des zulässigen Bereichs scharf. */
  e1_schutz_init(&s, &p, 0);
  PRUEFE_GLEICH(e1_schutz_pruefen(&s, 10, true, 7500, 5000, 0), E1_FEHLER_KEINER);
  PRUEFE_GLEICH(e1_schutz_pruefen(&s, 20, true, 6000, 5000, 0), E1_FEHLER_KEINER);
  PRUEFE_GLEICH(e1_schutz_pruefen(&s, 30, true, 6001, 5000, 0), E1_FEHLER_UEBERTEMPERATUR);

  /* Wirkungslose Heizung: volle Leistung, kein Anstieg. */
  e1_schutz_init(&s, &p, 0);
  uint32_t t = 0;
  e1_fehler_t f = E1_FEHLER_KEINER;
  while (f == E1_FEHLER_KEINER && t < 2 * p.aufheiz_fenster_ms) {
    t += 1000;
    f = e1_schutz_pruefen(&s, t, true, 3000, 6000, 1000);
  }
  PRUEFE_GLEICH(f, E1_FEHLER_HEIZUNG_WIRKUNGSLOS);
  PRUEFE_GLEICH(t, 1000 + p.aufheiz_fenster_ms);

  /* Ausreichender Anstieg setzt das Fenster jeweils neu. */
  e1_schutz_init(&s, &p, 0);
  f = E1_FEHLER_KEINER;
  int32_t ist = 2000;
  for (t = 1000; t < 10u * p.aufheiz_fenster_ms && ist < 5500; t += 1000) {
    if (t % (p.aufheiz_fenster_ms / 2) == 0) ist += p.aufheiz_anstieg_min_c100;
    f = e1_schutz_pruefen(&s, t, true, ist, 6000, 1000);
    if (f != E1_FEHLER_KEINER) break;
  }
  PRUEFE_GLEICH(f, E1_FEHLER_KEINER);

  /* Leistung schwankt um die Grenze: Fenster läuft weiter, Fehler kommt
   * (Review-Befund 6), nur später als bei voller Leistung. */
  e1_schutz_init(&s, &p, 0);
  f = E1_FEHLER_KEINER;
  for (t = 1000; t < 3u * p.aufheiz_fenster_ms && f == E1_FEHLER_KEINER; t += 1000) {
    const uint16_t leistung = (t / 1000u) % 2u ? 900u : 600u;
    f = e1_schutz_pruefen(&s, t, true, 3000, 6000, leistung);
  }
  PRUEFE_GLEICH(f, E1_FEHLER_HEIZUNG_WIRKUNGSLOS);
  PRUEFE(t > 1000u + p.aufheiz_fenster_ms);
  PRUEFE(t < 2u * p.aufheiz_fenster_ms);

  /* Wenig Leistung: erst nach entsprechend mehr Zeit. */
  e1_schutz_init(&s, &p, 0);
  f = E1_FEHLER_KEINER;
  for (t = 1000; t < 10u * p.aufheiz_fenster_ms && f == E1_FEHLER_KEINER; t += 1000) {
    f = e1_schutz_pruefen(&s, t, true, 3000, 6000, p.aufheiz_leistung_min / 4u);
  }
  PRUEFE_GLEICH(f, E1_FEHLER_HEIZUNG_WIRKUNGSLOS);
  PRUEFE_GLEICH(t, 1000u + 1000u + 4u * p.aufheiz_fenster_ms);

  /* Ohne Leistung (z. B. Messaussetzer) kein Fehler. */
  e1_schutz_init(&s, &p, 0);
  f = E1_FEHLER_KEINER;
  for (t = 1000; t < 3u * p.aufheiz_fenster_ms && f == E1_FEHLER_KEINER; t += 1000) {
    f = e1_schutz_pruefen(&s, t, true, 3000, 6000, 0);
  }
  PRUEFE_GLEICH(f, E1_FEHLER_KEINER);

  /* Nahe am Sollwert (im Band) wird nicht überwacht, auch bei voller Leistung. */
  e1_schutz_init(&s, &p, 0);
  f = E1_FEHLER_KEINER;
  for (t = 1000; t < 3u * p.aufheiz_fenster_ms; t += 1000) {
    f = e1_schutz_pruefen(&s, t, true, 6000 - p.aufheiz_band_c100, 6000, 1000);
    if (f != E1_FEHLER_KEINER) break;
  }
  PRUEFE_GLEICH(f, E1_FEHLER_KEINER);

  /* Zeitüberlauf des ms-Zählers. */
  e1_schutz_init(&s, &p, 0xFFFFF000u);
  PRUEFE_GLEICH(e1_schutz_pruefen(&s, 0xFFFFF000u + 100u, false, 0, 0, 0), E1_FEHLER_KEINER);
  PRUEFE_GLEICH(e1_schutz_pruefen(&s, 0xFFFFF000u + p.sensor_timeout_ms + 1u, false, 0, 0, 0), E1_FEHLER_SENSOR);
  return pruefung_ende("test_schutz");
}
