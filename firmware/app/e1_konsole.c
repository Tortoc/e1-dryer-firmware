/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "e1_konsole.h"

#include <string.h>

#include "e1_hal.h"
#include "lvgl.h"

static const char *const zustand_namen[] = {"bereit", "trocknen", "pause", "fertig", "fehler"};
static const char *const fehler_namen[] = {"-", "Sensor", "Übertemperatur",
                                           "Heizung wirkungslos"};
static const char *const ausgang_namen[4] = {"pb10", "pb12", "pb13", "pb14"};

static void schreiben(const char *s) { e1_hal_konsole_schreiben(s); }

/* Festkomma (Hundertstel) als Text, auch negativ: -105 → "-1.05" */
static const char *c100_text(char *p, unsigned n, int32_t w) {
  const uint32_t b = w < 0 ? (uint32_t)(-(int64_t)w) : (uint32_t)w;
  lv_snprintf(p, n, "%s%u.%02u", w < 0 ? "-" : "", (unsigned)(b / 100u), (unsigned)(b % 100u));
  return p;
}

static bool laeuft(const e1_app_t *a) {
  for (unsigned k = 0; k < E1_UI_KAMMERN; ++k) {
    const e1_kammer_zustand_t z = a->kammer[k].zustand;
    if (z == E1_KAMMER_TROCKNEN || z == E1_KAMMER_PAUSE) return true;
  }
  return false;
}

static void test_beenden(e1_app_t *a, const char *grund) {
  for (unsigned i = 0; i < 4u; ++i) {
    if (a->ui.test_an[i] && a->ui.testausgang) a->ui.testausgang(a->ui.kontext, i, false);
    a->ui.test_an[i] = false;
  }
  a->testmodus = false;
  schreiben("Testmodus beendet");
  schreiben(grund);
  schreiben("\n");
}

/* ---- Befehle -------------------------------------------------------------------- */

static void hilfe(void) {
  schreiben("Befehle:\n"
            "  status | M105        Messwerte und Zustand beider Boxen\n"
            "  diag                 Hardware- und Sensordiagnose\n"
            "  touch                Touch-Rohwerte\n"
            "  start 1|2 <°C> <min> Trocknung starten (°F: z. B. 110f)\n"
            "  pause 1|2 | weiter 1|2 | quittieren 1|2\n"
            "  stopp 1|2            Trocknung beenden\n"
            "  st                   Status maschinenlesbar (@S-Zeilen)\n"
            "  test an|aus          Testmodus (Heizung gesperrt)\n"
            "  ausgang PB10|PB12|PB13|PB14 an|aus   (nur im Testmodus)\n"
            "  neustart             Neustart (Bootloader prüft USB-Stick)\n"
            "  sprache [<kürzel>]   Display-Sprache zeigen/wählen (de, en, fr …)\n"
            "  sprachen             wählbare Sprachen\n"
            "  einstellung [<name> <wert>]  silent 0|1, box 0|1,\n"
            "                       display 0|1|5|10|30 (min), einheit c|f,\n"
            "                       tempschritt 1|5 (°C), zeitschritt 10|30 (min)\n"
            "  bild                 Firmware im Flash prüfen (Länge, CRC)\n"
            "  wlan [hotspot] <IP>|-  Adresse des WLAN-Moduls fürs Display\n"
            "  version | hilfe\n");
}

static void status(const e1_app_t *a) {
  char z[200], t[12], f[12], s[12], h[12];
  for (unsigned k = 0; k < E1_UI_KAMMERN; ++k) {
    const e1_kammer_t *km = &a->kammer[k];
    const e1_ui_messung_t *m = &a->messung[k];
    const uint32_t rest_min = (km->rest_ms + 59999u) / 60000u;
    const unsigned zi = (unsigned)km->zustand < 5u ? (unsigned)km->zustand : 4u;
    const unsigned fi = (unsigned)km->fehler < 4u ? (unsigned)km->fehler : 0u;
    if (m->gueltig) {
      c100_text(t, sizeof t, m->temperatur_c100);
      c100_text(f, sizeof f, m->feuchte_p100);
    } else {
      strcpy(t, "--");
      strcpy(f, "--");
    }
    c100_text(s, sizeof s, km->soll_c100);
    c100_text(h, sizeof h, (int32_t)a->heizung_ist[k] * 10);
    lv_snprintf(z, sizeof z,
                "Box %u: %s, %s \xC2\xB0" "C, %s %%rF, Soll %s \xC2\xB0" "C, Rest %u:%02u, "
                "Heizung %s %%, L\xC3\xBC" "fter %u %%, Box %s, Fehler %s\n",
                k + 1u, zustand_namen[zi], t, f, s, (unsigned)(rest_min / 60u),
                (unsigned)(rest_min % 60u), h, (unsigned)a->luefter_ist[k],
                e1_hal_box(k) ? "ja" : "fehlt", fehler_namen[fi]);
    schreiben(z);
  }
  if (a->testmodus) schreiben("Testmodus aktiv (Heizung gesperrt)\n");
}

/* Maschinenlesbar für das WLAN-Modul (esp32/README.md), eine Zeile je Box:
 * @S1 z=trocknen f=0 soll=5500 ist=4210 rf=1830 rest=7260 p=420 l=100 box=1 kl=1
 * ist/rf in 1/100 bzw. "-" ohne gültige Messung, rest in s, p in Promille,
 * l in %, kl = Kühlkörper-Lüfter. */
static void status_maschine(const e1_app_t *a) {
  char z[160], t[12], f[12];
  /* Gerätezustand vor den Box-Zeilen (das WLAN-Modul liest bis zur letzten
   * Box-Zeile): Display-Sprache, Einstellungen der Seite System (Silent,
   * Box-Erkennung, Display aus in min, Fahrenheit, Temperaturschritt in °C,
   * Zeitschritt in min) und die Vorgaben je Box (Soll in 1/100 °C, Dauer in
   * min), damit die Weboberfläche ihnen folgt:
   * @G sp=de si=0 be=1 da=0 fa=0 ts=5 zs=30 v1=5000,360 v2=5000,360 */
  lv_snprintf(z, sizeof z, "@G sp=%s si=%u be=%u da=%u fa=%u ts=%u zs=%u v1=%d,%u v2=%d,%u\n",
              e1_sprache_kuerzel(a->ui.sprache), a->ui.silent ? 1u : 0u,
              a->ui.box_erkennung ? 1u : 0u, (unsigned)a->ui.display_aus_min,
              a->ui.fahrenheit ? 1u : 0u, (unsigned)a->ui.temp_schritt_c,
              (unsigned)a->ui.zeit_schritt_min, (int)a->ui.vorgabe[0].soll_c100,
              (unsigned)a->ui.vorgabe[0].dauer_min, (int)a->ui.vorgabe[1].soll_c100,
              (unsigned)a->ui.vorgabe[1].dauer_min);
  schreiben(z);
  for (unsigned k = 0; k < E1_UI_KAMMERN; ++k) {
    const e1_kammer_t *km = &a->kammer[k];
    const e1_ui_messung_t *m = &a->messung[k];
    const unsigned zi = (unsigned)km->zustand < 5u ? (unsigned)km->zustand : 4u;
    if (m->gueltig) {
      lv_snprintf(t, sizeof t, "%d", (int)m->temperatur_c100);
      lv_snprintf(f, sizeof f, "%d", (int)m->feuchte_p100);
    } else {
      strcpy(t, "-");
      strcpy(f, "-");
    }
    lv_snprintf(z, sizeof z, "@S%u z=%s f=%u soll=%d ist=%s rf=%s rest=%u p=%u l=%u box=%u kl=%u\n",
                k + 1u, zustand_namen[zi], (unsigned)km->fehler, (int)km->soll_c100, t, f,
                (unsigned)((km->rest_ms + 999u) / 1000u), (unsigned)a->heizung_ist[k],
                (unsigned)a->luefter_ist[k], e1_hal_box(k) ? 1u : 0u, a->kuehler_ist ? 1u : 0u);
    schreiben(z);
  }
}

/* "sprache" meldet, "sprache <kürzel>" wählt die Display-Sprache (wie am
 * Gerät, wird gespeichert); "sprachen" listet die wählbaren. */
static void sprache(e1_app_t *a, const char *k) {
  if (!k) {
    schreiben("Sprache: ");
    schreiben(e1_sprache_kuerzel(a->ui.sprache));
    schreiben("\n");
    return;
  }
  e1_sprache_t s;
  if (!e1_sprache_aus_kuerzel(k, &s) || !e1_ui_sprache_waehlbar(s)) {
    schreiben("Fehler: Sprache nicht verfuegbar\n");
  } else if (!e1_ui_sprache_waehlen(&a->ui, s)) {
    schreiben("Fehler: erst die Touch-Kalibrierung beenden\n");
  } else {
    schreiben("ok\n");
  }
}

static bool zahl(const char *w, uint32_t max, uint32_t *wert);

/* "einstellung" meldet, "einstellung <name> <wert>" setzt eine Einstellung
 * der Seite System (wie am Display, wird gespeichert). */
static void einstellung(e1_app_t *a, const char *name, const char *wert) {
  if (!name) {
    char z[112];
    lv_snprintf(z, sizeof z,
                "Einstellungen: silent=%u box=%u display=%u einheit=%s tempschritt=%u "
                "zeitschritt=%u\n",
                a->ui.silent ? 1u : 0u, a->ui.box_erkennung ? 1u : 0u,
                (unsigned)a->ui.display_aus_min, a->ui.fahrenheit ? "f" : "c",
                (unsigned)a->ui.temp_schritt_c, (unsigned)a->ui.zeit_schritt_min);
    schreiben(z);
    return;
  }
  e1_ui_einst_t art;
  uint32_t v = 0;
  bool ok = true;
  if (!strcmp(name, "silent")) {
    art = E1_UI_EINST_SILENT;
    ok = zahl(wert, 1u, &v);
  } else if (!strcmp(name, "box")) {
    art = E1_UI_EINST_BOX_ERKENNUNG;
    ok = zahl(wert, 1u, &v);
  } else if (!strcmp(name, "display")) {
    art = E1_UI_EINST_DISPLAY_AUS;
    ok = zahl(wert, 255u, &v);
  } else if (!strcmp(name, "einheit")) {
    art = E1_UI_EINST_FAHRENHEIT;
    ok = wert && (!strcmp(wert, "c") || !strcmp(wert, "f"));
    v = ok && wert[0] == 'f';
  } else if (!strcmp(name, "tempschritt")) {
    art = E1_UI_EINST_TEMP_SCHRITT;
    ok = zahl(wert, 5u, &v);
  } else if (!strcmp(name, "zeitschritt")) {
    art = E1_UI_EINST_ZEIT_SCHRITT;
    ok = zahl(wert, 30u, &v);
  } else {
    schreiben("Fehler: einstellung silent|box 0|1, display 0|1|5|10|30, einheit c|f, "
              "tempschritt 1|5, zeitschritt 10|30\n");
    return;
  }
  if (!ok) {
    schreiben("Fehler: Wert nicht erlaubt\n");
  } else if (a->ui.kal_ebene) {
    schreiben("Fehler: erst die Touch-Kalibrierung beenden\n");
  } else if (!e1_ui_einstellung_setzen(&a->ui, art, v)) {
    schreiben("Fehler: Wert nicht erlaubt\n");
  } else {
    schreiben("ok\n");
  }
}

static void sprachen(const e1_app_t *a) {
  schreiben("Sprachen:");
  for (unsigned i = 0; i < E1_SPRACHEN; ++i) {
    if (!e1_ui_sprache_waehlbar((e1_sprache_t)i)) continue;
    schreiben(" ");
    schreiben(e1_sprache_kuerzel((e1_sprache_t)i));
  }
  schreiben("\n");
  (void)e1_texte_sprache_verfuegbar(a->ui.sprache); /* Paket der aktiven Sprache wieder laden */
}

static void diag(e1_app_t *a) {
  static char puffer[700];
  puffer[0] = 0;
  if (a->ui.diagnose_text) a->ui.diagnose_text(a->ui.kontext, puffer, sizeof puffer);
  schreiben(puffer);
}

static void touch(void) {
  char z[64];
  uint16_t x = 0, y = 0;
  const bool gedrueckt = e1_hal_touch_roh(&x, &y);
  lv_snprintf(z, sizeof z, "Touch %s, x %u, y %u\n", gedrueckt ? "gedrückt" : "frei",
              (unsigned)x, (unsigned)y);
  schreiben(z);
}

static int box_nummer(const char *w) {
  if (w && w[0] >= '1' && w[0] <= '0' + (int)E1_UI_KAMMERN && w[1] == 0) return w[0] - '1';
  return -1;
}

static int an_aus(const char *w) {
  if (!w) return -1;
  if (!strcmp(w, "an") || !strcmp(w, "1") || !strcmp(w, "on")) return 1;
  if (!strcmp(w, "aus") || !strcmp(w, "0") || !strcmp(w, "off")) return 0;
  return -1;
}

static void stopp(e1_app_t *a, const char *w) {
  const int k = box_nummer(w);
  if (k < 0) {
    schreiben("Fehler: stopp 1|2\n");
    return;
  }
  schreiben(e1_kammer_stoppen(&a->kammer[k]) == E1_ERG_OK ? "ok\n" : "Box läuft nicht\n");
}

/* Nicht negative Ganzzahl ohne Vorzeichen, höchstens max. */
static bool zahl(const char *w, uint32_t max, uint32_t *wert) {
  if (!w || !*w) return false;
  uint32_t v = 0;
  for (; *w; ++w) {
    if (*w < '0' || *w > '9') return false;
    v = v * 10u + (uint32_t)(*w - '0');
    if (v > max) return false;
  }
  *wert = v;
  return true;
}

static int hex_ziffer(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  return -1;
}
static bool sprach_sektor_loeschen(void *ctx, uint32_t adr) {
  (void)ctx;
  return e1_hal_sprachflash_loeschen(adr);
}

/* Paketübertragung in kleinen, quittierten Blöcken. Keine Löschoperation:
 * Ein Speicherplatz wird nur dann beschrieben, wenn er komplett leer ist. */
static void sprachpaket(e1_app_t *a, char *const w[4]) {
  if (!w[1]) { schreiben("Fehler: sprach beginn|daten|ende|abbruch|status|freigabe|sektor\n"); return; }
  if (!strcmp(w[1], "status")) {
    char b[96];
    lv_snprintf(b, sizeof b, "@L aktiv=%d ziel=%d pos=%u groesse=%u freigabe=%d rest=%u\n",
                (int)a->sprachspeicher.aktiv, (int)a->sprachspeicher.ziel,
                (unsigned)a->sprachspeicher.schreibpos, (unsigned)a->sprachspeicher.schreiblaenge,
                (int)a->sprachspeicher.raeum_ziel, (unsigned)a->sprachspeicher.raeum_rest);
    schreiben(b);
    return;
  }
  if (!strcmp(w[1], "abbruch")) {
    e1_sprachspeicher_abbrechen(&a->sprachspeicher);
    schreiben("ok\n");
    return;
  }
  if (laeuft(a) || a->testmodus || a->ui.gebaut == E1_SEITE_DIAGNOSE) {
    e1_sprachspeicher_abbrechen(&a->sprachspeicher);
    schreiben("Fehler: erst Trocknung und Diagnose beenden\n");
    return;
  }
  if (!strcmp(w[1], "beginn")) {
    uint32_t laenge;
    if (!zahl(w[2], E1_SPRACHPAKET_MAX, &laenge) ||
        !e1_sprachspeicher_beginnen(&a->sprachspeicher, laenge)) {
      schreiben("Fehler: kein leerer Sprachspeicher oder ungültige Länge\n");
      return;
    }
    schreiben("ok\n");
  } else if (!strcmp(w[1], "daten")) {
    uint8_t daten[20];
    const size_t n = w[2] ? strlen(w[2]) : 0;
    if (!n || n > sizeof daten * 2u || (n & 1u)) {
      schreiben("Fehler: ungültige Daten\n");
      return;
    }
    for (size_t i = 0; i < n / 2u; ++i) {
      const int hi = hex_ziffer(w[2][2u * i]), lo = hex_ziffer(w[2][2u * i + 1u]);
      if (hi < 0 || lo < 0) { schreiben("Fehler: ungültige Daten\n"); return; }
      daten[i] = (uint8_t)(hi * 16 + lo);
    }
    if (!e1_sprachspeicher_schreiben(&a->sprachspeicher, daten, (uint32_t)(n / 2u))) {
      e1_sprachspeicher_abbrechen(&a->sprachspeicher);
      schreiben("Fehler: Schreiben fehlgeschlagen\n");
      return;
    }
    schreiben("ok\n");
  } else if (!strcmp(w[1], "ende")) {
    if (!e1_texte_installation_abschliessen(&a->sprachspeicher)) {
      e1_sprachspeicher_abbrechen(&a->sprachspeicher);
      schreiben("Fehler: Sprachpaket ungültig\n");
      return;
    }
    schreiben("ok\n");
  } else if (!strcmp(w[1], "freigabe")) {
    uint32_t slot;
    if (!zahl(w[2], 1u, &slot) || !e1_sprachspeicher_freigabe_beginnen(&a->sprachspeicher, slot)) {
      schreiben("Fehler: Platz ist aktiv oder kein erkannter Sprachspeicher\n");
      return;
    }
    schreiben("ok\n");
  } else if (!strcmp(w[1], "sektor")) {
    if (!e1_sprachspeicher_freigabe_schritt(&a->sprachspeicher, sprach_sektor_loeschen)) {
      schreiben("Fehler: Sektor nicht freigegeben\n");
      return;
    }
    schreiben("ok\n");
  } else {
    schreiben("Fehler: sprach beginn|daten|ende|abbruch|status|freigabe|sektor\n");
  }
}

static void ergebnis(e1_ergebnis_t e) {
  switch (e) {
    case E1_ERG_OK: schreiben("ok\n"); break;
    case E1_ERG_KEINE_BOX: schreiben("Fehler: keine Box\n"); break;
    case E1_ERG_SENSOR: schreiben("Fehler: Sensor\n"); break;
    case E1_ERG_PARAMETER: schreiben("Fehler: Parameter\n"); break;
    case E1_ERG_ZUSTAND:
    default: schreiben("Fehler: Zustand\n"); break;
  }
}

/* start/pause/weiter/quittieren – dieselben Prüfungen wie am Display. */
static void kammer_befehl(e1_app_t *a, const char *befehl, char *const w[4]) {
  const int k = box_nummer(w[1]);
  if (k < 0) {
    schreiben("Fehler: Box 1|2\n");
    return;
  }
  e1_kammer_t *km = &a->kammer[k];
  if (!strcmp(befehl, "start")) {
    /* Temperatur in ganzen °C oder mit „f“ in °F („start 1 110f 240“, für
     * die Weboberfläche bei Anzeige in °F; umgerechnet wie am Display) */
    uint32_t grad, minuten;
    char t[8] = "";
    const size_t l = w[2] ? strlen(w[2]) : 0u;
    const bool fahrenheit = l >= 2u && l < sizeof t && w[2][l - 1u] == 'f';
    if (w[2] && l < sizeof t) {
      memcpy(t, w[2], l + 1u);
      if (fahrenheit) t[l - 1u] = 0;
    }
    if (!zahl(t, fahrenheit ? 400u : 200u, &grad) || !zahl(w[3], 100000u, &minuten)) {
      schreiben("Fehler: start 1|2 <\xC2\xB0" "C>|<\xC2\xB0" "F>f <min>\n");
      return;
    }
    const int32_t soll =
        fahrenheit ? e1_ui_fahrenheit_zu_c100((int32_t)grad) : (int32_t)grad * 100;
    if (a->ui.gebaut == E1_SEITE_DIAGNOSE) {
      schreiben("Fehler: Diagnose-Seite offen\n");
      return;
    }
    const e1_ergebnis_t e = e1_kammer_starten(km, soll, minuten);
    /* Wie ein Start am Display: Werte als Vorgabe der Box merken (gespeichert,
     * am Display und in der Weboberfläche als nächste Vorgabe) */
    if (e == E1_ERG_OK) {
      a->ui.vorgabe[k].soll_c100 = soll;
      a->ui.vorgabe[k].dauer_min = minuten;
    }
    ergebnis(e);
  } else if (!strcmp(befehl, "pause")) {
    ergebnis(e1_kammer_pausieren(km));
  } else if (!strcmp(befehl, "weiter")) {
    ergebnis(e1_kammer_fortsetzen(km));
  } else {
    ergebnis(e1_kammer_quittieren(km));
  }
}

static void test(e1_app_t *a, const char *w, uint32_t jetzt) {
  const int an = an_aus(w);
  if (an < 0) {
    schreiben(a->testmodus ? "Testmodus aktiv\n" : "Testmodus aus\n");
    return;
  }
  if (!an) {
    if (a->testmodus) test_beenden(a, "");
    return;
  }
  if (laeuft(a)) {
    schreiben("Fehler: erst alle Trocknungen beenden\n");
    return;
  }
  a->testmodus = true;
  a->testmodus_ms = jetzt;
  schreiben("Testmodus aktiv: Heizung gesperrt, Ende nach 5 min ohne Eingabe\n");
}

static void ausgang(e1_app_t *a, const char *name, const char *w) {
  if (!a->testmodus) {
    schreiben("Fehler: erst \"test an\"\n");
    return;
  }
  const int an = an_aus(w);
  for (unsigned i = 0; name && an >= 0 && i < 4u; ++i) {
    if (strcmp(name, ausgang_namen[i]) != 0) continue;
    a->ui.test_an[i] = an != 0;
    if (a->ui.testausgang) a->ui.testausgang(a->ui.kontext, i, an != 0);
    schreiben("ok\n");
    return;
  }
  schreiben("Fehler: ausgang PB10|PB12|PB13|PB14 an|aus\n");
}

/* Vier Zahlen 0–255 mit Punkten, z. B. 192.168.1.23 */
static bool ip_gueltig(const char *t) {
  unsigned teile = 0;
  while (teile < 4u) {
    unsigned wert = 0, ziffern = 0;
    for (; *t >= '0' && *t <= '9' && ziffern < 4u; ++t, ++ziffern) {
      wert = wert * 10u + (unsigned)(*t - '0');
    }
    if (ziffern == 0u || ziffern > 3u || wert > 255u) return false;
    ++teile;
    if (teile < 4u && *t++ != '.') return false;
  }
  return *t == 0;
}

/* Das WLAN-Modul meldet seine Adresse („wlan 192.168.1.23“, „wlan hotspot
 * 192.168.4.1“, „wlan -“) für System, Seite 3; ohne Meldung für
 * E1_KONSOLE_WLAN_MS gilt sie wieder als unbekannt. */
static void wlan(e1_app_t *a, char *const w[4], uint32_t jetzt) {
  const bool hotspot = w[1] && !strcmp(w[1], "hotspot");
  const char *adr = hotspot ? w[2] : w[1];
  if (!adr) {
    schreiben("WLAN: ");
    schreiben(a->ui.wlan[0] ? a->ui.wlan : "-");
    schreiben(a->ui.wlan_hotspot ? " (Hotspot)\n" : "\n");
    return;
  }
  if (!strcmp(adr, "-") && !hotspot) {
    adr = "";
  } else if (!ip_gueltig(adr)) {
    schreiben("Fehler: wlan [hotspot] <IP>|-\n");
    return;
  }
  e1_ui_wlan_setzen(&a->ui, adr, hotspot);
  a->wlan_bekannt = true;
  a->wlan_ms = jetzt;
  schreiben("ok\n");
}

void e1_konsole_befehl(e1_app_t *a, const char *zeile, uint32_t jetzt) {
  char p[E1_KONSOLE_ZEILE];
  char *w[4] = {0};
  unsigned n = 0, i = 0;
  /* Kleinschreibung, in Wörter zerlegen */
  for (; zeile[i] && i < sizeof p - 1u; ++i) {
    const char c = zeile[i];
    p[i] = (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c;
  }
  p[i] = 0;
  for (char *c = p; *c && n < 4u;) {
    while (*c == ' ' || *c == '\t') *c++ = 0;
    if (!*c) break;
    w[n++] = c;
    while (*c && *c != ' ' && *c != '\t') ++c;
  }
  if (!n) return;
  /* Nur Testbefehle verlängern den Testmodus; Statusabfragen (z. B. vom
   * WLAN-Modul alle 2 s) nicht (Review-Befund 8). */
  if (a->testmodus && (!strcmp(w[0], "test") || !strcmp(w[0], "ausgang"))) {
    a->testmodus_ms = jetzt;
  }

  if (!strcmp(w[0], "hilfe") || !strcmp(w[0], "help") || !strcmp(w[0], "?")) {
    hilfe();
  } else if (!strcmp(w[0], "status") || !strcmp(w[0], "m105")) {
    status(a);
  } else if (!strcmp(w[0], "st")) {
    status_maschine(a);
  } else if (!strcmp(w[0], "start") || !strcmp(w[0], "pause") || !strcmp(w[0], "weiter") ||
             !strcmp(w[0], "quittieren")) {
    kammer_befehl(a, w[0], w);
  } else if (!strcmp(w[0], "diag")) {
    diag(a);
  } else if (!strcmp(w[0], "touch")) {
    touch();
  } else if (!strcmp(w[0], "stopp") || !strcmp(w[0], "stop")) {
    stopp(a, w[1]);
  } else if (!strcmp(w[0], "test")) {
    test(a, w[1], jetzt);
  } else if (!strcmp(w[0], "sprach")) {
    sprachpaket(a, w);
  } else if (!strcmp(w[0], "ausgang")) {
    ausgang(a, w[1], w[2]);
  } else if (!strcmp(w[0], "version")) {
    schreiben("E1-Firmware ");
    schreiben(a->ui.version ? a->ui.version : "?");
    schreiben("\n");
  } else if (!strcmp(w[0], "sprache")) {
    sprache(a, w[1]);
  } else if (!strcmp(w[0], "sprachen")) {
    sprachen(a);
  } else if (!strcmp(w[0], "einstellung")) {
    einstellung(a, w[1], w[2]);
  } else if (!strcmp(w[0], "wlan")) {
    wlan(a, w, jetzt);
  } else if (!strcmp(w[0], "bild")) {
    /* Für das WLAN-Modul nach dem Installieren: "Bild: ok <Länge> <CRC>" */
    e1_kennblock_t kb;
    const e1_kb_ergebnis_t e = e1_hal_bild_pruefen(&kb);
    char t[64];
    if (e == E1_KB_OK) {
      lv_snprintf(t, sizeof t, "Bild: ok %lu %08lx\n", (unsigned long)kb.laenge,
                  (unsigned long)kb.crc);
    } else {
      lv_snprintf(t, sizeof t, "Bild: Fehler %s\n", e1_kb_text(e));
    }
    schreiben(t);
  } else if (!strcmp(w[0], "neustart")) {
    if (laeuft(a)) {
      schreiben("Fehler: erst alle Trocknungen beenden\n");
      return;
    }
    schreiben("Neustart\n");
    if (a->ui.neustart) a->ui.neustart(a->ui.kontext);
  } else {
    schreiben("Unbekannter Befehl, \"hilfe\" zeigt alle\n");
  }
}

void e1_konsole_zeichen(e1_app_t *a, char c, uint32_t jetzt) {
  if (c == '\r' || c == '\n') {
    const bool crlf = c == '\n' && a->konsole_cr;
    a->konsole_cr = c == '\r';
    if (crlf) return;
    schreiben("\n");
    if (a->konsole_empfangsfehler) {
      schreiben("Fehler: Empfangsfehler\n");
    } else if (a->konsole_ueberlauf) {
      schreiben("Fehler: Zeile zu lang\n");
    } else {
      a->konsole_zeile[a->konsole_laenge] = 0;
      e1_konsole_befehl(a, a->konsole_zeile, jetzt);
    }
    a->konsole_laenge = 0;
    a->konsole_ueberlauf = false;
    a->konsole_empfangsfehler = false;
    schreiben("> ");
    return;
  }
  a->konsole_cr = false;
  if (c == 0x08 || c == 0x7F) { /* Rücktaste */
    if (a->konsole_laenge) {
      --a->konsole_laenge;
      schreiben("\b \b");
    }
    return;
  }
  if (c == 0x03) { /* Strg-C: Zeile verwerfen */
    a->konsole_laenge = 0;
    a->konsole_ueberlauf = false;
    a->konsole_empfangsfehler = false;
    schreiben("^C\n> ");
    return;
  }
  if (c < 0x20 || c > 0x7E) return;
  if (a->konsole_laenge < E1_KONSOLE_ZEILE - 1u) {
    a->konsole_zeile[a->konsole_laenge++] = c;
    const char echo[2] = {c, 0};
    schreiben(echo);
  } else {
    a->konsole_ueberlauf = true;
  }
}

void e1_konsole_empfangsfehler(e1_app_t *a) {
  /* Zeichen gingen verloren (evtl. auch ein Zeilenende): die laufende Zeile
   * samt allem bis zum nächsten Zeilenende verwerfen (Review-Befund 10). */
  a->konsole_empfangsfehler = true;
  a->konsole_cr = false;
}

/* Zustandswechsel als Ereigniszeile melden (esp32/README.md). Solange eine
 * Eingabezeile halb empfangen ist, warten, damit Echo und Ereignis sich
 * nicht mischen; Zwischenzustände können dabei entfallen. */
static void ereignisse_melden(e1_app_t *a) {
  if (a->konsole_laenge) return;
  for (unsigned k = 0; k < E1_UI_KAMMERN; ++k) {
    const e1_kammer_t *km = &a->kammer[k];
    const uint8_t z = (uint8_t)km->zustand;
    const uint8_t alt = a->konsole_gemeldet[k];
    if (z == alt) continue;
    a->konsole_gemeldet[k] = z;
    char t[32];
    t[0] = 0;
    if (z == E1_KAMMER_TROCKNEN && alt != E1_KAMMER_PAUSE) {
      lv_snprintf(t, sizeof t, "@E%u start\n", k + 1u);
    } else if (z == E1_KAMMER_FERTIG) {
      lv_snprintf(t, sizeof t, "@E%u fertig\n", k + 1u);
    } else if (z == E1_KAMMER_FEHLER) {
      lv_snprintf(t, sizeof t, "@E%u fehler f=%u\n", k + 1u, (unsigned)km->fehler);
    } else if (z == E1_KAMMER_BEREIT && km->abbruch_durch_box &&
               (alt == E1_KAMMER_TROCKNEN || alt == E1_KAMMER_PAUSE)) {
      lv_snprintf(t, sizeof t, "@E%u box\n", k + 1u);
    }
    if (t[0]) schreiben(t);
  }
}

void e1_konsole_zyklus(e1_app_t *a, uint32_t jetzt) {
  ereignisse_melden(a);
  if (a->wlan_bekannt && jetzt - a->wlan_ms >= E1_KONSOLE_WLAN_MS) {
    a->wlan_bekannt = false; /* Modul fehlt oder schweigt */
    e1_ui_wlan_setzen(&a->ui, NULL, false);
  }
  if (!a->testmodus) return;
  if (laeuft(a)) {
    test_beenden(a, " (Trocknung gestartet)");
  } else if (jetzt - a->testmodus_ms >= E1_KONSOLE_TEST_MS) {
    test_beenden(a, " (5 min ohne Eingabe)");
  }
}
