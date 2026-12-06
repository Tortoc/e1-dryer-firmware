/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef E1_HEIZTAKT_H
#define E1_HEIZTAKT_H

#include <stdbool.h>
#include <stdint.h>

#include "e1/einheiten.h"

/*
 * Schwingungspaketsteuerung für die Triac-Heizung (MOC3063 schaltet im
 * Nulldurchgang): Die Leistung in Promille wird per Sigma-Delta gleichmäßig
 * auf einzelne Takte verteilt. Pro Takt (z. B. je Netzhalbwelle oder festem
 * Timerintervall) einmal aufrufen; true = in diesem Takt einschalten.
 * Über 1000 Takte ist die Zahl der Einschalttakte genau gleich der Leistung.
 */
typedef struct {
  uint16_t akku;
} e1_heiztakt_t;

void e1_heiztakt_init(e1_heiztakt_t *t);
bool e1_heiztakt_schritt(e1_heiztakt_t *t, uint16_t leistung_promille);

#endif
