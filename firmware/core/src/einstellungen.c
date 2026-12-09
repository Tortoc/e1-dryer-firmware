/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "e1/einstellungen.h"

#include <string.h>

#include "e1/kammer.h"

const uint8_t e1_einst_display_aus_min[E1_EINST_DISPLAY_AUS_STUFEN] = {0, 1, 5, 10, 30};

void e1_einstellungen_standard(e1_einstellungen_t *e) {
  memset(e, 0, sizeof *e);
  e->sprache = 0;
  e->fahrenheit = false;
  e->box_erkennung = true;
  e->silent = false;
  e->display_aus_min = 0;
  e->temp_schritt_c = 5;
  e->zeit_schritt_min = 30;
  for (unsigned i = 0; i < E1_EINST_KAMMERN; ++i) {
    e->vorgabe[i].soll_c100 = 5000;
    e->vorgabe[i].dauer_min = 360; /* PLA-Voreinstellung: 50 °C · 6 h */
  }
  e->touch_kalibriert = false;
  e1_touch_kal_standard(&e->touch);
}

bool e1_einstellungen_pruefen(e1_einstellungen_t *e) {
  e1_einstellungen_t s;
  e1_einstellungen_standard(&s);
  bool ok = true;
  if (e->sprache >= E1_EINST_SPRACHEN) {
    e->sprache = s.sprache;
    ok = false;
  }
  bool stufe = false;
  for (unsigned i = 0; i < E1_EINST_DISPLAY_AUS_STUFEN; ++i) {
    stufe = stufe || e->display_aus_min == e1_einst_display_aus_min[i];
  }
  if (!stufe) {
    e->display_aus_min = s.display_aus_min;
    ok = false;
  }
  if (e->temp_schritt_c != 1u && e->temp_schritt_c != 5u) {
    e->temp_schritt_c = s.temp_schritt_c;
    ok = false;
  }
  if (e->zeit_schritt_min != 10u && e->zeit_schritt_min != 30u) {
    e->zeit_schritt_min = s.zeit_schritt_min;
    ok = false;
  }
  for (unsigned i = 0; i < E1_EINST_KAMMERN; ++i) {
    e1_vorgabe_t *v = &e->vorgabe[i];
    if (v->soll_c100 < E1_SOLL_MIN_C100 || v->soll_c100 > E1_SOLL_MAX_C100 ||
        v->dauer_min == 0u || v->dauer_min > E1_DAUER_MAX_MIN) {
      *v = s.vorgabe[i];
      ok = false;
    }
  }
  if (e->touch_kalibriert && (e->touch.a == 0 && e->touch.b == 0)) {
    e->touch_kalibriert = false;
    e->touch = s.touch;
    ok = false;
  }
  return ok;
}

static void w32(uint8_t *p, uint32_t v) {
  p[0] = (uint8_t)v;
  p[1] = (uint8_t)(v >> 8);
  p[2] = (uint8_t)(v >> 16);
  p[3] = (uint8_t)(v >> 24);
}

static uint32_t r32(const uint8_t *p) {
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

void e1_einstellungen_packen(const e1_einstellungen_t *e, uint8_t p[E1_EINST_GROESSE]) {
  memset(p, 0, E1_EINST_GROESSE);
  p[0] = E1_EINST_FORMAT;
  p[1] = e->sprache;
  p[2] = (uint8_t)((e->fahrenheit ? 1u : 0u) |
                   (e->box_erkennung ? 4u : 0u) | (e->silent ? 8u : 0u) |
                   (e->touch_kalibriert ? 32u : 0u) | (e->temp_schritt_c == 1u ? 64u : 0u) |
                   (e->zeit_schritt_min == 10u ? 128u : 0u));
  /* Bit 2: früher Zeitformat 12 h (entfernt 2026-12-09, ohne Wirkung), frei.
   * Bit 16 und p[4..7]: früher Auto-Trocknen (entfernt 2026-11-18), frei.
   * Bit 64 = Temperaturschritt 1 °C, Bit 128 = Zeitschritt 10 min (ab 0.21.0);
   * in älteren Ständen 0 = Standard 5 °C bzw. 30 min. */
  p[3] = e->display_aus_min; /* in älteren Ständen 0 = nie */
  for (unsigned i = 0; i < E1_EINST_KAMMERN; ++i) {
    w32(&p[8 + 8 * i], (uint32_t)e->vorgabe[i].soll_c100);
    w32(&p[12 + 8 * i], e->vorgabe[i].dauer_min);
  }
  const int32_t t[6] = {e->touch.a, e->touch.b, e->touch.c, e->touch.d, e->touch.e, e->touch.f};
  for (unsigned i = 0; i < 6u; ++i) w32(&p[24 + 4 * i], (uint32_t)t[i]);
}

bool e1_einstellungen_entpacken(e1_einstellungen_t *e, const uint8_t p[E1_EINST_GROESSE]) {
  if (p[0] != E1_EINST_FORMAT) return false;
  e->sprache = p[1];
  e->fahrenheit = (p[2] & 1u) != 0u;
  e->box_erkennung = (p[2] & 4u) != 0u;
  e->silent = (p[2] & 8u) != 0u;
  e->touch_kalibriert = (p[2] & 32u) != 0u;
  e->temp_schritt_c = (p[2] & 64u) != 0u ? 1u : 5u;
  e->zeit_schritt_min = (p[2] & 128u) != 0u ? 10u : 30u;
  e->display_aus_min = p[3];
  for (unsigned i = 0; i < E1_EINST_KAMMERN; ++i) {
    e->vorgabe[i].soll_c100 = (int32_t)r32(&p[8 + 8 * i]);
    e->vorgabe[i].dauer_min = r32(&p[12 + 8 * i]);
  }
  e->touch.a = (int32_t)r32(&p[24]);
  e->touch.b = (int32_t)r32(&p[28]);
  e->touch.c = (int32_t)r32(&p[32]);
  e->touch.d = (int32_t)r32(&p[36]);
  e->touch.e = (int32_t)r32(&p[40]);
  e->touch.f = (int32_t)r32(&p[44]);
  return true;
}

bool e1_einstellungen_gleich(const e1_einstellungen_t *a, const e1_einstellungen_t *b) {
  uint8_t pa[E1_EINST_GROESSE], pb[E1_EINST_GROESSE];
  e1_einstellungen_packen(a, pa);
  e1_einstellungen_packen(b, pb);
  return memcmp(pa, pb, sizeof pa) == 0;
}
