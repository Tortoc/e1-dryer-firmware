/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "e1/kennblock.h"

#include <string.h>

#include "e1/speicher.h"

static uint32_t r32(const uint8_t *p) {
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint16_t r16(const uint8_t *p) { return (uint16_t)(p[0] | (p[1] << 8)); }

const char *e1_kb_text(e1_kb_ergebnis_t e) {
  switch (e) {
    case E1_KB_OK: return "ok";
    case E1_KB_LEER: return "leer";
    case E1_KB_KENNUNG: return "kein Kennblock";
    case E1_KB_ART: return "falsche Art/Adresse";
    case E1_KB_LAENGE: return "Laenge ungueltig";
    case E1_KB_CRC: return "CRC falsch";
    default: return "?";
  }
}

e1_kb_ergebnis_t e1_kennblock_lesen(const uint8_t *p, e1_bild_art_t art, uint32_t adresse,
                                    uint32_t max, e1_kennblock_t *kb) {
  kb->magie = r32(p);
  kb->format = r16(p + 4);
  kb->art = r16(p + 6);
  kb->laenge = r32(p + 8);
  kb->crc = r32(p + 12);
  kb->adresse = r32(p + 16);
  memcpy(kb->version, p + 20, sizeof kb->version);
  kb->version[sizeof kb->version - 1] = 0;
  if (kb->magie == 0xFFFFFFFFu && kb->laenge == 0xFFFFFFFFu) return E1_KB_LEER;
  if (kb->magie != E1_KENNBLOCK_MAGIE || kb->format != E1_KENNBLOCK_FORMAT) return E1_KB_KENNUNG;
  if (kb->art != (uint16_t)art || kb->adresse != adresse) return E1_KB_ART;
  if (kb->laenge < E1_KENNBLOCK_OFFSET + E1_KENNBLOCK_GROESSE || kb->laenge > max ||
      (kb->laenge & 3u)) {
    return E1_KB_LAENGE;
  }
  return E1_KB_OK;
}

uint32_t e1_kennblock_crc_weiter(uint32_t zustand, uint32_t pos, const uint8_t *d, uint32_t n) {
  /* Bereich vor, im und nach dem CRC-Feld getrennt rechnen */
  static const uint8_t null[4] = {0, 0, 0, 0};
  const uint32_t a = E1_KENNBLOCK_CRC_POS, b = E1_KENNBLOCK_CRC_POS + 4u;
  while (n) {
    uint32_t teil;
    if (pos < a) {
      teil = a - pos < n ? a - pos : n;
      zustand = e1_crc32_weiter(zustand, d, teil);
    } else if (pos < b) {
      teil = b - pos < n ? b - pos : n;
      zustand = e1_crc32_weiter(zustand, null, teil);
    } else {
      teil = n;
      zustand = e1_crc32_weiter(zustand, d, teil);
    }
    pos += teil;
    d += teil;
    n -= teil;
  }
  return zustand;
}

void e1_bildpruef_start(e1_bildpruef_t *p, uint32_t groesse) {
  p->groesse = groesse;
  p->pos = 0;
  p->crc = 0xFFFFFFFFu;
  memset(p->kopf, 0, sizeof p->kopf);
}

void e1_bildpruef_daten(e1_bildpruef_t *p, const uint8_t *d, uint32_t n) {
  for (uint32_t i = 0; i < n; ++i) {
    const uint32_t q = p->pos + i;
    if (q >= E1_KENNBLOCK_OFFSET && q < E1_KENNBLOCK_OFFSET + E1_KENNBLOCK_GROESSE) {
      p->kopf[q - E1_KENNBLOCK_OFFSET] = d[i];
    }
  }
  p->crc = e1_kennblock_crc_weiter(p->crc, p->pos, d, n);
  p->pos += n;
}

e1_kb_ergebnis_t e1_bildpruef_ende(e1_bildpruef_t *p, e1_bild_art_t art, uint32_t adresse,
                                   uint32_t max, e1_kennblock_t *kb) {
  if (p->pos != p->groesse || p->groesse < E1_KENNBLOCK_OFFSET + E1_KENNBLOCK_GROESSE) {
    return E1_KB_LAENGE;
  }
  const e1_kb_ergebnis_t e = e1_kennblock_lesen(p->kopf, art, adresse, max, kb);
  if (e != E1_KB_OK) return e;
  if (kb->laenge != p->groesse) return E1_KB_LAENGE;
  return ~p->crc == kb->crc ? E1_KB_OK : E1_KB_CRC;
}

e1_kb_ergebnis_t e1_kennblock_pruefen(const uint8_t *bild, e1_bild_art_t art, uint32_t adresse,
                                      uint32_t max, e1_kennblock_t *kb) {
  if (max < E1_KENNBLOCK_OFFSET + E1_KENNBLOCK_GROESSE) return E1_KB_LAENGE;
  const e1_kb_ergebnis_t e = e1_kennblock_lesen(bild + E1_KENNBLOCK_OFFSET, art, adresse, max, kb);
  if (e != E1_KB_OK) return e;
  const uint32_t crc = ~e1_kennblock_crc_weiter(0xFFFFFFFFu, 0, bild, kb->laenge);
  return crc == kb->crc ? E1_KB_OK : E1_KB_CRC;
}
