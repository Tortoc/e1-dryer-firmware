/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "e1_app.h"

#include <string.h>

#include "e1/sensor.h"
#include "e1_hal.h"
#include "e1_konsole.h"

/* ---- Einstellungen ---------------------------------------------------------- */

static bool f_lesen(void *c, uint32_t adr, uint8_t *z, uint32_t n) {
  (void)c;
  return e1_hal_flash_lesen(adr, z, n);
}
static bool f_schreiben(void *c, uint32_t adr, const uint8_t *q, uint32_t n) {
  (void)c;
  return e1_hal_flash_schreiben(adr, q, n);
}
static bool f_loeschen(void *c, uint32_t adr) {
  (void)c;
  return e1_hal_flash_loeschen(adr);
}
static bool sprachflash_lesen(void *c, uint32_t adr, uint8_t *z, uint32_t n) {
  (void)c;
  return e1_hal_sprachflash_lesen(adr, z, n);
}
static bool sprachflash_schreiben(void *c, uint32_t adr, const uint8_t *q, uint32_t n) {
  (void)c;
  return e1_hal_sprachflash_schreiben(adr, q, n);
}

static void einstellungen_laden(e1_app_t *a) {
  memset(&a->speicher, 0, sizeof a->speicher);
  a->speicher.lesen = f_lesen;
  a->speicher.schreiben = f_schreiben;
  a->speicher.loeschen = f_loeschen;
  a->speicher.basis = E1_APP_EINST_ADRESSE;
  e1_einstellungen_standard(&a->einst);
  uint8_t p[E1_EINST_GROESSE];
  e1_einstellungen_t geladen = a->einst;
  a->einst_geladen = e1_speicher_laden(&a->speicher, p, sizeof p) &&
                     e1_einstellungen_entpacken(&geladen, p);
  if (a->einst_geladen) {
    (void)e1_einstellungen_pruefen(&geladen);
    a->einst = geladen;
  }
}

static void einstellungen_aus_ui(e1_app_t *a, e1_einstellungen_t *e) {
  *e = a->einst;
  e->sprache = (uint8_t)a->ui.sprache;
  e->fahrenheit = a->ui.fahrenheit;
  e->box_erkennung = a->ui.box_erkennung;
  e->silent = a->ui.silent;
  e->display_aus_min = a->ui.display_aus_min;
  e->temp_schritt_c = a->ui.temp_schritt_c;
  e->zeit_schritt_min = a->ui.zeit_schritt_min;
  for (unsigned i = 0; i < E1_UI_KAMMERN; ++i) e->vorgabe[i] = a->ui.vorgabe[i];
  if (a->ui.touch_neu_kalibriert) {
    e->touch = a->ui.touch_kal;
    e->touch_kalibriert = true;
  }
}

static void einstellungen_pflegen(e1_app_t *a, uint32_t jetzt) {
  e1_einstellungen_t neu;
  einstellungen_aus_ui(a, &neu);
  if (a->ui.touch_neu_kalibriert) {
    a->ui.touch_neu_kalibriert = false;
    e1_hal_touch_kalibrierung(&neu.touch);
  }
  if (!e1_einstellungen_gleich(&neu, &a->einst)) {
    a->einst = neu;
    a->einst_offen = true;
    a->einst_geaendert_ms = jetzt;
    a->speicher_versuche = 0;
  }
  const uint32_t frist = a->speicher_versuche ? E1_APP_SPEICHERN_WIEDERHOLEN_MS
                                              : E1_APP_SPEICHERN_NACH_MS;
  if (a->einst_offen && jetzt - a->einst_geaendert_ms >= frist) {
    uint8_t p[E1_EINST_GROESSE];
    e1_einstellungen_packen(&a->einst, p);
    if (e1_speicher_sichern(&a->speicher, p, sizeof p)) {
      a->einst_offen = false;
    } else {
      if (a->speicher_fehler < 0xFFFFu) ++a->speicher_fehler;
      /* Wiederholen (Review-Befund 9), nach dem letzten Versuch erst bei
       * der nächsten Änderung. */
      a->einst_geaendert_ms = jetzt;
      if (++a->speicher_versuche >= E1_APP_SPEICHERN_VERSUCHE) a->einst_offen = false;
    }
  }
}

/* ---- Kammern ------------------------------------------------------------------ */

static void ausgaenge(e1_app_t *a, unsigned k, e1_ausgaenge_t aus) {
  uint16_t heizung = aus.heizung_promille;
  uint8_t luefter = 0;
  if (aus.luefter_ein) {
    luefter = aus.luefter_leise ? E1_APP_LUEFTER_LEISE_PROZENT : a->einst.silent ? 70u : 100u;
  }
  /* Diagnose-Seite bzw. Testmodus der Konsole: Heizung aus, Lüfter
   * zusätzlich per Test einschaltbar. Verlangt die Kammer Kühlung, bleibt
   * er an (Review-Befund 2). */
  if (a->ui.gebaut == E1_SEITE_DIAGNOSE || a->testmodus) {
    heizung = 0;
    if (a->ui.test_an[k == 0u ? 1u : 3u]) luefter = 100u;
  }
  a->heizung_ist[k] = heizung;
  a->luefter_ist[k] = luefter;
  e1_hal_heizung(k, heizung);
  e1_hal_luefter(k, luefter);
}

/* Kühlkörper-Lüfter PB13 (am Gerät 2026-11-17 bestätigt): an, solange eine
 * Kammer trocknet, pausiert, geheizt wird, im Fehler steht oder wärmer als
 * die Lüfter-Nachlaufgrenze ist, danach E1_APP_KUEHLER_NACHLAUF_MS Nachlauf
 * (Nutzerentscheidung statt der 60-s-Logik des Originals). Die Temperatur
 * ersetzt nach einem Neustart den verlorenen Nachlauf (Review-Befund 3).
 * Diagnose-Seite und Testmodus können ihn zusätzlich einschalten. */
static void kuehler_pflegen(e1_app_t *a, uint32_t jetzt) {
  bool bedarf = false;
  for (unsigned k = 0; k < E1_UI_KAMMERN; ++k) {
    const e1_kammer_t *km = &a->kammer[k];
    const e1_kammer_zustand_t z = km->zustand;
    if (z == E1_KAMMER_TROCKNEN || z == E1_KAMMER_PAUSE || z == E1_KAMMER_FEHLER ||
        a->heizung_ist[k] > 0u || a->zu_heiss[k]) {
      bedarf = true;
    }
    if (a->messung[k].gueltig &&
        a->messung[k].temperatur_c100 > km->param.luefter_nachlauf_c100) {
      bedarf = true;
    }
  }
  if (bedarf) {
    a->kuehler_nachlauf = true;
    a->kuehler_bis_ms = jetzt + E1_APP_KUEHLER_NACHLAUF_MS;
  } else if (a->kuehler_nachlauf && (int32_t)(jetzt - a->kuehler_bis_ms) >= 0) {
    a->kuehler_nachlauf = false;
  }
  a->kuehler_ist = bedarf || a->kuehler_nachlauf;
  if ((a->ui.gebaut == E1_SEITE_DIAGNOSE || a->testmodus) && a->ui.test_an[2]) {
    a->kuehler_ist = true;
  }
  e1_hal_sonderausgang(1, a->kuehler_ist);
}

static void kammer_zyklus(e1_app_t *a, unsigned k, uint32_t jetzt) {
  e1_eingaenge_t ein;
  ein.messung_gueltig = a->messung[k].gueltig;
  ein.ist_c100 = a->messung[k].temperatur_c100;
  ein.box_vorhanden = e1_hal_box(k);
  ein.zu_heiss = a->zu_heiss[k];
  ausgaenge(a, k, e1_kammer_zyklus(&a->kammer[k], jetzt, &ein));
}

static void nach_befehl(void *kontext, unsigned k) {
  e1_app_t *a = kontext;
  kammer_zyklus(a, k, e1_hal_millis());
}

static void sensor(e1_app_t *a, unsigned k, uint32_t jetzt) {
  /* Nachgeholter Zyklus direkt nach dem vorigen (Hauptschleife war länger als
   * ein Zyklus blockiert, z. B. Neuzeichnen): Messung läuft noch. Nicht
   * abholen, sonst NACK und die Anzeige springt kurz auf "--"; der letzte
   * Messwert bleibt gültig. */
  if (e1_hal_millis() - a->sensor_ausgeloest_ms[k] < E1_APP_SENSOR_WANDLUNG_MS) return;
  uint8_t roh[4];
  e1_messwert_t m;
  e1_ui_messung_t *z = &a->messung[k];
  a->roh_ok[k] = e1_hal_sensor_abholen(k, roh);
  if (a->roh_ok[k]) memcpy(a->roh[k], roh, 4);
  const e1_sensor_status_t st = a->roh_ok[k] ? e1_sensor_umrechnen(roh, &m)
                                             : E1_SENSOR_KEINE_ANTWORT;
  a->zu_heiss[k] = st == E1_SENSOR_ZU_HEISS;
  if (a->roh_ok[k]) {
    a->eingefroren[k] = e1_sensor_eingefroren(
        &a->wache[k], roh, a->kammer[k].zustand == E1_KAMMER_TROCKNEN, jetzt);
  }
  if (st == E1_SENSOR_OK && !a->eingefroren[k]) {
    z->gueltig = true;
    z->temperatur_c100 = m.temperatur_c100;
    z->feuchte_p100 = m.feuchte_p100;
    a->sensor_fehler[k] = 0;
  } else {
    z->gueltig = false;
    if (a->sensor_fehler[k] < 255u) ++a->sensor_fehler[k];
  }
  (void)e1_hal_sensor_ausloesen(k);
  a->sensor_ausgeloest_ms[k] = e1_hal_millis();
}

static void zyklus(e1_app_t *a, uint32_t jetzt) {
  e1_konsole_zyklus(a, jetzt);
  for (unsigned k = 0; k < E1_UI_KAMMERN; ++k) {
    sensor(a, k, jetzt);
    kammer_zyklus(a, k, jetzt);
  }
  kuehler_pflegen(a, jetzt);
  ++a->zyklen;
  /* Nur füttern, wenn der Regelzyklus tatsächlich lief. */
  e1_hal_watchdog();
}

/* ---- Display-Abschaltung ------------------------------------------------------------- */

static void display_wecken(e1_app_t *a, uint32_t jetzt) {
  a->bedient_ms = jetzt;
  if (!a->display_dunkel) return;
  a->display_dunkel = false;
  e1_hal_hintergrundlicht(true);
}

/* Licht aus nach der eingestellten Zeit ohne Berührung (nie während der
 * Kalibrierung). Eine Berührung im Dunkeln weckt nur und löst nichts aus;
 * eine neue Meldung (Fertig, Fehler …) weckt ebenfalls. */
static void display_pflegen(e1_app_t *a, uint32_t jetzt) {
  /* Bedienung erkennt LVGL (Ruhezeit wird kleiner); gezählt wird in
   * Anwendungszeit. */
  const uint32_t inaktiv = lv_display_get_inactive_time(lv_display_get_default());
  if (inaktiv < a->lv_inaktiv_ms) a->bedient_ms = jetzt;
  a->lv_inaktiv_ms = inaktiv;
  if (a->ui.dialog != a->letzter_dialog) {
    a->letzter_dialog = a->ui.dialog;
    if (a->ui.dialog != E1_DIALOG_KEINER) display_wecken(a, jetzt);
  }
  if (a->display_dunkel) {
    uint16_t x, y;
    if (e1_hal_touch_roh(&x, &y)) {
      lv_indev_t *eingabe = lv_indev_get_next(NULL);
      if (eingabe) lv_indev_wait_release(eingabe);
      display_wecken(a, jetzt);
    }
    return;
  }
  const uint32_t frist_ms = (uint32_t)a->einst.display_aus_min * 60000u;
  if (a->ui.kal_ebene) a->bedient_ms = jetzt;
  if (frist_ms && jetzt - a->bedient_ms >= frist_ms) {
    a->display_dunkel = true;
    e1_hal_hintergrundlicht(false);
  }
}

/* ---- Diagnose -------------------------------------------------------------------- */

static void diagnose_text(void *kontext, char *p, unsigned n) {
  e1_app_t *a = kontext;
  unsigned l = 0;
  e1_hal_diagnose(p, n);
  while (l < n && p[l]) ++l;
  for (unsigned k = 0; k < E1_UI_KAMMERN && l < n; ++k) {
    const e1_ui_messung_t *m = &a->messung[k];
    const int32_t t = m->temperatur_c100;
    l += (unsigned)lv_snprintf(
        p + l, n - l, "Box %u: %s %02x%02x %02x%02x  %d.%02d\xC2\xB0" "C  %d.%02d %%  Box %s\n"
                      "   Zustand %d, Heizung %u.%u %%, Lüfter %u %%\n",
        k + 1u,
        m->gueltig ? "ok"
        : !a->roh_ok[k] ? "keine Antwort"
        : a->zu_heiss[k] ? "zu heiß"
        : a->eingefroren[k] ? "eingefroren"
                         : "unplausibel",
        a->roh[k][0], a->roh[k][1], a->roh[k][2], a->roh[k][3], (int)(t / 100),
        (int)((t < 0 ? -t : t) % 100), (int)(m->feuchte_p100 / 100),
        (int)(m->feuchte_p100 % 100), e1_hal_box(k) ? "ja" : "fehlt",
        (int)a->kammer[k].zustand, (unsigned)(a->heizung_ist[k] / 10u),
        (unsigned)(a->heizung_ist[k] % 10u), (unsigned)a->luefter_ist[k]);
  }
  uint16_t x = 0, y = 0;
  const bool gedrueckt = e1_hal_touch_roh(&x, &y);
  if (l < n) {
    l += (unsigned)lv_snprintf(p + l, n - l, "Touch roh: %s x %u y %u\nZyklen %u  Einstellungen %s, %u Speicherfehler\n",
                               gedrueckt ? "gedrückt" : "frei", x, y, (unsigned)a->zyklen,
                               a->einst_geladen ? "aus Flash" : "Standard",
                               (unsigned)a->speicher_fehler);
  }
}

static void neustart(void *kontext) {
  (void)kontext;
  e1_hal_neustart();
}

/* Lüfter (PB12/PB13/PB14) setzt der Regelzyklus aus test_an zusammen mit
 * dem Kühlbedarf; direkt geschaltet wird nur PB10. */
static void testausgang(void *kontext, unsigned nr, bool an) {
  (void)kontext;
  if (nr == 0u) e1_hal_sonderausgang(0, an);
}

/* ---- Öffentlich ------------------------------------------------------------- */

void e1_app_init(e1_app_t *a, const char *version) {
  memset(a, 0, sizeof *a);
  e1_texte_paket_setzen(NULL);
  if (e1_sprachspeicher_init(&a->sprachspeicher, sprachflash_lesen, sprachflash_schreiben,
                              NULL, E1_APP_SPRACHEN_ADRESSE, E1_SPRACHEN_PAKET, T_TEXTE) &&
      a->sprachspeicher.aktiv >= 0) {
    e1_texte_paket_setzen(&a->sprachspeicher.paket);
  }
  einstellungen_laden(a);
  const uint32_t jetzt = e1_hal_millis();
  e1_kammer_param_t p;
  e1_kammer_param_standard(&p);
  e1_kammer_t *k[E1_UI_KAMMERN];
  for (unsigned i = 0; i < E1_UI_KAMMERN; ++i) {
    e1_kammer_init(&a->kammer[i], &p, jetzt);
    k[i] = &a->kammer[i];
    e1_hal_heizung(i, 0);
    e1_hal_luefter(i, 0);
    (void)e1_hal_sensor_ausloesen(i);
    a->sensor_ausgeloest_ms[i] = jetzt;
  }
  if (a->einst.touch_kalibriert) e1_hal_touch_kalibrierung(&a->einst.touch);
  e1_ui_init(&a->ui, k, a->messung, nach_befehl, a, version, &a->einst);
  a->ui.touch_roh = e1_hal_touch_roh;
  a->ui.diagnose_text = diagnose_text;
  a->ui.testausgang = testausgang;
  a->ui.neustart = neustart;
  a->ui.update_datei = e1_hal_eigener_bootloader() ? "E1_FW.BIN" : "update.GZH";
  if (!a->einst.touch_kalibriert && e1_hal_touch_kalibrierung_noetig()) {
    e1_ui_kalibrierung_starten(&a->ui);
  }
  a->letzter_zyklus_ms = jetzt;
  a->letzte_ui_ms = jetzt;
  a->bedient_ms = jetzt;
}

void e1_app_schritt(e1_app_t *a) {
  const uint32_t jetzt = e1_hal_millis();
  display_pflegen(a, jetzt);
  for (unsigned n = 0; n < E1_KONSOLE_ZEICHEN_JE_SCHRITT; ++n) {
    const int c = e1_hal_konsole_lesen();
    if (c == E1_HAL_KONSOLE_FEHLER) {
      e1_konsole_empfangsfehler(a);
      continue;
    }
    if (c < 0) break;
    e1_konsole_zeichen(a, (char)c, jetzt);
  }
  if (jetzt - a->letzter_zyklus_ms >= E1_APP_ZYKLUS_MS) {
    /* Nachholen begrenzen (z. B. nach langer Blockade): Takt neu ausrichten */
    if (jetzt - a->letzter_zyklus_ms > 10u * E1_APP_ZYKLUS_MS) {
      a->letzter_zyklus_ms = jetzt;
    } else {
      a->letzter_zyklus_ms += E1_APP_ZYKLUS_MS;
    }
    zyklus(a, jetzt);
  }
  if (jetzt - a->letzte_ui_ms >= E1_APP_UI_MS) {
    a->letzte_ui_ms = jetzt;
    e1_ui_aktualisieren(&a->ui);
    einstellungen_pflegen(a, jetzt);
  }
}
