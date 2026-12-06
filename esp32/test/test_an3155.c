/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Host-Test des ROM-Bootloader-Protokolls gegen einen nachgebildeten
 * STM32F401-Bootloader (Verhalten nach ST AN3155). */
#include <stdio.h>
#include <string.h>

#include "e1_an3155.h"

static int fehler;
#define PRUEFE(b)                                                   \
  do {                                                              \
    if (!(b)) {                                                     \
      printf("%s:%d: %s fehlgeschlagen\n", __FILE__, __LINE__, #b); \
      ++fehler;                                                     \
    }                                                               \
  } while (0)

#define FLASH_BASIS 0x08000000u
#define FLASH_GROESSE 0x80000u

typedef enum { BEFEHL, LESEN_ADR, LESEN_LEN, SCHREIBEN_ADR, SCHREIBEN_DATEN, LOESCHEN } zustand_t;

static struct {
  uint8_t flash[FLASH_GROESSE];
  uint8_t aus[1024];
  size_t aus_n, aus_pos;
  zustand_t z;
  uint32_t adr;
  bool stumm;          /* antwortet gar nicht (Zeitablauf) */
  unsigned loeschungen;
} sim;

static void antwort(const uint8_t *d, size_t n) {
  memcpy(sim.aus + sim.aus_n, d, n);
  sim.aus_n += n;
}
static void a1(uint8_t b) { antwort(&b, 1); }

static uint8_t xor_summe(const uint8_t *d, size_t n) {
  uint8_t c = 0;
  for (size_t i = 0; i < n; ++i) c ^= d[i];
  return c;
}

static bool im_flash(uint32_t adr, size_t n) {
  return adr >= FLASH_BASIS && adr + n <= FLASH_BASIS + FLASH_GROESSE;
}

static void sektor_loeschen(unsigned s) {
  static const uint32_t a[9] = {0, 0x4000, 0x8000, 0xC000, 0x10000, 0x20000, 0x40000, 0x60000, 0x80000};
  memset(sim.flash + a[s], 0xFF, a[s + 1] - a[s]);
  ++sim.loeschungen;
}

static bool sim_senden(void *ctx, const uint8_t *d, size_t n) {
  (void)ctx;
  if (sim.stumm) return true;
  switch (sim.z) {
    case BEFEHL:
      if (n == 1 && d[0] == 0x7F) {
        a1(0x79);
      } else if (n == 2 && (uint8_t)(d[0] ^ d[1]) == 0xFF) {
        a1(0x79);
        if (d[0] == 0x00) {
          const uint8_t g[] = {7, 0x31, 0x00, 0x01, 0x02, 0x11, 0x21, 0x31, 0x44, 0x79};
          antwort(g, sizeof g);
        } else if (d[0] == 0x02) {
          const uint8_t i[] = {1, 0x04, 0x33, 0x79};
          antwort(i, sizeof i);
        } else if (d[0] == 0x11) {
          sim.z = LESEN_ADR;
        } else if (d[0] == 0x31) {
          sim.z = SCHREIBEN_ADR;
        } else if (d[0] == 0x44) {
          sim.z = LOESCHEN;
        } else {
          sim.aus_n--; /* ACK zurücknehmen */
          a1(0x1F);
        }
      } else {
        a1(0x1F);
      }
      break;
    case LESEN_ADR:
    case SCHREIBEN_ADR:
      if (n != 5 || xor_summe(d, 4) != d[4]) {
        a1(0x1F);
        sim.z = BEFEHL;
        break;
      }
      sim.adr = (uint32_t)d[0] << 24 | (uint32_t)d[1] << 16 | (uint32_t)d[2] << 8 | d[3];
      a1(0x79);
      sim.z = sim.z == LESEN_ADR ? LESEN_LEN : SCHREIBEN_DATEN;
      break;
    case LESEN_LEN: {
      const size_t l = (size_t)d[0] + 1u;
      if (n != 2 || (uint8_t)(d[0] ^ d[1]) != 0xFF || !im_flash(sim.adr, l)) {
        a1(0x1F);
      } else {
        a1(0x79);
        antwort(sim.flash + (sim.adr - FLASH_BASIS), l);
      }
      sim.z = BEFEHL;
      break;
    }
    case SCHREIBEN_DATEN: {
      const size_t l = (size_t)d[0] + 1u;
      if (n != l + 2u || xor_summe(d, l + 1u) != d[l + 1u] || !im_flash(sim.adr, l)) {
        a1(0x1F);
      } else {
        /* Flash kann nur 1 → 0 */
        for (size_t i = 0; i < l; ++i) sim.flash[sim.adr - FLASH_BASIS + i] &= d[1 + i];
        a1(0x79);
      }
      sim.z = BEFEHL;
      break;
    }
    case LOESCHEN: {
      const size_t anzahl = ((size_t)d[0] << 8 | d[1]) + 1u;
      if (n != 2u + 2u * anzahl + 1u || xor_summe(d, n - 1u) != d[n - 1u]) {
        a1(0x1F);
      } else {
        for (size_t i = 0; i < anzahl; ++i) sektor_loeschen((unsigned)(d[2 + 2 * i] << 8 | d[3 + 2 * i]));
        a1(0x79);
      }
      sim.z = BEFEHL;
      break;
    }
  }
  return true;
}

static size_t sim_empfangen(void *ctx, uint8_t *d, size_t n, uint32_t ms) {
  (void)ctx;
  (void)ms;
  size_t l = sim.aus_n - sim.aus_pos < n ? sim.aus_n - sim.aus_pos : n;
  memcpy(d, sim.aus + sim.aus_pos, l);
  sim.aus_pos += l;
  if (sim.aus_pos == sim.aus_n) sim.aus_pos = sim.aus_n = 0;
  return l;
}

static const e1_an_port_t port = {sim_senden, sim_empfangen, NULL};

static void test_sektoren(void) {
  uint16_t s[8];
  PRUEFE(e1_an_f401_sektoren(0x08008000u, 200u * 1024u, s, 8) == 4);
  PRUEFE(s[0] == 2 && s[1] == 3 && s[2] == 4 && s[3] == 5);
  PRUEFE(e1_an_f401_sektoren(0x08000000u, 0x80000u, s, 8) == 8);
  PRUEFE(e1_an_f401_sektoren(0x08008000u, 1u, s, 8) == 1 && s[0] == 2);
  PRUEFE(e1_an_f401_sektoren(0x08008000u, 0x80000u, s, 8) == 0); /* über das Ende */
  PRUEFE(e1_an_f401_sektoren(0x07FFFFF0u, 0x100u, s, 8) == 0);
  PRUEFE(e1_an_f401_sektoren(0x08008000u, 0x38000u, s, 3) == 0);   /* zu wenig Platz */
}

static void test_flashen(void) {
  memset(sim.flash, 0xA5, sizeof sim.flash); /* „Bootloader“ und Rest belegt */
  static uint8_t bild[200u * 1024u + 12u];
  for (size_t i = 0; i < sizeof bild; ++i) bild[i] = (uint8_t)(i * 13u + (i >> 9));
  uint8_t version;
  bool erweitert;
  uint16_t pid = 0;
  PRUEFE(e1_an_sync(&port) == E1_AN_OK);
  PRUEFE(e1_an_get(&port, &version, &erweitert) == E1_AN_OK && version == 0x31 && erweitert);
  PRUEFE(e1_an_id(&port, &pid) == E1_AN_OK && pid == 0x0433);
  uint16_t s[8];
  const size_t n = e1_an_f401_sektoren(0x08008000u, sizeof bild, s, 8);
  PRUEFE(e1_an_loeschen(&port, s, n, true) == E1_AN_OK);
  PRUEFE(sim.loeschungen == 4u);
  for (size_t i = 0; i < sizeof bild; i += 256) {
    uint8_t blk[256];
    size_t l = sizeof bild - i < 256 ? sizeof bild - i : 256;
    memcpy(blk, bild + i, l);
    while (l % 4u) blk[l++] = 0xFF;
    PRUEFE(e1_an_schreiben(&port, 0x08008000u + (uint32_t)i, blk, l) == E1_AN_OK);
  }
  for (size_t i = 0; i < sizeof bild; i += 256) {
    uint8_t blk[256];
    const size_t l = sizeof bild - i < 256 ? sizeof bild - i : 256;
    PRUEFE(e1_an_lesen(&port, 0x08008000u + (uint32_t)i, blk, l) == E1_AN_OK);
    if (memcmp(blk, bild + i, l)) {
      PRUEFE(!"Inhalt weicht ab");
      break;
    }
  }
  PRUEFE(sim.flash[0] == 0xA5 && sim.flash[0x7FFF] == 0xA5);       /* Bootloader unberührt */
  PRUEFE(sim.flash[0x40000] == 0xA5 && sim.flash[0x7FFFF] == 0xA5); /* Sektoren 6/7 unberührt */
}

static void test_fehler(void) {
  uint8_t d[8] = {0};
  PRUEFE(e1_an_schreiben(&port, 0x08008000u, d, 6) == E1_AN_PROTOKOLL); /* kein Vielfaches von 4 */
  PRUEFE(e1_an_lesen(&port, 0x08008000u, d, 0) == E1_AN_PROTOKOLL);
  PRUEFE(e1_an_lesen(&port, 0x20000000u, d, 8) == E1_AN_NACK); /* außerhalb des Flashs */
  sim.stumm = true;
  PRUEFE(e1_an_sync(&port) == E1_AN_KEINE_ANTWORT);
  sim.stumm = false;
}

static void test_bild(void) {
  uint8_t v[8] = {0x00, 0x00, 0x01, 0x20, 0x4D, 0x8A, 0x00, 0x08}; /* SP 0x20010000, Reset 0x08008A4D */
  {
    uint8_t k[36] = {0x45, 0x31, 0x4B, 0x42, 1, 0, 2, 0, 0x00, 0x18, 0, 0, 0, 0, 0, 0,
                     0x00, 0x00, 0x00, 0x08};
    PRUEFE(e1_an_kennblock_pruefen(k, 2, 0x08000000u, 0x1800u) == NULL);
    PRUEFE(e1_an_kennblock_pruefen(k, 1, 0x08000000u, 0x1800u) != NULL); /* Art */
    PRUEFE(e1_an_kennblock_pruefen(k, 2, 0x08008000u, 0x1800u) != NULL); /* Adresse */
    PRUEFE(e1_an_kennblock_pruefen(k, 2, 0x08000000u, 0x1804u) != NULL); /* Länge */
    k[0] = 0;
    PRUEFE(e1_an_kennblock_pruefen(k, 2, 0x08000000u, 0x1800u) != NULL); /* Kennung */
    /* Antwort auf "bild": Länge 0x1800 = 6144, CRC 0x89abcdef */
    k[12] = 0xEF, k[13] = 0xCD, k[14] = 0xAB, k[15] = 0x89;
    PRUEFE(e1_an_bild_antwort_passt("Bild: ok 6144 89abcdef", k));
    PRUEFE(e1_an_bild_antwort_passt("Bild: ok 6144 89ABCDEF\r", k));
    PRUEFE(!e1_an_bild_antwort_passt("Bild: ok 6144 89abcdee", k));   /* CRC */
    PRUEFE(!e1_an_bild_antwort_passt("Bild: ok 6148 89abcdef", k));   /* Länge */
    PRUEFE(!e1_an_bild_antwort_passt("Bild: ok 6144 89abcde", k));    /* abgeschnitten */
    PRUEFE(!e1_an_bild_antwort_passt("Bild: ok 6144 89abcdef0", k));
    PRUEFE(!e1_an_bild_antwort_passt("Bild: ok  89abcdef", k));
    PRUEFE(!e1_an_bild_antwort_passt("Bild: Fehler CRC falsch", k));
  }
  PRUEFE(e1_an_bild_pruefen(v, 0x08008000u, 0x4000u) == NULL);
  PRUEFE(e1_an_bild_pruefen(v, 0x08000000u, 0x80000u) == NULL);
  PRUEFE(e1_an_bild_pruefen(v, 0x08008000u, 0x800u) != NULL);   /* Reset hinter dem Ende */
  PRUEFE(e1_an_bild_pruefen(v, 0x08008000u, 0x79000u) != NULL); /* zu groß */
  v[4] = 0x4C;
  PRUEFE(e1_an_bild_pruefen(v, 0x08008000u, 0x4000u) != NULL); /* kein Thumb */
  v[4] = 0x4D;
  v[3] = 0x08;
  PRUEFE(e1_an_bild_pruefen(v, 0x08008000u, 0x4000u) != NULL); /* SP im Flash */
}

int main(void) {
  test_bild();
  test_sektoren();
  test_flashen();
  test_fehler();
  printf("test_an3155: %s\n", fehler ? "FEHLER" : "ok");
  return fehler != 0;
}
