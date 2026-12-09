/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <string.h>

#include "e1/einstellungen.h"
#include "e1/speicher.h"
#include "pruefung.h"

/* NOR-Flash-Nachbildung: Löschen -> 0xFF, Schreiben kann nur Bits löschen. */
#define FLASH_GROESSE (3u * E1_SPEICHER_SEKTOR)
static uint8_t flash[FLASH_GROESSE];
static int schreib_abbruch = -1; /* Stromausfall nach n Bytes */

static bool lesen(void *c, uint32_t adr, uint8_t *z, uint32_t n) {
  (void)c;
  if (adr + n > FLASH_GROESSE) return false;
  memcpy(z, &flash[adr], n);
  return true;
}
static bool schreiben(void *c, uint32_t adr, const uint8_t *q, uint32_t n) {
  (void)c;
  if (adr + n > FLASH_GROESSE) return false;
  for (uint32_t i = 0; i < n; ++i) {
    if (schreib_abbruch == 0) return false;
    if (schreib_abbruch > 0) --schreib_abbruch;
    flash[adr + i] &= q[i];
  }
  return true;
}
static bool loeschen(void *c, uint32_t adr) {
  (void)c;
  if (adr % E1_SPEICHER_SEKTOR || adr >= FLASH_GROESSE) return false;
  memset(&flash[adr], 0xFF, E1_SPEICHER_SEKTOR);
  return true;
}

static e1_speicher_t neuer_speicher(void) {
  e1_speicher_t s;
  memset(&s, 0, sizeof s);
  s.lesen = lesen;
  s.schreiben = schreiben;
  s.loeschen = loeschen;
  s.basis = E1_SPEICHER_SEKTOR; /* mittlere zwei Sektoren */
  return s;
}

static void test_crc(void) {
  PRUEFE_GLEICH(e1_crc32((const uint8_t *)"123456789", 9), 0xCBF43926u);
}

static void test_speicher(void) {
  memset(flash, 0xFF, sizeof flash);
  e1_speicher_t s = neuer_speicher();
  uint8_t d[32], z[32];
  PRUEFE(!e1_speicher_laden(&s, z, sizeof z)); /* leer */
  for (unsigned i = 0; i < sizeof d; ++i) d[i] = (uint8_t)i;
  PRUEFE(e1_speicher_sichern(&s, d, sizeof d));
  PRUEFE(e1_speicher_laden(&s, z, sizeof z));
  PRUEFE(memcmp(d, z, sizeof d) == 0);
  /* mehrfach sichern: wechselt Sektoren, neueste gewinnt */
  for (unsigned n = 0; n < 5u; ++n) {
    d[0] = (uint8_t)(100 + n);
    PRUEFE(e1_speicher_sichern(&s, d, sizeof d));
  }
  e1_speicher_t s2 = neuer_speicher();
  PRUEFE(e1_speicher_laden(&s2, z, sizeof z));
  PRUEFE_GLEICH(z[0], 104);
  /* Stromausfall beim Schreiben: alte Kopie bleibt gültig */
  d[0] = 200;
  schreib_abbruch = 10;
  PRUEFE(!e1_speicher_sichern(&s2, d, sizeof d));
  schreib_abbruch = -1;
  e1_speicher_t s3 = neuer_speicher();
  PRUEFE(e1_speicher_laden(&s3, z, sizeof z));
  PRUEFE_GLEICH(z[0], 104);
  /* Bitfehler in der neuesten Kopie: ältere wird genommen */
  PRUEFE(e1_speicher_sichern(&s3, d, sizeof d));
  const uint32_t adr = s3.basis + (uint32_t)s3.aktiv * E1_SPEICHER_SEKTOR + 20u;
  flash[adr] ^= 0x01;
  e1_speicher_t s4 = neuer_speicher();
  PRUEFE(e1_speicher_laden(&s4, z, sizeof z));
  PRUEFE_GLEICH(z[0], 104);
  /* falsche Länge wird abgelehnt; Nachbarsektoren unberührt */
  PRUEFE(!e1_speicher_laden(&s4, z, 16));
  for (unsigned i = 0; i < E1_SPEICHER_SEKTOR; ++i) PRUEFE(flash[i] == 0xFF);
}

static void test_einstellungen(void) {
  e1_einstellungen_t e, f;
  e1_einstellungen_standard(&e);
  PRUEFE(!e.fahrenheit && e.box_erkennung);
  PRUEFE(e.temp_schritt_c == 5u && e.zeit_schritt_min == 30u);
  PRUEFE(e1_einstellungen_pruefen(&e));
  e.sprache = 1;
  e.silent = true;
  e.display_aus_min = 10;
  e.temp_schritt_c = 1;
  e.zeit_schritt_min = 10;
  e.vorgabe[1].soll_c100 = 6500;
  e.vorgabe[1].dauer_min = 125;
  e.touch_kalibriert = true;
  e.touch.c = -12345;
  uint8_t p[E1_EINST_GROESSE];
  e1_einstellungen_packen(&e, p);
  e1_einstellungen_standard(&f);
  PRUEFE(e1_einstellungen_entpacken(&f, p));
  PRUEFE(e1_einstellungen_gleich(&e, &f));
  PRUEFE(f.touch.c == -12345 && f.vorgabe[1].dauer_min == 125 && f.silent);
  PRUEFE_GLEICH(f.display_aus_min, 10);
  PRUEFE_GLEICH(p[3], 10);
  PRUEFE(f.temp_schritt_c == 1u && f.zeit_schritt_min == 10u && (p[2] & 192u) == 192u);
  /* Ältere Stände ohne Bit 64/128: Standard 5 °C und 30 min */
  p[2] = (uint8_t)(p[2] & ~192u);
  PRUEFE(e1_einstellungen_entpacken(&f, p) && f.temp_schritt_c == 5u && f.zeit_schritt_min == 30u);
  p[0] = 99;
  PRUEFE(!e1_einstellungen_entpacken(&f, p));
  /* Ungültige Werte werden ersetzt */
  e.sprache = 255;
  e.vorgabe[0].soll_c100 = 12000;
  e.vorgabe[1].dauer_min = 0;
  e.display_aus_min = 7;
  e.temp_schritt_c = 2;
  e.zeit_schritt_min = 15;
  PRUEFE(!e1_einstellungen_pruefen(&e));
  PRUEFE_GLEICH(e.display_aus_min, 0);
  PRUEFE(e.temp_schritt_c == 5u && e.zeit_schritt_min == 30u);
  PRUEFE_GLEICH(e.sprache, 0);
  PRUEFE_GLEICH(e.vorgabe[0].soll_c100, 5000);
  PRUEFE_GLEICH(e.vorgabe[1].dauer_min, 360);
}

int main(void) {
  test_crc();
  test_speicher();
  test_einstellungen();
  return pruefung_ende("test_speicher");
}
