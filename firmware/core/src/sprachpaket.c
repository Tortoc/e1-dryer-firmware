/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "e1/sprachpaket.h"

#include <string.h>

#include "e1/speicher.h"

#define KOPF 24u
#define EINTRAG 8u

static uint16_t r16(const uint8_t *p) {
  return (uint16_t)((uint16_t)p[0] | (uint16_t)((uint16_t)p[1] << 8));
}
static uint32_t r32(const uint8_t *p) {
  return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

bool e1_sprachpaket_pruefen(e1_sprachpaket_t *p, e1_sprachpaket_lesen_t lesen, void *ctx,
                            uint32_t verfuegbar, uint16_t sprachen, uint32_t texte) {
  if (!p) return false;
  memset(p, 0, sizeof *p);
  uint8_t h[KOPF];
  if (!lesen || verfuegbar < KOPF || !lesen(ctx, 0, h, sizeof h)) return false;
  const uint32_t laenge = r32(h + 12);
  if (memcmp(h, "E1LP", 4) || r16(h + 4) != 1u || !sprachen ||
      sprachen > E1_SPRACHPAKET_MAX_SPRACHEN || r16(h + 6) != sprachen || !texte ||
      texte > E1_SPRACHPAKET_MAX_TEXTE || r32(h + 8) != texte || r32(h + 20) != 0u ||
      laenge < KOPF + (uint32_t)sprachen * EINTRAG || laenge > verfuegbar ||
      laenge > E1_SPRACHPAKET_MAX) return false;
  uint8_t b[128];
  uint32_t crc = 0xffffffffu;
  for (uint32_t pos = KOPF; pos < laenge;) {
    uint32_t n = laenge - pos;
    if (n > sizeof b) n = sizeof b;
    if (!lesen(ctx, pos, b, n)) return false;
    crc = e1_crc32_weiter(crc, b, n);
    pos += n;
  }
  if (~crc != r32(h + 16)) return false;
  uint32_t erwartet = KOPF + (uint32_t)sprachen * EINTRAG;
  for (uint16_t i = 0; i < sprachen; ++i) {
    uint8_t e[EINTRAG];
    if (!lesen(ctx, KOPF + (uint32_t)i * EINTRAG, e, sizeof e)) return false;
    const uint32_t start = r32(e), n = r32(e + 4);
    if (start != erwartet || n < texte * 2u || n > laenge - erwartet) return false;
    erwartet += n;
  }
  if (erwartet != laenge) return false;
  p->lesen = lesen;
  p->ctx = ctx;
  p->laenge = laenge;
  p->sprachen = sprachen;
  p->texte = texte;
  return true;
}

bool e1_sprachpaket_laden(const e1_sprachpaket_t *p, uint16_t sprache, uint8_t *puffer,
                          uint32_t puffer_groesse, const char **texte, uint32_t texte_anzahl) {
  if (!p || !p->lesen || !puffer || !texte || sprache >= p->sprachen ||
      texte_anzahl != p->texte) return false;
  uint8_t e[EINTRAG];
  if (!p->lesen(p->ctx, KOPF + (uint32_t)sprache * EINTRAG, e, sizeof e)) return false;
  const uint32_t start = r32(e), n = r32(e + 4);
  if (start > p->laenge || n > p->laenge - start || n > puffer_groesse || n < p->texte * 2u ||
      !p->lesen(p->ctx, start, puffer, n)) return false;
  uint32_t pos = p->texte * 2u;
  for (uint32_t i = 0; i < p->texte; ++i) {
    if (pos >= n || r16(puffer + 2u * i) != pos || puffer[pos] == 0u) return false;
    texte[i] = (const char *)(puffer + pos);
    while (pos < n && puffer[pos] != 0u) ++pos;
    if (pos == n) return false;
    ++pos;
  }
  return pos == n;
}
