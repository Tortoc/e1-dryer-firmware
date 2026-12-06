/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef E1_ERSATZKAMMER_H
#define E1_ERSATZKAMMER_H

#include <stdbool.h>
#include <stdint.h>

/*
 * Einfache thermische Ersatzkammer für Simulator und Bildschirmfotos
 * (frei angenommen, keine Messung am Gerät):
 *   dT/dt = a * P/1000 - b * (T - T_umgebung)
 * Relative Feuchte sinkt mit der Temperatur und langsam durch Trocknung.
 */
typedef struct {
  double t;           /* °C */
  double umgebung;    /* °C */
  double a;           /* °C/s bei voller Leistung */
  double b;           /* 1/s */
  double feuchte_basis; /* % rF bei Umgebungstemperatur */
  bool heizung_defekt;  /* Heizung wirkt nicht */
  bool triac_dauer_an;  /* Heizung heizt immer (durchlegierter Triac) */
} e1_ersatzkammer_t;

void e1_ersatz_init(e1_ersatzkammer_t *e, double t_start);
void e1_ersatz_schritt(e1_ersatzkammer_t *e, uint16_t leistung_promille, double dt_s);
int32_t e1_ersatz_temperatur_c100(const e1_ersatzkammer_t *e);
int32_t e1_ersatz_feuchte_p100(const e1_ersatzkammer_t *e);

#endif
