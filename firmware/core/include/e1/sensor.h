/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef E1_SENSOR_H
#define E1_SENSOR_H

#include <stdbool.h>
#include <stdint.h>

#include "e1/einheiten.h"

/*
 * Umrechnung der 4 Rohbytes des Temperatur-/Feuchtesensors
 * (Temperatur High/Low, Feuchte High/Low, wie in der Originalfirmware gelesen).
 * Die Formel entspricht der Originalfirmware 1.2.0 und dem HDC1080-Datenblatt:
 *   T  = raw * 165 / 2^16 - 40 °C
 *   rF = raw * 100 / 2^16 %
 * Der Sensortyp selbst ist noch nicht am Gerät bestätigt.
 *
 * Anders als das Original werden offensichtlich ungültige Antworten erkannt.
 */

/* Plausibilitätsbereich für die Trockenkammer (eigene Festlegung). */
#define E1_SENSOR_T_MIN_C100 (-2000)
#define E1_SENSOR_T_MAX_C100 12000

typedef enum {
  E1_SENSOR_OK = 0,
  /* Alle Bytes 0xFF oder 0x00: Leitung offen bzw. kurzgeschlossen. */
  E1_SENSOR_KEINE_ANTWORT,
  /* Temperatur unter dem Plausibilitätsbereich. */
  E1_SENSOR_UNPLAUSIBEL,
  /* Temperatur über dem Plausibilitätsbereich: gilt als Übertemperatur, auch
   * wenn der Wert nicht echt sein muss (Review-Befund 12). */
  E1_SENSOR_ZU_HEISS
} e1_sensor_status_t;

typedef struct {
  int32_t temperatur_c100;
  int32_t feuchte_p100;
} e1_messwert_t;

/* Schreibt *wert nur bei E1_SENSOR_OK. */
e1_sensor_status_t e1_sensor_umrechnen(const uint8_t roh[4],
                                       e1_messwert_t *wert);

/*
 * Festhängender Sensor: Ein arbeitender Sensor rauscht in den unteren Bits.
 * Liefert er im Heizbetrieb E1_SENSOR_EINGEFROREN_MS lang byte-gleiche
 * Rohwerte (Temperatur und Feuchte), gilt die Messung als ungültig; die
 * Schutzlogik meldet dann einen Sensorfehler. Die Zeit ist ein Platzhalter,
 * das Rauschverhalten ist am Gerät zu bestätigen.
 */
#define E1_SENSOR_EINGEFROREN_MS 120000u

typedef struct {
  uint8_t roh[4];
  uint32_t seit_ms;
  bool aktiv;
} e1_sensor_wache_t;

/* Je gelesener Rohwert aufrufen; true = eingefroren. Außerhalb des
 * Heizbetriebs wird nichts überwacht. */
bool e1_sensor_eingefroren(e1_sensor_wache_t *w, const uint8_t roh[4], bool heizbetrieb,
                           uint32_t jetzt_ms);

#endif
