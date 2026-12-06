/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef E1_TOUCH_KAL_H
#define E1_TOUCH_KAL_H

#include <stdbool.h>
#include <stdint.h>

/*
 * Drei-Punkt-Kalibrierung für den resistiven Touch (affine Abbildung,
 * erfasst Maßstab, Versatz, Drehung und vertauschte Achsen):
 *   x = (a*rx + b*ry + c) / 65536,  y = (d*rx + e*ry + f) / 65536
 */
typedef struct {
  int32_t a, b, c, d, e, f;
} e1_touch_kal_t;

typedef struct {
  int32_t x, y;
} e1_punkt_t;

/* Ziele (Bildschirm) und gemessene Rohwerte je drei Punkte; false, wenn die
 * Punkte auf einer Linie liegen oder das Ergebnis unplausibel ist. */
bool e1_touch_kal_berechnen(e1_touch_kal_t *k, const e1_punkt_t ziel[3],
                            const e1_punkt_t roh[3]);
e1_punkt_t e1_touch_kal_anwenden(const e1_touch_kal_t *k, e1_punkt_t roh);
/* Grobe Standardabbildung 12-Bit-Rohwerte -> 480×320 bis zur Kalibrierung. */
void e1_touch_kal_standard(e1_touch_kal_t *k);

#endif
