/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "e1_protokoll.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *e1_protokoll_zeile(char *zeile) {
  size_t n = strlen(zeile);
  while (n && (zeile[n - 1] == '\r' || zeile[n - 1] == '\n' || zeile[n - 1] == ' ')) {
    zeile[--n] = 0;
  }
  const char *p = zeile;
  while (p[0] == '>' && p[1] == ' ') p += 2;
  return p;
}

static bool zahl(const char *w, long min, long max, long *wert) {
  if (!w || !*w) return false;
  char *ende;
  const long v = strtol(w, &ende, 10);
  if (*ende || v < min || v > max) return false;
  *wert = v;
  return true;
}

bool e1_protokoll_status(const char *zeile, unsigned *box, e1_box_status_t *s) {
  if (zeile[0] != '@' || zeile[1] != 'S' || (zeile[2] != '1' && zeile[2] != '2') ||
      zeile[3] != ' ') {
    return false;
  }
  e1_box_status_t neu;
  memset(&neu, 0, sizeof neu);
  unsigned gefunden = 0;
  char puf[160];
  strncpy(puf, zeile + 4, sizeof puf - 1);
  puf[sizeof puf - 1] = 0;
  bool ist_da = false, rf_da = false;
  for (char *w = puf; *w;) {
    while (*w == ' ') ++w;
    if (!*w) break;
    /* Wort abtrennen: w = "schluessel=wert", danach weiter bei naechstes */
    char *ende = strchr(w, ' ');
    char *const naechstes = ende ? ende + 1 : w + strlen(w);
    if (ende) *ende = 0;
    char *const gleich = strchr(w, '=');
    const char *const k = w;
    w = naechstes;
    if (!gleich) continue;
    *gleich = 0;
    const char *const v = gleich + 1;
    long z = 0;
    if (!strcmp(k, "z")) {
      if (strlen(v) >= sizeof neu.zustand) return false;
      strcpy(neu.zustand, v);
      gefunden |= 1u << 0;
    } else if (!strcmp(k, "f") && zahl(v, 0, 99, &z)) {
      neu.fehler = (int)z;
      gefunden |= 1u << 1;
    } else if (!strcmp(k, "soll") && zahl(v, 0, 20000, &z)) {
      neu.soll_c100 = (int32_t)z;
      gefunden |= 1u << 2;
    } else if (!strcmp(k, "ist")) {
      ist_da = strcmp(v, "-") && zahl(v, -10000, 20000, &z);
      if (ist_da) neu.ist_c100 = (int32_t)z;
      gefunden |= 1u << 3;
    } else if (!strcmp(k, "rf")) {
      rf_da = strcmp(v, "-") && zahl(v, 0, 10000, &z);
      if (rf_da) neu.rf_p100 = (int32_t)z;
      gefunden |= 1u << 4;
    } else if (!strcmp(k, "rest") && zahl(v, 0, 100000000L, &z)) {
      neu.rest_s = (uint32_t)z;
      gefunden |= 1u << 5;
    } else if (!strcmp(k, "p") && zahl(v, 0, 1000, &z)) {
      neu.leistung_promille = (uint16_t)z;
      gefunden |= 1u << 6;
    } else if (!strcmp(k, "l") && zahl(v, 0, 100, &z)) {
      neu.luefter = (uint8_t)z;
      gefunden |= 1u << 7;
    } else if (!strcmp(k, "box") && zahl(v, 0, 1, &z)) {
      neu.box = z != 0;
      gefunden |= 1u << 8;
    } else if (!strcmp(k, "kl") && zahl(v, 0, 1, &z)) {
      neu.kuehler = z != 0;
      gefunden |= 1u << 9;
    }
  }
  if (gefunden != 0x3FFu) return false;
  neu.messung = ist_da && rf_da;
  neu.gueltig = true;
  *box = (unsigned)(zeile[2] - '1');
  *s = neu;
  return true;
}

bool e1_protokoll_ereignis(const char *zeile, unsigned *box, char art[E1_EREIGNIS_NAME_MAX],
                           int *fehler) {
  if (zeile[0] != '@' || zeile[1] != 'E' || (zeile[2] != '1' && zeile[2] != '2') ||
      zeile[3] != ' ') {
    return false;
  }
  const char *r = zeile + 4;
  long f = 0;
  if (!strcmp(r, "start") || !strcmp(r, "fertig") || !strcmp(r, "box")) {
    strcpy(art, r);
  } else if (!strncmp(r, "fehler f=", 9) && zahl(r + 9, 0, 99, &f)) {
    strcpy(art, "fehler");
  } else {
    return false;
  }
  *box = (unsigned)(zeile[2] - '1');
  *fehler = (int)f;
  return true;
}

e1_antwort_t e1_protokoll_antwort(const char *zeile, char *grund, size_t n) {
  if (n) grund[0] = 0;
  if (!strcmp(zeile, "ok")) return E1_ANTWORT_OK;
  const char *text = NULL;
  if (!strncmp(zeile, "Fehler: ", 8)) {
    text = zeile + 8;
  } else if (!strncmp(zeile, "Unbekannter Befehl", 18)) {
    text = zeile;
  }
  if (!text) return E1_ANTWORT_KEINE;
  if (n) {
    strncpy(grund, text, n - 1);
    grund[n - 1] = 0;
  }
  return E1_ANTWORT_FEHLER;
}

size_t e1_protokoll_befehl(char *puf, size_t n, const char *befehl, unsigned box, int temp,
                           int min, bool fahrenheit) {
  static const char *const erlaubt[] = {"start", "pause", "weiter", "stopp", "quittieren"};
  bool ok = false;
  for (size_t i = 0; befehl && i < sizeof erlaubt / sizeof erlaubt[0]; ++i) {
    if (!strcmp(befehl, erlaubt[i])) ok = true;
  }
  if (!ok || box < 1u || box > E1_BOXEN) return 0;
  int l;
  if (!strcmp(befehl, "start")) {
    /* Grenzen wie in der E1-Firmware (firmware/core/include/e1/kammer.h) */
    const int t_min = fahrenheit ? E1_SOLL_MIN_GRAD_F : E1_SOLL_MIN_GRAD;
    const int t_max = fahrenheit ? E1_SOLL_MAX_GRAD_F : E1_SOLL_MAX_GRAD;
    if (temp < t_min || temp > t_max || min < 1 || min > E1_DAUER_MAX_MIN) return 0;
    l = snprintf(puf, n, "start %u %d%s %d", box, temp, fahrenheit ? "f" : "", min);
  } else {
    l = snprintf(puf, n, "%s %u", befehl, box);
  }
  return l > 0 && (size_t)l < n ? (size_t)l : 0;
}

bool e1_protokoll_kuerzel_gueltig(const char *k) {
  return k && k[0] >= 'a' && k[0] <= 'z' && k[1] >= 'a' && k[1] <= 'z' && !k[2];
}

/* "<soll>,<min>" einer Vorgabe */
static bool vorgabe_lesen(const char *v, int32_t *soll, uint32_t *min) {
  char puf[24];
  if (strlen(v) >= sizeof puf) return false;
  strcpy(puf, v);
  char *komma = strchr(puf, ',');
  if (!komma) return false;
  *komma = 0;
  long s = 0, m = 0;
  if (!zahl(puf, 0, 20000, &s) || !zahl(komma + 1, 0, 100000, &m)) return false;
  *soll = (int32_t)s;
  *min = (uint32_t)m;
  return true;
}

bool e1_protokoll_geraet(const char *zeile, e1_geraet_t *g) {
  if (strncmp(zeile, "@G ", 3)) return false;
  e1_geraet_t neu;
  memset(&neu, 0, sizeof neu);
  unsigned gefunden = 0;
  char puf[160];
  strncpy(puf, zeile + 3, sizeof puf - 1);
  puf[sizeof puf - 1] = 0;
  for (char *w = puf; *w;) {
    while (*w == ' ') ++w;
    if (!*w) break;
    char *ende = strchr(w, ' ');
    char *const naechstes = ende ? ende + 1 : w + strlen(w);
    if (ende) *ende = 0;
    char *const gleich = strchr(w, '=');
    const char *const k = w;
    w = naechstes;
    if (!gleich) continue;
    *gleich = 0;
    const char *const v = gleich + 1;
    long z = 0;
    if (!strcmp(k, "sp") && e1_protokoll_kuerzel_gueltig(v)) {
      memcpy(neu.sprache, v, 3);
      gefunden |= 1u << 0;
    } else if (!strcmp(k, "si") && zahl(v, 0, 1, &z)) {
      neu.silent = z != 0;
      gefunden |= 1u << 1;
    } else if (!strcmp(k, "be") && zahl(v, 0, 1, &z)) {
      neu.box_erkennung = z != 0;
      gefunden |= 1u << 2;
    } else if (!strcmp(k, "da") && zahl(v, 0, 255, &z)) {
      neu.display_aus_min = (uint8_t)z;
      gefunden |= 1u << 3;
    } else if (!strcmp(k, "fa") && zahl(v, 0, 1, &z)) {
      neu.fahrenheit = z != 0;
      gefunden |= 1u << 4;
    } else if (!strcmp(k, "ts") && zahl(v, 1, 5, &z) && (z == 1 || z == 5)) {
      neu.temp_schritt = (uint8_t)z; /* optional (ab 0.21.0) */
    } else if (!strcmp(k, "zs") && zahl(v, 10, 30, &z) && (z == 10 || z == 30)) {
      neu.zeit_schritt = (uint8_t)z; /* optional (ab 0.21.0) */
    } else if (!strcmp(k, "v1") && vorgabe_lesen(v, &neu.vorgabe_soll_c100[0], &neu.vorgabe_min[0])) {
      gefunden |= 1u << 5;
    } else if (!strcmp(k, "v2") && vorgabe_lesen(v, &neu.vorgabe_soll_c100[1], &neu.vorgabe_min[1])) {
      gefunden |= 1u << 6;
    }
  }
  if (!(gefunden & 1u)) return false;
  neu.einst = (gefunden & 0x1Eu) == 0x1Eu;
  neu.vorgabe = (gefunden & 0x60u) == 0x60u;
  *g = neu;
  return true;
}

size_t e1_protokoll_sprachen(const char *zeile, char kuerzel[][3], size_t max) {
  static const char anfang[] = "Sprachen:";
  if (strncmp(zeile, anfang, sizeof anfang - 1u)) return 0;
  size_t n = 0;
  for (const char *p = zeile + sizeof anfang - 1u; *p && n < max;) {
    while (*p == ' ') ++p;
    const char *w = p;
    while (*p && *p != ' ') ++p;
    char k[3] = {0};
    if (p - w == 2) {
      k[0] = w[0];
      k[1] = w[1];
    }
    if (e1_protokoll_kuerzel_gueltig(k)) memcpy(kuerzel[n++], k, 3);
  }
  return n;
}

size_t e1_protokoll_einstellung_befehl(char *puf, size_t n, const char *name, const char *wert) {
  static const char *const erlaubt[][6] = {
      {"silent", "0", "1"}, {"box", "0", "1"}, {"display", "0", "1", "5", "10", "30"},
      {"einheit", "c", "f"}, {"tempschritt", "1", "5"}, {"zeitschritt", "10", "30"}};
  if (!name || !wert) return 0;
  for (size_t i = 0; i < sizeof erlaubt / sizeof erlaubt[0]; ++i) {
    if (strcmp(name, erlaubt[i][0])) continue;
    for (size_t j = 1; j < 6 && erlaubt[i][j]; ++j) {
      if (strcmp(wert, erlaubt[i][j])) continue;
      const int l = snprintf(puf, n, "einstellung %s %s", name, wert);
      return l > 0 && (size_t)l < n ? (size_t)l : 0;
    }
  }
  return 0;
}

size_t e1_protokoll_wlan_befehl(char *puf, size_t n, const char *ip, bool hotspot) {
  int l;
  if (!ip || !ip[0]) {
    l = snprintf(puf, n, "wlan -");
  } else if (strlen(ip) > 15u || strspn(ip, "0123456789.") != strlen(ip)) {
    return 0;
  } else {
    l = snprintf(puf, n, "wlan %s%s", hotspot ? "hotspot " : "", ip);
  }
  return l > 0 && (size_t)l < n ? (size_t)l : 0;
}

size_t e1_protokoll_sprache_befehl(char *puf, size_t n, const char *kuerzel) {
  if (!e1_protokoll_kuerzel_gueltig(kuerzel)) return 0;
  const int l = snprintf(puf, n, "sprache %s", kuerzel);
  return l > 0 && (size_t)l < n ? (size_t)l : 0;
}
