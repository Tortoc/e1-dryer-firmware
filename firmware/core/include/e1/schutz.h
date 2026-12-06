/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef E1_SCHUTZ_H
#define E1_SCHUTZ_H

#include <stdbool.h>
#include <stdint.h>

#include "e1/einheiten.h"

/*
 * Schutzüberwachung einer Kammer. Fehlt in der Originalfirmware 1.2.0
 * weitgehend (siehe analysis/). Erkennt:
 *  - Sensorfehler: länger als sensor_timeout_ms keine gültige Messung
 *  - Übertemperatur: über der absoluten Grenze, oder (im Heizbetrieb) mehr
 *    als ueberschwinger_max_c100 über dem Sollwert, sobald die Temperatur
 *    einmal im zulässigen Bereich war (Start mit noch heißer Kammer ist erlaubt)
 *  - Wirkungslose Heizung (Thermal Runaway): Temperatur mehr als
 *    aufheiz_band_c100 unter Soll und kein Anstieg um
 *    aufheiz_anstieg_min_c100, obwohl seit Fensterbeginn mindestens
 *    aufheiz_fenster_ms vergangen sind und dabei mindestens so viel Energie
 *    ausgegeben wurde wie aufheiz_fenster_ms lang mit aufheiz_leistung_min
 *    (Heizung defekt/abgefallen oder Sensor nicht mehr in der Kammer).
 *    Schwankt die Leistung um aufheiz_leistung_min, verlängert sich das
 *    Fenster nur, statt neu zu beginnen (Review-Befund 6).
 */
typedef enum {
  E1_FEHLER_KEINER = 0,
  E1_FEHLER_SENSOR,
  E1_FEHLER_UEBERTEMPERATUR,
  E1_FEHLER_HEIZUNG_WIRKUNGSLOS
} e1_fehler_t;

typedef struct {
  int32_t t_absolut_max_c100;
  int32_t ueberschwinger_max_c100;
  uint32_t sensor_timeout_ms;
  uint16_t aufheiz_leistung_min;
  int32_t aufheiz_band_c100;
  uint32_t aufheiz_fenster_ms;
  int32_t aufheiz_anstieg_min_c100;
} e1_schutz_param_t;

typedef struct {
  e1_schutz_param_t param;
  uint32_t letzte_gueltige_ms;
  bool ueberschwinger_scharf;
  bool fenster_aktiv;
  uint32_t fenster_start_ms;
  int32_t fenster_ref_c100;
  uint64_t fenster_energie; /* Promille * ms seit Fensterbeginn */
  uint32_t letzter_ms;      /* letzter Aufruf */
} e1_schutz_t;

void e1_schutz_init(e1_schutz_t *s, const e1_schutz_param_t *param,
                    uint32_t jetzt_ms);
/* Setzt alle Zeitfenster zurück (z. B. beim Start eines Trocknungslaufs). */
void e1_schutz_neustart(e1_schutz_t *s, uint32_t jetzt_ms);
/*
 * Einmal je Zyklus aufrufen. soll_c100 <= 0 bedeutet "kein Heizbetrieb"
 * (dann nur Sensor- und absolute Temperaturprüfung). leistung_promille ist
 * die seit dem letzten Aufruf tatsächlich ausgegebene Heizleistung.
 */
e1_fehler_t e1_schutz_pruefen(e1_schutz_t *s, uint32_t jetzt_ms,
                              bool messung_gueltig, int32_t ist_c100,
                              int32_t soll_c100, uint16_t leistung_promille);

#endif
