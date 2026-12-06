/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef E1_REGLER_H
#define E1_REGLER_H

#include <stdint.h>

#include "e1/einheiten.h"

/*
 * PI-Temperaturregler mit Anti-Windup (bedingte Integration).
 * Ausgang: Heizleistung 0 .. E1_LEISTUNG_MAX Promille.
 * Die Standardwerte sind Platzhalter und müssen am Gerät eingestellt werden.
 */
typedef struct {
  /* Promille Heizleistung je 1 °C Regelabweichung, >= 0. */
  int32_t kp_promille_pro_grad;
  /* Promille je 1 °C Regelabweichung und Sekunde, >= 0. */
  int32_t ki_promille_pro_grad_s;
} e1_regler_param_t;

typedef struct {
  e1_regler_param_t param;
  /* Integralanteil in Millionstel (1 000 000 = volle Leistung). */
  int32_t integral_u;
} e1_regler_t;

/* Größere Zeitschritte werden auf diesen Wert begrenzt. */
#define E1_REGLER_DT_MAX_MS 5000u

void e1_regler_init(e1_regler_t *r, const e1_regler_param_t *param);
void e1_regler_reset(e1_regler_t *r);
uint16_t e1_regler_schritt(e1_regler_t *r, int32_t soll_c100,
                           int32_t ist_c100, uint32_t dt_ms);

#endif
