/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <string.h>

#include "e1/sprachpaket.h"
#include "e1/sprachspeicher.h"
#include "e1/speicher.h"
#include "pruefung.h"
#include "../ui/e1_texte.h"

static uint8_t bild[64];
static bool defekt;
static void w16(unsigned pos, unsigned v) {
  bild[pos] = (uint8_t)v;
  bild[pos + 1u] = (uint8_t)(v >> 8);
}
static void w32(unsigned pos, uint32_t v) {
  for (unsigned i = 0; i < 4u; ++i) bild[pos + i] = (uint8_t)(v >> (8u * i));
}
static bool lesen(void *ctx, uint32_t pos, uint8_t *p, uint32_t n) {
  (void)ctx;
  if (defekt || pos > sizeof bild || n > sizeof bild - pos) return false;
  memcpy(p, bild + pos, n);
  return true;
}

typedef struct { uint8_t daten[E1_SPRACHPAKET_MAX]; size_t laenge; } datei_t;
static uint8_t flash[2u * E1_SPRACHSPEICHER_SLOT];
static bool flash_lesen(void *ctx, uint32_t pos, uint8_t *p, uint32_t n) {
  (void)ctx;
  if (pos > sizeof flash || n > sizeof flash - pos) return false;
  memcpy(p, flash + pos, n);
  return true;
}
static bool flash_schreiben(void *ctx, uint32_t pos, const uint8_t *p, uint32_t n) {
  (void)ctx;
  if (pos > sizeof flash || n > sizeof flash - pos) return false;
  for (uint32_t i = 0; i < n; ++i) {
    if ((flash[pos + i] & p[i]) != p[i]) return false;
  }
  for (uint32_t i = 0; i < n; ++i) flash[pos + i] &= p[i];
  return true;
}
static bool flash_loeschen(void *ctx, uint32_t pos) {
  (void)ctx;
  if ((pos & 4095u) || pos > sizeof flash || 4096u > sizeof flash - pos) return false;
  memset(flash + pos, 0xff, 4096);
  return true;
}
static bool datei_lesen(void *ctx, uint32_t pos, uint8_t *p, uint32_t n) {
  const datei_t *d = ctx;
  if (pos > d->laenge || n > d->laenge - pos) return false;
  memcpy(p, d->daten + pos, n);
  return true;
}

static void test_echtes_paket(void) {
  static datei_t d;
  FILE *f = fopen(E1_TEST_SPRACHPAKET, "rb");
  PRUEFE(f != NULL);
  if (!f) return;
  d.laenge = fread(d.daten, 1, sizeof d.daten, f);
  PRUEFE(!ferror(f) && feof(f));
  fclose(f);
  e1_sprachpaket_t p;
  uint8_t block[4096];
  const char *t[T_TEXTE];
  PRUEFE(e1_sprachpaket_pruefen(&p, datei_lesen, &d, (uint32_t)d.laenge, E1_SPRACHEN_PAKET, T_TEXTE));
  for (unsigned i = 0; i < E1_SPRACHEN_PAKET; ++i) {
    PRUEFE(e1_sprachpaket_laden(&p, (uint16_t)i, block, sizeof block, t, T_TEXTE));
    PRUEFE(strcmp(t[T_KEINE_MESSUNG], "--") == 0);
    PRUEFE(strstr(t[T_PRESET_FRAGE], "%s") != NULL);
  }
  PRUEFE(e1_sprachpaket_laden(&p, E1_SPRACHE_UK, block, sizeof block, t, T_TEXTE));
  PRUEFE(strcmp(t[T_FEHLER], "Помилка") == 0);
  PRUEFE(e1_sprachpaket_laden(&p, E1_SPRACHE_EL, block, sizeof block, t, T_TEXTE));
  PRUEFE(strcmp(t[T_FEHLER], "Σφάλμα") == 0);

  memset(flash, 0xff, sizeof flash);
  /* Nicht leere Originaldaten dürfen nicht verändert werden. */
  flash[0] = 0x42;
  e1_sprachspeicher_t s;
  PRUEFE(e1_sprachspeicher_init(&s, flash_lesen, flash_schreiben, NULL, 0, E1_SPRACHEN_PAKET, T_TEXTE));
  PRUEFE_GLEICH(s.aktiv, -1);
  PRUEFE(e1_sprachspeicher_beginnen(&s, (uint32_t)d.laenge));
  PRUEFE_GLEICH(s.ziel, 1);
  PRUEFE(!e1_sprachspeicher_schreiben(&s, d.daten, (uint32_t)d.laenge + 1u));
  PRUEFE(e1_sprachspeicher_schreiben(&s, d.daten, 100));
  PRUEFE(!e1_sprachspeicher_abschliessen(&s, block, sizeof block, t, T_TEXTE));
  e1_sprachspeicher_t nach_neustart;
  PRUEFE(e1_sprachspeicher_init(&nach_neustart, flash_lesen, flash_schreiben, NULL, 0,
                                E1_SPRACHEN_PAKET, T_TEXTE));
  PRUEFE_GLEICH(nach_neustart.aktiv, -1); /* unvollständiges Paket */
  PRUEFE(e1_sprachspeicher_schreiben(&s, d.daten + 100, (uint32_t)d.laenge - 100u));
  PRUEFE(e1_sprachspeicher_abschliessen(&s, block, sizeof block, t, T_TEXTE));
  PRUEFE_GLEICH(s.aktiv, 1);
  PRUEFE_GLEICH(flash[0], 0x42);
  PRUEFE(e1_sprachspeicher_init(&nach_neustart, flash_lesen, flash_schreiben, NULL, 0,
                                E1_SPRACHEN_PAKET, T_TEXTE));
  PRUEFE_GLEICH(nach_neustart.aktiv, 1);
  PRUEFE(e1_sprachpaket_laden(&nach_neustart.paket, E1_SPRACHE_EL, block, sizeof block, t, T_TEXTE));
  PRUEFE(strcmp(t[T_FEHLER], "Σφάλμα") == 0);
  PRUEFE(!e1_sprachspeicher_beginnen(&nach_neustart, (uint32_t)d.laenge));
  flash[E1_SPRACHSPEICHER_SLOT + E1_SPRACHSPEICHER_KOPF + 50u] ^= 1u;
  PRUEFE(e1_sprachspeicher_init(&nach_neustart, flash_lesen, flash_schreiben, NULL, 0,
                                E1_SPRACHEN_PAKET, T_TEXTE));
  PRUEFE_GLEICH(nach_neustart.aktiv, -1); /* CRC-Fehler */

  memset(flash, 0xff, sizeof flash);
  PRUEFE(e1_sprachspeicher_init(&s, flash_lesen, flash_schreiben, NULL, 0, E1_SPRACHEN_PAKET, T_TEXTE));
  PRUEFE(e1_sprachspeicher_beginnen(&s, (uint32_t)d.laenge));
  PRUEFE(e1_sprachspeicher_schreiben(&s, d.daten, (uint32_t)d.laenge));
  PRUEFE(e1_sprachspeicher_abschliessen(&s, block, sizeof block, t, T_TEXTE));
  PRUEFE(!e1_sprachspeicher_freigabe_beginnen(&s, 0)); /* aktives Paket */
  PRUEFE(e1_sprachspeicher_beginnen(&s, (uint32_t)d.laenge));
  PRUEFE(e1_sprachspeicher_schreiben(&s, d.daten, 100));
  e1_sprachspeicher_abbrechen(&s);
  PRUEFE(e1_sprachspeicher_freigabe_beginnen(&s, 1));
  PRUEFE(e1_sprachspeicher_freigabe_schritt(&s, flash_loeschen));
  /* Stromausfall während der Freigabe: Anfang bleibt erkennbar. */
  PRUEFE(e1_sprachspeicher_init(&nach_neustart, flash_lesen, flash_schreiben, NULL, 0,
                                E1_SPRACHEN_PAKET, T_TEXTE));
  PRUEFE_GLEICH(nach_neustart.aktiv, 0);
  PRUEFE(e1_sprachspeicher_freigabe_beginnen(&nach_neustart, 1));
  for (unsigned i = 0; i < E1_SPRACHSPEICHER_SLOT / 4096u; ++i)
    PRUEFE(e1_sprachspeicher_freigabe_schritt(&nach_neustart, flash_loeschen));
  PRUEFE(e1_sprachspeicher_beginnen(&nach_neustart, (uint32_t)d.laenge));
  PRUEFE(e1_sprachspeicher_schreiben(&nach_neustart, d.daten, (uint32_t)d.laenge));
  PRUEFE(e1_sprachspeicher_abschliessen(&nach_neustart, block, sizeof block, t, T_TEXTE));
  PRUEFE_GLEICH(nach_neustart.aktiv, 1);
  flash[E1_SPRACHSPEICHER_SLOT + E1_SPRACHSPEICHER_KOPF + 50u] ^= 1u;
  PRUEFE(e1_sprachspeicher_init(&s, flash_lesen, flash_schreiben, NULL, 0,
                                E1_SPRACHEN_PAKET, T_TEXTE));
  PRUEFE_GLEICH(s.aktiv, 0); /* Rückfall auf das ältere gültige Paket */
}

int main(void) {
  memset(bild, 0, sizeof bild);
  memcpy(bild, "E1LP", 4);
  w16(4, 1); w16(6, 2); w32(8, 2); w32(12, 51);
  /* Jeder Block: zwei uint16-Offsets und zwei nichtleere Texte. */
  w32(24, 40); w32(28, 8); w32(32, 48); w32(36, 8); w32(12, 56);
  w16(40, 4); w16(42, 6); memcpy(bild + 44, "a\0b", 4);
  w16(48, 4); w16(50, 6); memcpy(bild + 52, "c\0d", 4);
  w32(16, e1_crc32(bild + 24, 32));
  e1_sprachpaket_t paket;
  uint8_t puffer[16];
  const char *texte[2];
  PRUEFE(e1_sprachpaket_pruefen(&paket, lesen, NULL, sizeof bild, 2, 2));
  PRUEFE(e1_sprachpaket_laden(&paket, 1, puffer, sizeof puffer, texte, 2));
  PRUEFE(strcmp(texte[0], "c") == 0 && strcmp(texte[1], "d") == 0);
  PRUEFE(!e1_sprachpaket_laden(&paket, 2, puffer, sizeof puffer, texte, 2));
  PRUEFE(!e1_sprachpaket_laden(&paket, 1, puffer, 7, texte, 2));
  bild[52] ^= 1u;
  PRUEFE(!e1_sprachpaket_pruefen(&paket, lesen, NULL, sizeof bild, 2, 2));
  bild[52] ^= 1u;
  w32(32, 47); /* CRC-gültiges, aber überlappendes Verzeichnis */
  w32(16, e1_crc32(bild + 24, 32));
  PRUEFE(!e1_sprachpaket_pruefen(&paket, lesen, NULL, sizeof bild, 2, 2));
  w32(32, 48); w16(50, 5); /* CRC-gültiger, ungültiger Textoffset */
  w32(16, e1_crc32(bild + 24, 32));
  PRUEFE(e1_sprachpaket_pruefen(&paket, lesen, NULL, sizeof bild, 2, 2));
  PRUEFE(!e1_sprachpaket_laden(&paket, 1, puffer, sizeof puffer, texte, 2));
  defekt = true;
  PRUEFE(!e1_sprachpaket_pruefen(&paket, lesen, NULL, sizeof bild, 2, 2));
  test_echtes_paket();
  return pruefung_ende("test_sprachpaket");
}
