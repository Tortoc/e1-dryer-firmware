/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "e1/speicher.h"

#include <string.h>

#define MAGIC 0x54533145u /* "E1ST" */
#define KOPF 12u

uint32_t e1_crc32_weiter(uint32_t crc, const uint8_t *daten, uint32_t n) {
  for (uint32_t i = 0; i < n; ++i) {
    crc ^= daten[i];
    for (unsigned b = 0; b < 8u; ++b) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
  }
  return crc;
}

uint32_t e1_crc32(const uint8_t *daten, uint32_t n) {
  return ~e1_crc32_weiter(0xFFFFFFFFu, daten, n);
}

static uint32_t r32(const uint8_t *p) {
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static void w32(uint8_t *p, uint32_t v) {
  for (unsigned i = 0; i < 4u; ++i) p[i] = (uint8_t)(v >> (8u * i));
}

/* Liest eine Kopie; true und Folgenummer bei gültigem Datensatz passender Länge. */
static bool kopie_lesen(e1_speicher_t *s, unsigned slot, uint8_t *puffer, uint16_t laenge,
                        uint32_t *folge) {
  const uint32_t adr = s->basis + slot * E1_SPEICHER_SEKTOR;
  const uint32_t gesamt = KOPF + laenge + 4u;
  if (!s->lesen(s->ctx, adr, puffer, gesamt)) return false;
  if (r32(puffer) != MAGIC) return false;
  if ((uint32_t)(puffer[8] | (puffer[9] << 8)) != laenge) return false;
  if (r32(&puffer[KOPF + laenge]) != e1_crc32(&puffer[4], KOPF - 4u + laenge)) return false;
  *folge = r32(&puffer[4]);
  return true;
}

bool e1_speicher_laden(e1_speicher_t *s, uint8_t *daten, uint16_t laenge) {
  uint8_t a[KOPF + E1_SPEICHER_MAX + 4u];
  uint8_t b[KOPF + E1_SPEICHER_MAX + 4u];
  s->aktiv = -1;
  s->folge = 0;
  if (laenge == 0u || laenge > E1_SPEICHER_MAX) return false;
  uint32_t fa = 0, fb = 0;
  const bool ga = kopie_lesen(s, 0, a, laenge, &fa);
  const bool gb = kopie_lesen(s, 1, b, laenge, &fb);
  if (!ga && !gb) return false;
  const bool nimm_b = gb && (!ga || (int32_t)(fb - fa) > 0);
  memcpy(daten, nimm_b ? &b[KOPF] : &a[KOPF], laenge);
  s->aktiv = nimm_b ? 1 : 0;
  s->folge = nimm_b ? fb : fa;
  return true;
}

bool e1_speicher_sichern(e1_speicher_t *s, const uint8_t *daten, uint16_t laenge) {
  if (laenge == 0u || laenge > E1_SPEICHER_MAX) return false;
  uint8_t p[KOPF + E1_SPEICHER_MAX + 4u];
  const unsigned ziel = s->aktiv == 0 ? 1u : 0u;
  const uint32_t adr = s->basis + ziel * E1_SPEICHER_SEKTOR;
  const uint32_t folge = s->folge + 1u;
  w32(p, MAGIC);
  w32(&p[4], folge);
  p[8] = (uint8_t)laenge;
  p[9] = (uint8_t)(laenge >> 8);
  p[10] = 0;
  p[11] = 0;
  memcpy(&p[KOPF], daten, laenge);
  w32(&p[KOPF + laenge], e1_crc32(&p[4], KOPF - 4u + laenge));
  const uint32_t gesamt = KOPF + laenge + 4u;
  if (!s->loeschen(s->ctx, adr)) return false;
  if (!s->schreiben(s->ctx, adr, p, gesamt)) return false;
  uint8_t pruef[KOPF + E1_SPEICHER_MAX + 4u];
  if (!s->lesen(s->ctx, adr, pruef, gesamt) || memcmp(p, pruef, gesamt) != 0) return false;
  s->aktiv = (int8_t)ziel;
  s->folge = folge;
  return true;
}
