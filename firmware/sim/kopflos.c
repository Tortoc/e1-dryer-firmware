/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "kopflos.h"

#include <stdio.h>
#include <string.h>

#define BREITE 480
#define HOEHE 320

static uint16_t bild[BREITE * HOEHE];
static uint8_t puffer[BREITE * 40 * 2];
static uint32_t ticks = 0;

static uint32_t tick_lesen(void) { return ticks; }

static void ausgeben(lv_display_t *d, const lv_area_t *a, uint8_t *px) {
  const int32_t b = a->x2 - a->x1 + 1;
  for (int32_t y = a->y1; y <= a->y2; ++y) {
    memcpy(&bild[y * BREITE + a->x1], px + (size_t)((y - a->y1) * b) * 2u, (size_t)b * 2u);
  }
  lv_display_flush_ready(d);
}

lv_display_t *e1_kopflos_init(void) {
  lv_init();
  lv_tick_set_cb(tick_lesen);
  lv_display_t *d = lv_display_create(BREITE, HOEHE);
  lv_display_set_color_format(d, LV_COLOR_FORMAT_RGB565);
  lv_display_set_buffers(d, puffer, NULL, sizeof puffer, LV_DISPLAY_RENDER_MODE_PARTIAL);
  lv_display_set_flush_cb(d, ausgeben);
  return d;
}

void e1_kopflos_zeit(uint32_t ms) {
  ticks += ms;
  lv_timer_handler();
}

void e1_kopflos_zeichnen(void) {
  lv_obj_invalidate(lv_screen_active());
  lv_obj_invalidate(lv_layer_top());
  lv_refr_now(NULL);
}

int e1_kopflos_ppm(const char *pfad) {
  FILE *f = fopen(pfad, "wb");
  if (!f) return -1;
  fprintf(f, "P6\n%d %d\n255\n", BREITE, HOEHE);
  for (size_t i = 0; i < (size_t)BREITE * HOEHE; ++i) {
    const uint16_t p = bild[i];
    const uint8_t rgb[3] = {(uint8_t)(((p >> 11) & 0x1Fu) * 255u / 31u),
                            (uint8_t)(((p >> 5) & 0x3Fu) * 255u / 63u),
                            (uint8_t)((p & 0x1Fu) * 255u / 31u)};
    fwrite(rgb, 1, 3, f);
  }
  return fclose(f);
}
