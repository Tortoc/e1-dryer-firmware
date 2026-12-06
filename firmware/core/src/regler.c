/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "e1/regler.h"

#define INTEGRAL_MAX 1000000

static int64_t begrenze(int64_t w, int64_t unten, int64_t oben) {
  if (w < unten) return unten;
  if (w > oben) return oben;
  return w;
}

void e1_regler_init(e1_regler_t *r, const e1_regler_param_t *param) {
  r->param = *param;
  if (r->param.kp_promille_pro_grad < 0) r->param.kp_promille_pro_grad = 0;
  if (r->param.ki_promille_pro_grad_s < 0) r->param.ki_promille_pro_grad_s = 0;
  e1_regler_reset(r);
}

void e1_regler_reset(e1_regler_t *r) { r->integral_u = 0; }

uint16_t e1_regler_schritt(e1_regler_t *r, int32_t soll_c100,
                           int32_t ist_c100, uint32_t dt_ms) {
  if (dt_ms > E1_REGLER_DT_MAX_MS) dt_ms = E1_REGLER_DT_MAX_MS;
  const int64_t fehler = (int64_t)soll_c100 - ist_c100; /* Hundertstel °C */
  const int64_t p = fehler * r->param.kp_promille_pro_grad / 100;
  /* (fehler/100 °C) * ki * (dt/1000 s) Promille = fehler*ki*dt/100 Millionstel */
  const int64_t di = fehler * r->param.ki_promille_pro_grad_s * (int64_t)dt_ms / 100;

  int64_t integral = begrenze((int64_t)r->integral_u + di, 0, INTEGRAL_MAX);
  int64_t u = p + integral / 1000;
  /* Anti-Windup: nicht weiter in die Sättigung integrieren. */
  if ((u > E1_LEISTUNG_MAX && di > 0) || (u < 0 && di < 0)) {
    integral = r->integral_u;
    u = p + integral / 1000;
  }
  r->integral_u = (int32_t)integral;
  return (uint16_t)begrenze(u, 0, E1_LEISTUNG_MAX);
}
