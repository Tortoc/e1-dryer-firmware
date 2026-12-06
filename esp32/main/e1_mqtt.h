/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef E1_MQTT_H
#define E1_MQTT_H

#include <stdbool.h>

#include "e1_einstellungen.h"

/*
 * MQTT mit Home-Assistant-Discovery (nur wenn eine URI eingestellt ist).
 * Themen unter e1/<id> (id = letzte 3 MAC-Bytes):
 *   status            Status-JSON (e1_json), retained, alle 5 s
 *   verfuegbar        online/offline (Last Will)
 *   box<k>/befehl     start|pause|weiter|stopp|quittieren
 *   box<k>/soll/setzen, box<k>/dauer/setzen   Vorgabe für „start“ (°C, min)
 *   box<k>/soll, box<k>/dauer                 aktuelle Vorgabe (retained)
 */
void e1_mqtt_start(const e1_einstellungen_t *e);
bool e1_mqtt_verbunden(void);

#endif
