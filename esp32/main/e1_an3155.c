/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "e1_an3155.h"

#include <stdlib.h>
#include <string.h>

#define ACK 0x79u
#define NACK 0x1Fu
#define KURZ_MS 1000u
#define SCHREIBEN_MS 2000u
#define LOESCHEN_MS 40000u /* 128-KiB-Sektor bis ~4 s, mehrere Sektoren */

const char *e1_an_text(e1_an_t e) {
  switch (e) {
    case E1_AN_OK: return "ok";
    case E1_AN_KEINE_ANTWORT: return "keine Antwort vom ROM-Bootloader";
    case E1_AN_NACK: return "ROM-Bootloader lehnt ab (NACK)";
    default: return "Protokollfehler";
  }
}

static e1_an_t ack(const e1_an_port_t *p, uint32_t ms) {
  uint8_t b;
  if (p->empfangen(p->ctx, &b, 1, ms) != 1) return E1_AN_KEINE_ANTWORT;
  if (b == ACK) return E1_AN_OK;
  return b == NACK ? E1_AN_NACK : E1_AN_PROTOKOLL;
}

static e1_an_t senden(const e1_an_port_t *p, const uint8_t *d, size_t n) {
  return p->senden(p->ctx, d, n) ? E1_AN_OK : E1_AN_KEINE_ANTWORT;
}

static e1_an_t befehl(const e1_an_port_t *p, uint8_t b) {
  const uint8_t d[2] = {b, (uint8_t)~b};
  const e1_an_t e = senden(p, d, 2);
  return e ? e : ack(p, KURZ_MS);
}

static e1_an_t adresse(const e1_an_port_t *p, uint32_t adr) {
  const uint8_t d[5] = {(uint8_t)(adr >> 24), (uint8_t)(adr >> 16), (uint8_t)(adr >> 8),
                        (uint8_t)adr,
                        (uint8_t)((adr >> 24) ^ (adr >> 16) ^ (adr >> 8) ^ adr)};
  const e1_an_t e = senden(p, d, 5);
  return e ? e : ack(p, KURZ_MS);
}

e1_an_t e1_an_sync(const e1_an_port_t *p) {
  const uint8_t b = 0x7F;
  const e1_an_t e = senden(p, &b, 1);
  if (e) return e;
  const e1_an_t a = ack(p, KURZ_MS);
  return a == E1_AN_NACK ? E1_AN_OK : a;
}

e1_an_t e1_an_get(const e1_an_port_t *p, uint8_t *version, bool *erweitert) {
  e1_an_t e = befehl(p, 0x00);
  if (e) return e;
  uint8_t n;
  if (p->empfangen(p->ctx, &n, 1, KURZ_MS) != 1) return E1_AN_KEINE_ANTWORT;
  uint8_t d[256];
  if (p->empfangen(p->ctx, d, (size_t)n + 1u, KURZ_MS) != (size_t)n + 1u) {
    return E1_AN_KEINE_ANTWORT;
  }
  *version = d[0];
  *erweitert = false;
  for (unsigned i = 1; i <= n; ++i) {
    if (d[i] == 0x44) *erweitert = true;
  }
  return ack(p, KURZ_MS);
}

e1_an_t e1_an_id(const e1_an_port_t *p, uint16_t *pid) {
  e1_an_t e = befehl(p, 0x02);
  if (e) return e;
  uint8_t d[3];
  if (p->empfangen(p->ctx, d, 3, KURZ_MS) != 3) return E1_AN_KEINE_ANTWORT;
  if (d[0] != 1) return E1_AN_PROTOKOLL;
  *pid = (uint16_t)(d[1] << 8 | d[2]);
  return ack(p, KURZ_MS);
}

e1_an_t e1_an_lesen(const e1_an_port_t *p, uint32_t adr, uint8_t *d, size_t n) {
  if (n < 1u || n > 256u) return E1_AN_PROTOKOLL;
  e1_an_t e = befehl(p, 0x11);
  if (!e) e = adresse(p, adr);
  if (e) return e;
  const uint8_t l[2] = {(uint8_t)(n - 1u), (uint8_t)~(n - 1u)};
  e = senden(p, l, 2);
  if (!e) e = ack(p, KURZ_MS);
  if (e) return e;
  return p->empfangen(p->ctx, d, n, KURZ_MS) == n ? E1_AN_OK : E1_AN_KEINE_ANTWORT;
}

e1_an_t e1_an_schreiben(const e1_an_port_t *p, uint32_t adr, const uint8_t *d, size_t n) {
  if (n < 1u || n > 256u || n % 4u) return E1_AN_PROTOKOLL;
  e1_an_t e = befehl(p, 0x31);
  if (!e) e = adresse(p, adr);
  if (e) return e;
  uint8_t puf[258];
  puf[0] = (uint8_t)(n - 1u);
  uint8_t cs = puf[0];
  for (size_t i = 0; i < n; ++i) {
    puf[1 + i] = d[i];
    cs ^= d[i];
  }
  puf[1 + n] = cs;
  e = senden(p, puf, n + 2u);
  return e ? e : ack(p, SCHREIBEN_MS);
}

e1_an_t e1_an_loeschen(const e1_an_port_t *p, const uint16_t *sektoren, size_t n, bool erweitert) {
  if (n < 1u || n > 64u) return E1_AN_PROTOKOLL;
  e1_an_t e = befehl(p, erweitert ? 0x44 : 0x43);
  if (e) return e;
  uint8_t puf[2 + 2 * 64 + 1];
  size_t l = 0;
  if (erweitert) {
    puf[l++] = (uint8_t)((n - 1u) >> 8);
    puf[l++] = (uint8_t)(n - 1u);
    for (size_t i = 0; i < n; ++i) {
      puf[l++] = (uint8_t)(sektoren[i] >> 8);
      puf[l++] = (uint8_t)sektoren[i];
    }
  } else {
    puf[l++] = (uint8_t)(n - 1u);
    for (size_t i = 0; i < n; ++i) {
      if (sektoren[i] > 0xFFu) return E1_AN_PROTOKOLL;
      puf[l++] = (uint8_t)sektoren[i];
    }
  }
  uint8_t cs = 0;
  for (size_t i = 0; i < l; ++i) cs ^= puf[i];
  puf[l++] = cs;
  e = senden(p, puf, l);
  return e ? e : ack(p, LOESCHEN_MS);
}

size_t e1_an_f401_sektoren(uint32_t adr, uint32_t laenge, uint16_t *sektoren, size_t max) {
  static const uint32_t anfang[9] = {0x08000000, 0x08004000, 0x08008000, 0x0800C000, 0x08010000,
                                     0x08020000, 0x08040000, 0x08060000, 0x08080000};
  if (!laenge || adr < anfang[0] || adr + laenge > anfang[8] || adr + laenge < adr) return 0;
  size_t n = 0;
  for (uint16_t s = 0; s < 8u; ++s) {
    if (adr < anfang[s + 1] && adr + laenge > anfang[s]) {
      if (n == max) return 0;
      sektoren[n++] = s;
    }
  }
  return n;
}

static uint32_t le32(const uint8_t *p) {
  return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

const char *e1_an_kennblock_pruefen(const uint8_t k[E1_AN_KENNBLOCK_GROESSE], unsigned art,
                                    uint32_t adresse, size_t groesse) {
  if (le32(k) != 0x424B3145u || k[4] != 1u || k[5] != 0u) return "kein Kennblock (falsche Datei?)";
  if ((unsigned)(k[6] | k[7] << 8) != art) {
    return art == 2u ? "keine Bootloader-Datei" : "keine Anwendungs-Datei";
  }
  if (le32(k + 16) != adresse) return "für eine andere Startadresse gebaut";
  if (le32(k + 8) != groesse) return "Länge im Kennblock passt nicht zur Datei";
  return NULL;
}

bool e1_an_bild_antwort_passt(const char *zeile, const uint8_t kopf[E1_AN_KENNBLOCK_GROESSE]) {
  static const char anfang[] = "Bild: ok ";
  if (strncmp(zeile, anfang, sizeof anfang - 1u)) return false;
  const char *p = zeile + sizeof anfang - 1u;
  char *ende;
  const unsigned long laenge = strtoul(p, &ende, 10);
  if (ende == p || *ende != ' ') return false;
  p = ende + 1;
  const unsigned long crc = strtoul(p, &ende, 16);
  if (ende - p != 8 || (*ende && *ende != '\r' && *ende != '\n')) return false;
  return laenge == le32(kopf + 8) && crc == le32(kopf + 12);
}

const char *e1_an_bild_pruefen(const uint8_t v[8], uint32_t adresse, size_t groesse) {
  const uint32_t sp = (uint32_t)v[0] | (uint32_t)v[1] << 8 | (uint32_t)v[2] << 16 | (uint32_t)v[3] << 24;
  const uint32_t rv = (uint32_t)v[4] | (uint32_t)v[5] << 8 | (uint32_t)v[6] << 16 | (uint32_t)v[7] << 24;
  if (groesse < 8u) return "zu klein";
  if (adresse + groesse > 0x08080000u) return "zu groß für den Flash";
  if (sp <= 0x20000000u || sp > 0x20018000u) return "Stackpointer nicht im SRAM (falsche Datei?)";
  if (!(rv & 1u) || rv - 1u < adresse || rv - 1u >= adresse + groesse) {
    return "Reset-Vektor passt nicht (für diese Startadresse gebaut?)";
  }
  return NULL;
}
