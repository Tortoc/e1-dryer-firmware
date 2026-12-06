/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "e1/touch_kal.h"

static int64_t teile(int64_t zaehler, int64_t nenner) {
  /* gerundete Division */
  if ((zaehler < 0) != (nenner < 0)) return (zaehler - nenner / 2) / nenner;
  return (zaehler + nenner / 2) / nenner;
}

static void achse(const e1_punkt_t r[3], const int64_t z[3], int64_t det, int32_t *ka,
                  int32_t *kb, int32_t *kc) {
  const int64_t x0 = r[0].x, x1 = r[1].x, x2 = r[2].x;
  const int64_t y0 = r[0].y, y1 = r[1].y, y2 = r[2].y;
  const int64_t na = z[0] * (y1 - y2) - z[1] * (y0 - y2) + z[2] * (y0 - y1);
  const int64_t nb = x0 * (z[1] - z[2]) - x1 * (z[0] - z[2]) + x2 * (z[0] - z[1]);
  const int64_t nc = x0 * (y1 * z[2] - y2 * z[1]) - x1 * (y0 * z[2] - y2 * z[0]) +
                     x2 * (y0 * z[1] - y1 * z[0]);
  *ka = (int32_t)teile(na * 65536, det);
  *kb = (int32_t)teile(nb * 65536, det);
  *kc = (int32_t)teile(nc * 65536, det);
}

bool e1_touch_kal_berechnen(e1_touch_kal_t *k, const e1_punkt_t ziel[3],
                            const e1_punkt_t roh[3]) {
  const int64_t det = (int64_t)roh[0].x * (roh[1].y - roh[2].y) -
                      (int64_t)roh[1].x * (roh[0].y - roh[2].y) +
                      (int64_t)roh[2].x * (roh[0].y - roh[1].y);
  if (det > -10000 && det < 10000) return false; /* fast auf einer Linie */
  const int64_t zx[3] = {ziel[0].x, ziel[1].x, ziel[2].x};
  const int64_t zy[3] = {ziel[0].y, ziel[1].y, ziel[2].y};
  e1_touch_kal_t neu;
  achse(roh, zx, det, &neu.a, &neu.b, &neu.c);
  achse(roh, zy, det, &neu.d, &neu.e, &neu.f);
  for (unsigned i = 0; i < 3u; ++i) {
    const e1_punkt_t p = e1_touch_kal_anwenden(&neu, roh[i]);
    const int32_t dx = p.x - ziel[i].x, dy = p.y - ziel[i].y;
    if (dx > 3 || dx < -3 || dy > 3 || dy < -3) return false;
  }
  *k = neu;
  return true;
}

e1_punkt_t e1_touch_kal_anwenden(const e1_touch_kal_t *k, e1_punkt_t roh) {
  e1_punkt_t p;
  p.x = (int32_t)(((int64_t)k->a * roh.x + (int64_t)k->b * roh.y + k->c + 32768) >> 16);
  p.y = (int32_t)(((int64_t)k->d * roh.x + (int64_t)k->e * roh.y + k->f + 32768) >> 16);
  return p;
}

void e1_touch_kal_standard(e1_touch_kal_t *k) {
  k->a = 480 * 16; /* 480 / 4096 * 65536 */
  k->b = 0;
  k->c = 0;
  k->d = 0;
  k->e = 320 * 16;
  k->f = 0;
}
