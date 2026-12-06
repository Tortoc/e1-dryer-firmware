/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef E1_SZENARIO_H
#define E1_SZENARIO_H

/* Simulierter E1: echte Anwendung (e1_app) auf der PC-HAL (hal_sim). */
#include <stdbool.h>
#include <stdint.h>

#include "e1_app.h"
#include "hal_sim.h"

typedef struct {
  e1_app_t app;
} e1_szenario_t;

/* LVGL-Display muss existieren. Läuft danach 200 ms (erste Messung). */
void e1_szenario_init(e1_szenario_t *s, double t_start, const char *version);
/* Wie Geräteneustart: Flash bleibt, Anwendung neu. */
void e1_szenario_neustart(e1_szenario_t *s, const char *version);
/* Simulationszeit in 10-ms-Schritten vorrücken. */
void e1_szenario_laufen(e1_szenario_t *s, uint32_t dauer_ms);

#endif
