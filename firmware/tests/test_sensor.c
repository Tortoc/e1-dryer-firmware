/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <math.h>
#include <stdint.h>

#include "e1/sensor.h"
#include "pruefung.h"

static e1_sensor_status_t lies(uint16_t t, uint16_t rf, e1_messwert_t *w) {
  const uint8_t roh[4] = {(uint8_t)(t >> 8), (uint8_t)t, (uint8_t)(rf >> 8), (uint8_t)rf};
  return e1_sensor_umrechnen(roh, w);
}

int main(void) {
  e1_messwert_t w = {-1, -1};

  PRUEFE_GLEICH(lies(0x8000, 0x8000, &w), E1_SENSOR_OK);
  PRUEFE_GLEICH(w.temperatur_c100, 4250);
  PRUEFE_GLEICH(w.feuchte_p100, 5000);

  PRUEFE_GLEICH(lies(0x4000, 0x0000, &w), E1_SENSOR_OK);
  PRUEFE_GLEICH(w.temperatur_c100, 125);
  PRUEFE_GLEICH(w.feuchte_p100, 0);

  /* Keine Antwort: Wert bleibt unverändert. */
  w.temperatur_c100 = 1234;
  PRUEFE_GLEICH(lies(0xFFFF, 0xFFFF, &w), E1_SENSOR_KEINE_ANTWORT);
  PRUEFE_GLEICH(lies(0x0000, 0x0000, &w), E1_SENSOR_KEINE_ANTWORT);
  PRUEFE_GLEICH(w.temperatur_c100, 1234);

  /* Original lieferte für ff ff ff ff 124 °C ohne Fehler; hier zu heiß
   * (zählt als Übertemperatur) bzw. zu kalt (unplausibel). */
  PRUEFE_GLEICH(lies(0xFFFC, 0x1000, &w), E1_SENSOR_ZU_HEISS);
  PRUEFE_GLEICH(lies(0x1000, 0x1000, &w), E1_SENSOR_UNPLAUSIBEL);
  PRUEFE_GLEICH(w.temperatur_c100, 1234);
  /* Grenze 120 °C: raw 0xF842 ergibt 120,00 °C, 0xF843 liegt darüber. */
  PRUEFE_GLEICH(lies(0xF842, 0x1000, &w), E1_SENSOR_OK);
  PRUEFE_GLEICH(w.temperatur_c100, 12000);
  PRUEFE_GLEICH(lies(0xF843, 0x1000, &w), E1_SENSOR_ZU_HEISS);

  /* Festhängender Sensor: nur im Heizbetrieb, nur bei byte-gleichen Werten. */
  e1_sensor_wache_t wa = {{0}, 0, false};
  const uint8_t a[4] = {0x80, 0x00, 0x40, 0x00};
  const uint8_t b[4] = {0x80, 0x01, 0x40, 0x00};
  PRUEFE(!e1_sensor_eingefroren(&wa, a, false, 0));
  PRUEFE(!e1_sensor_eingefroren(&wa, a, false, 10u * E1_SENSOR_EINGEFROREN_MS));
  PRUEFE(!e1_sensor_eingefroren(&wa, a, true, 1000));
  PRUEFE(!e1_sensor_eingefroren(&wa, a, true, 999u + E1_SENSOR_EINGEFROREN_MS));
  PRUEFE(e1_sensor_eingefroren(&wa, a, true, 1000u + E1_SENSOR_EINGEFROREN_MS));
  /* Ein geändertes Bit setzt die Zeit zurück. */
  PRUEFE(!e1_sensor_eingefroren(&wa, b, true, 2000u + E1_SENSOR_EINGEFROREN_MS));
  PRUEFE(!e1_sensor_eingefroren(&wa, b, true, 1999u + 2u * E1_SENSOR_EINGEFROREN_MS));
  PRUEFE(e1_sensor_eingefroren(&wa, b, true, 2000u + 2u * E1_SENSOR_EINGEFROREN_MS));
  /* Ende des Heizbetriebs setzt zurück. */
  PRUEFE(!e1_sensor_eingefroren(&wa, b, false, 3000u + 2u * E1_SENSOR_EINGEFROREN_MS));
  PRUEFE(!e1_sensor_eingefroren(&wa, b, true, 4000u + 2u * E1_SENSOR_EINGEFROREN_MS));

  /* Gesamter Rohwertebereich: höchstens 1 Hundertstel unter der exakten
   * Formel (Abschneiden), und ganzzahlige °C wie im Original. */
  for (uint32_t raw = 0; raw <= 0xFFFFu; ++raw) {
    e1_messwert_t m;
    if (lies((uint16_t)raw, 0x1234, &m) != E1_SENSOR_OK) continue;
    const double exakt = raw * 16500.0 / 65536.0 - 4000.0;
    const double d = exakt - (double)m.temperatur_c100;
    PRUEFE(d >= 0.0 && d < 1.0);
    const int32_t original_grad = ((int32_t)((raw * 16500u) >> 16) - 4000) / 100;
    PRUEFE_GLEICH(m.temperatur_c100 / 100, original_grad);
  }
  return pruefung_ende("test_sensor");
}
