/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "e1/kammer.h"
#include "e1/touch_kal.h"
#include "pruefung.h"

/* Gerät „verdreht“: Achsen vertauscht, gespiegelt, leicht gedreht. */
static e1_punkt_t roh_von(int32_t x, int32_t y) {
  e1_punkt_t r;
  r.x = 3900 - y * 11 + x / 40;
  r.y = 250 + x * 7 + y / 30;
  return r;
}

static void test_kalibrierung(void) {
  const e1_punkt_t ziel[3] = {{40, 30}, {440, 160}, {120, 290}};
  e1_punkt_t roh[3];
  for (unsigned i = 0; i < 3u; ++i) roh[i] = roh_von(ziel[i].x, ziel[i].y);
  e1_touch_kal_t k;
  PRUEFE(e1_touch_kal_berechnen(&k, ziel, roh));
  int32_t max_abw = 0;
  for (int32_t y = 0; y < 320; y += 16) {
    for (int32_t x = 0; x < 480; x += 16) {
      const e1_punkt_t p = e1_touch_kal_anwenden(&k, roh_von(x, y));
      const int32_t dx = p.x > x ? p.x - x : x - p.x, dy = p.y > y ? p.y - y : y - p.y;
      if (dx > max_abw) max_abw = dx;
      if (dy > max_abw) max_abw = dy;
    }
  }
  PRUEFE(max_abw <= 2);
  /* Punkte auf einer Linie werden abgelehnt */
  const e1_punkt_t linie[3] = {{100, 100}, {200, 200}, {300, 300}};
  const e1_touch_kal_t vorher = k;
  PRUEFE(!e1_touch_kal_berechnen(&k, ziel, linie));
  PRUEFE_GLEICH(k.a, vorher.a);
  /* Standardabbildung */
  e1_touch_kal_standard(&k);
  const e1_punkt_t m = e1_touch_kal_anwenden(&k, (e1_punkt_t){2048, 2048});
  PRUEFE_GLEICH(m.x, 240);
  PRUEFE_GLEICH(m.y, 160);
}

int main(void) {
  test_kalibrierung();
  return pruefung_ende("test_touch");
}
