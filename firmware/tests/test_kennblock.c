/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <string.h>

#include "e1/kennblock.h"
#include "e1/speicher.h"
#include "pruefung.h"

static uint8_t bild[4096];

static void w32(uint8_t *p, uint32_t v) {
  for (unsigned i = 0; i < 4u; ++i) p[i] = (uint8_t)(v >> (8u * i));
}

/* Baut ein Abbild wie werkzeuge/kennblock.py: Kennblock füllen, CRC über
 * das Abbild mit genulltem CRC-Feld. */
static void bauen(uint32_t laenge, uint16_t art, uint32_t adresse) {
  for (uint32_t i = 0; i < sizeof bild; ++i) bild[i] = (uint8_t)(i * 7u + 3u);
  uint8_t *k = bild + E1_KENNBLOCK_OFFSET;
  w32(k, E1_KENNBLOCK_MAGIE);
  k[4] = E1_KENNBLOCK_FORMAT;
  k[5] = 0;
  k[6] = (uint8_t)art;
  k[7] = 0;
  w32(k + 8, laenge);
  w32(k + 12, 0);
  w32(k + 16, adresse);
  memset(k + 20, 0, 16);
  memcpy(k + 20, "0.12.0", 6);
  w32(k + 12, e1_crc32(bild, laenge));
}

int main(void) {
  e1_kennblock_t kb;
  bauen(2048, E1_BILD_ANWENDUNG, 0x08008000u);
  PRUEFE_GLEICH(e1_kennblock_pruefen(bild, E1_BILD_ANWENDUNG, 0x08008000u, 4096, &kb), E1_KB_OK);
  PRUEFE_GLEICH(kb.laenge, 2048);
  PRUEFE(strcmp(kb.version, "0.12.0") == 0);

  /* stückweise mit beliebigen Grenzen = am Stück */
  uint32_t z = 0xFFFFFFFFu;
  static const uint32_t stuecke[] = {1, 0x1FF, 13, 3, 500, 2048 - 1 - 0x1FF - 13 - 3 - 500};
  uint32_t pos = 0;
  for (unsigned i = 0; i < sizeof stuecke / sizeof stuecke[0]; ++i) {
    z = e1_kennblock_crc_weiter(z, pos, bild + pos, stuecke[i]);
    pos += stuecke[i];
  }
  PRUEFE_GLEICH(pos, 2048);
  PRUEFE_GLEICH(~z, kb.crc);

  /* stückweise wie vom USB-Stick */
  e1_bildpruef_t bp;
  e1_bildpruef_start(&bp, 2048);
  for (uint32_t p = 0; p < 2048; p += 100) e1_bildpruef_daten(&bp, bild + p, 2048 - p < 100 ? 2048 - p : 100);
  PRUEFE_GLEICH(e1_bildpruef_ende(&bp, E1_BILD_ANWENDUNG, 0x08008000u, 4096, &kb), E1_KB_OK);
  e1_bildpruef_start(&bp, 2052); /* Datei länger als laenge */
  e1_bildpruef_daten(&bp, bild, 2052);
  PRUEFE_GLEICH(e1_bildpruef_ende(&bp, E1_BILD_ANWENDUNG, 0x08008000u, 4096, &kb), E1_KB_LAENGE);
  e1_bildpruef_start(&bp, 2048); /* Datei abgeschnitten gelesen */
  e1_bildpruef_daten(&bp, bild, 1024);
  PRUEFE_GLEICH(e1_bildpruef_ende(&bp, E1_BILD_ANWENDUNG, 0x08008000u, 4096, &kb), E1_KB_LAENGE);
  e1_bildpruef_start(&bp, 2048);
  bild[0x700] ^= 0x80u;
  e1_bildpruef_daten(&bp, bild, 2048);
  bild[0x700] ^= 0x80u;
  PRUEFE_GLEICH(e1_bildpruef_ende(&bp, E1_BILD_ANWENDUNG, 0x08008000u, 4096, &kb), E1_KB_CRC);
  e1_bildpruef_start(&bp, 2048); /* Bootloader-Datei statt Anwendung */
  e1_bildpruef_daten(&bp, bild, 2048);
  PRUEFE_GLEICH(e1_bildpruef_ende(&bp, E1_BILD_BOOTLOADER, 0x08008000u, 4096, &kb), E1_KB_ART);

  /* Fehlerfälle */
  PRUEFE_GLEICH(e1_kennblock_pruefen(bild, E1_BILD_BOOTLOADER, 0x08008000u, 4096, &kb), E1_KB_ART);
  PRUEFE_GLEICH(e1_kennblock_pruefen(bild, E1_BILD_ANWENDUNG, 0x08000000u, 4096, &kb), E1_KB_ART);
  PRUEFE_GLEICH(e1_kennblock_pruefen(bild, E1_BILD_ANWENDUNG, 0x08008000u, 1024, &kb), E1_KB_LAENGE);
  bild[1500] ^= 0x10u;
  PRUEFE_GLEICH(e1_kennblock_pruefen(bild, E1_BILD_ANWENDUNG, 0x08008000u, 4096, &kb), E1_KB_CRC);
  bild[1500] ^= 0x10u;
  bild[0x10] ^= 0x01u; /* Vektortabelle gehört dazu */
  PRUEFE_GLEICH(e1_kennblock_pruefen(bild, E1_BILD_ANWENDUNG, 0x08008000u, 4096, &kb), E1_KB_CRC);
  bauen(2050, E1_BILD_ANWENDUNG, 0x08008000u);
  PRUEFE_GLEICH(e1_kennblock_pruefen(bild, E1_BILD_ANWENDUNG, 0x08008000u, 4096, &kb), E1_KB_LAENGE);
  memset(bild, 0xFF, sizeof bild);
  PRUEFE_GLEICH(e1_kennblock_pruefen(bild, E1_BILD_ANWENDUNG, 0x08008000u, 4096, &kb), E1_KB_LEER);
  memset(bild, 0x00, sizeof bild);
  PRUEFE_GLEICH(e1_kennblock_pruefen(bild, E1_BILD_ANWENDUNG, 0x08008000u, 4096, &kb), E1_KB_KENNUNG);
  return pruefung_ende("test_kennblock");
}
