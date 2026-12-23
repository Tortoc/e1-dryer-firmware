/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "e1_ui.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "e1_symbole.h"
#include "schriften/e1_schriften.h"

extern const lv_image_dsc_t e1_logo[];
extern const unsigned e1_logo_anzahl;

/* ---- Gestaltung ---------------------------------------------------------- */

#define F_HINTERGRUND 0x1A1A1Au
#define F_LEISTE 0x141414u
#define F_LINIE 0x3A3A3Au
#define F_FLAECHE 0x242424u
#define F_KNOPF 0x2E2E2Eu
#define F_KNOPF_GEDRUECKT 0x474747u
#define F_TEXT 0xE8E8E8u
#define F_GEDAEMPFT 0x9A9A9Au
#define F_ROT 0xE5484Du
#define F_BLAU 0x3B82F6u
#define F_GRUEN 0x30A46Cu
#define F_GELB 0xF5A524u
#define F_PRIMAER 0x2F80EDu
#define F_DURCHSICHTIG 0xFFFFFFFFu

#define SEITE_X 8
#define SEITE_BREITE 464 /* Seiten über die ganze Breite (ohne Navigationsleiste) */
#define INHALT_BREITE 400 /* Einstellen-Fenster und Tastenfeld */
#define HOEHE 320

#define GRAD "\xC2\xB0"
#define TEMP_MIN_GRAD (E1_SOLL_MIN_C100 / 100)
#define TEMP_MAX_GRAD (E1_SOLL_MAX_C100 / 100)

typedef struct {
  const char *name;
  int32_t soll_c100;
  uint32_t dauer_min;
} voreinstellung_t;

/* Richtwerte, abgeglichen mit Hersteller- und Fachangaben (Prusa u. a.,
 * 2026-11-18), max. 80 °C wie das Gerät. Materialien mit
 * gleichen Werten in einer Zeile (Nutzerwunsch). TPU braucht wärmer als
 * PLA (≈ 60 °C) und steht deshalb bei PETG; PA/PC eigentlich 85–90 °C,
 * bei 80 °C dafür länger. */
static const voreinstellung_t voreinstellungen[] = {
    {"PLA / PVA", 5000, 360},
    {"PETG / TPU", 6000, 360},
    {"ABS / ASA", 8000, 240},
    {"PA (Nylon) / PC", 8000, 720},
};
#define VOR_ANZAHL (sizeof voreinstellungen / sizeof voreinstellungen[0])


static const char *tx(const e1_ui_t *ui, e1_text_t id) { return e1_text(ui->sprache, id); }
_Static_assert(E1_SPRACHEN == E1_EINST_SPRACHEN, "Sprachanzahl muss übereinstimmen");
#define SPRACHEN_WAEHLBAR E1_UI_SPRACHEN_WAEHLBAR
#define PRO_SEITE E1_UI_SPRACHEN_PRO_SEITE
static const char *const sprachname[E1_SPRACHEN] = {
    "Deutsch", "English", "Français", "Español", "Italiano", "Português",
    "Türkçe", "Čeština", "Polski", "Українська", "Ελληνικά",
    "简体中文", "日本語", "한국어"};

/* ---- Bausteine ------------------------------------------------------------ */

static lv_obj_t *flaeche(lv_obj_t *eltern, int32_t x, int32_t y, int32_t b, int32_t h,
                         uint32_t farbe, bool rand) {
  lv_obj_t *o = lv_obj_create(eltern);
  lv_obj_remove_style_all(o);
  lv_obj_set_pos(o, x, y);
  lv_obj_set_size(o, b, h);
  if (farbe != F_DURCHSICHTIG) {
    lv_obj_set_style_bg_color(o, lv_color_hex(farbe), 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
  }
  lv_obj_set_style_radius(o, 10, 0);
  if (rand) {
    lv_obj_set_style_border_width(o, 1, 0);
    lv_obj_set_style_border_color(o, lv_color_hex(F_LINIE), 0);
  }
  lv_obj_set_scrollable(o, false);
  return o;
}

static lv_obj_t *text(lv_obj_t *eltern, const lv_font_t *schrift, uint32_t farbe,
                      const char *inhalt) {
  lv_obj_t *l = lv_label_create(eltern);
  lv_obj_set_style_text_font(l, schrift, 0);
  lv_obj_set_style_text_color(l, lv_color_hex(farbe), 0);
  lv_label_set_text(l, inhalt);
  return l;
}

static lv_obj_t *knopf(lv_obj_t *eltern, int32_t x, int32_t y, int32_t b, int32_t h,
                       uint32_t farbe, const lv_font_t *schrift, const char *inhalt,
                       lv_event_cb_t aktion, void *ui, uintptr_t index) {
  lv_obj_t *k = lv_button_create(eltern);
  lv_obj_remove_style_all(k);
  lv_obj_set_pos(k, x, y);
  lv_obj_set_size(k, b, h);
  lv_obj_set_style_radius(k, 8, 0);
  lv_obj_set_style_bg_opa(k, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(k, lv_color_hex(farbe), 0);
  lv_obj_set_style_bg_color(k, lv_color_hex(F_KNOPF_GEDRUECKT), LV_STATE_PRESSED);
  lv_obj_set_style_opa(k, LV_OPA_40, LV_STATE_DISABLED);
  lv_obj_set_user_data(k, (void *)index);
  lv_obj_t *l = text(k, schrift, F_TEXT, inhalt);
  lv_obj_update_layout(l);
  if (lv_obj_get_width(l) > b - 12 && schrift == &e1_schrift_20) {
    lv_obj_set_style_text_font(l, &e1_schrift_14, 0);
    lv_obj_update_layout(l);
  }
  if (lv_obj_get_width(l) > b - 12) {
    lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_width(l, b - 12);
  }
  lv_obj_center(l);
  if (aktion) lv_obj_add_event_cb(k, aktion, LV_EVENT_CLICKED, ui);
  return k;
}

static unsigned index_von(lv_event_t *e) {
  lv_obj_t *o = lv_event_get_current_target(e);
  return (unsigned)(uintptr_t)lv_obj_get_user_data(o);
}

static void aktiviert(lv_obj_t *o, bool an) {
  if (an) {
    lv_obj_remove_state(o, LV_STATE_DISABLED);
  } else {
    lv_obj_add_state(o, LV_STATE_DISABLED);
  }
}

/* ---- Formatierung ----------------------------------------------------------- */

static int32_t in_einheit(const e1_ui_t *ui, int32_t c100) {
  return ui->fahrenheit ? c100 * 9 / 5 + 3200 : c100;
}

static const char *einheit(const e1_ui_t *ui) { return ui->fahrenheit ? GRAD "F" : GRAD "C"; }

static void temp_zehntel(const e1_ui_t *ui, char *puffer, size_t n, int32_t c100) {
  const int32_t v = in_einheit(ui, c100);
  const int32_t z = (v >= 0 ? v + 5 : v - 5) / 10;
  const int32_t betrag = z < 0 ? -z : z;
  lv_snprintf(puffer, n, "%s%d.%d%s", z < 0 ? "-" : "", (int)(betrag / 10), (int)(betrag % 10),
              einheit(ui));
}

static void temp_ganz(const e1_ui_t *ui, char *puffer, size_t n, int32_t c100) {
  const int32_t v = in_einheit(ui, c100);
  const int32_t g = (v >= 0 ? v + 50 : v - 50) / 100;
  lv_snprintf(puffer, n, "%d%s", (int)g, einheit(ui));
}

static const char *zustand_text(const e1_ui_t *ui, e1_kammer_zustand_t z) {
  switch (z) {
    case E1_KAMMER_TROCKNEN: return tx(ui, T_TROCKNET);
    case E1_KAMMER_PAUSE: return tx(ui, T_PAUSIERT);
    case E1_KAMMER_FERTIG: return tx(ui, T_FERTIG);
    case E1_KAMMER_FEHLER: return tx(ui, T_FEHLER);
    case E1_KAMMER_BEREIT:
    default: return tx(ui, T_BEREIT);
  }
}

static uint32_t zustand_farbe(e1_kammer_zustand_t z) {
  switch (z) {
    case E1_KAMMER_TROCKNEN: return F_GELB;
    case E1_KAMMER_PAUSE: return F_BLAU;
    case E1_KAMMER_FERTIG: return F_GRUEN;
    case E1_KAMMER_FEHLER: return F_ROT;
    case E1_KAMMER_BEREIT:
    default: return F_GEDAEMPFT;
  }
}

static const char *grund_text(const e1_ui_t *ui, e1_ergebnis_t erg) {
  switch (erg) {
    case E1_ERG_KEINE_BOX: return tx(ui, T_GRUND_KEINE_BOX);
    case E1_ERG_SENSOR: return tx(ui, T_GRUND_SENSOR);
    case E1_ERG_PARAMETER: return tx(ui, T_GRUND_PARAMETER);
    case E1_ERG_ZUSTAND:
    case E1_ERG_OK:
    default: return tx(ui, T_GRUND_ZUSTAND);
  }
}

static const char *fehler_text(const e1_ui_t *ui, e1_fehler_t f) {
  switch (f) {
    case E1_FEHLER_SENSOR: return tx(ui, T_FEHLER_SENSOR);
    case E1_FEHLER_UEBERTEMPERATUR: return tx(ui, T_FEHLER_UEBERTEMPERATUR);
    case E1_FEHLER_HEIZUNG_WIRKUNGSLOS: return tx(ui, T_FEHLER_HEIZUNG);
    case E1_FEHLER_KEINER:
    default: return tx(ui, T_FEHLER);
  }
}

/* ---- Verzögerte Änderungen -------------------------------------------------- */

static void dialog_zeichnen(e1_ui_t *ui);
static void einstellen_zeichnen(e1_ui_t *ui);
static void aufbauen(e1_ui_t *ui);
static void seite_bauen(e1_ui_t *ui, e1_seite_t seite);

static void ausstehendes_ausfuehren(void *daten) {
  e1_ui_t *ui = daten;
  ui->async_geplant = false;
  if (ui->ziel_neu_aufbauen) {
    ui->ziel_neu_aufbauen = false;
    ui->ziel_dialog = false;
    ui->seite = ui->ziel_seite;
    aufbauen(ui);
    return;
  }
  if (ui->ziel_einstellen) {
    ui->ziel_einstellen = false;
    einstellen_zeichnen(ui);
  }
  if (ui->ziel_dialog) {
    ui->ziel_dialog = false;
    dialog_zeichnen(ui);
  }
  if (ui->ziel_seite != ui->gebaut) seite_bauen(ui, ui->ziel_seite);
}

/* Änderungen, die das auslösende Objekt löschen würden, erst nach dem Ereignis. */
static void spaeter(e1_ui_t *ui) {
  if (ui->async_geplant) return;
  ui->async_geplant = true;
  lv_async_call(ausstehendes_ausfuehren, ui);
}

static void seite_anfordern(e1_ui_t *ui, e1_seite_t seite) {
  ui->ziel_seite = seite;
  spaeter(ui);
}

/* ---- Dialoge -------------------------------------------------------------- */

static void dialog_oeffnen(e1_ui_t *ui, e1_dialog_t art, unsigned box, const char *titel,
                           const char *inhalt) {
  ui->dialog = art;
  ui->dialog_box = box;
  lv_snprintf(ui->dialog_titel, sizeof ui->dialog_titel, "%s", titel);
  lv_snprintf(ui->dialog_text, sizeof ui->dialog_text, "%s", inhalt);
  if (ui->dialog_spaeter) {
    /* Der auslösende Knopf gehört zum alten Dialog: nicht in seinem eigenen
     * Ereignis löschen, sondern nach dem Ereignis neu zeichnen. */
    ui->ziel_dialog = true;
    spaeter(ui);
    return;
  }
  dialog_zeichnen(ui);
}

/* Aus dem Dialogknopf heraus: sofort ausblenden, Objekte später löschen. */
static void dialog_schliessen(e1_ui_t *ui) {
  ui->dialog = E1_DIALOG_KEINER;
  lv_obj_set_hidden(ui->dialog_ebene, true);
  for (unsigned i = 0; i < sizeof ui->dialog_knopf / sizeof ui->dialog_knopf[0]; ++i) {
    ui->dialog_knopf[i] = NULL;
  }
  ui->ziel_dialog = true;
  spaeter(ui);
}

static void befehl_fertig(e1_ui_t *ui, unsigned box) {
  if (ui->nach_befehl) ui->nach_befehl(ui->kontext, box);
}

static void anzeige_auffrischen(e1_ui_t *ui);

/* Ist die Aktion des Auswahldialogs (Start, Pause, Stopp) für die Box
 * möglich? Start setzt pausierte Läufe fort. */
static bool moeglich(const e1_ui_t *ui, e1_dialog_t aktion, unsigned box) {
  const e1_kammer_zustand_t z = ui->kammer[box]->zustand;
  switch (aktion) {
    case E1_DIALOG_START:
      return z == E1_KAMMER_BEREIT || z == E1_KAMMER_FERTIG || z == E1_KAMMER_PAUSE;
    case E1_DIALOG_PAUSE:
      return z == E1_KAMMER_TROCKNEN;
    case E1_DIALOG_STOPP:
      return z == E1_KAMMER_TROCKNEN || z == E1_KAMMER_PAUSE || z == E1_KAMMER_FERTIG;
    default:
      return false;
  }
}

static bool auswahl_dialog(e1_dialog_t d) {
  return d == E1_DIALOG_START || d == E1_DIALOG_PAUSE || d == E1_DIALOG_STOPP;
}

static void start_fehler(e1_ui_t *ui, unsigned box, e1_ergebnis_t erg);

/* Aktion für eine Box ausführen; liefert das Ergebnis. */
static e1_ergebnis_t aktion_ausfuehren(e1_ui_t *ui, e1_dialog_t aktion, unsigned b) {
  e1_kammer_t *k = ui->kammer[b];
  if (aktion == E1_DIALOG_PAUSE) return e1_kammer_pausieren(k);
  if (aktion == E1_DIALOG_STOPP) return e1_kammer_stoppen(k);
  if (k->zustand == E1_KAMMER_PAUSE) return e1_kammer_fortsetzen(k);
  return e1_kammer_starten(k, ui->vorgabe[b].soll_c100, ui->vorgabe[b].dauer_min);
}

static bool trocknung_laeuft(const e1_ui_t *ui);
static void hinweis(e1_ui_t *ui, const char *titel, const char *inhalt);

/* Start/Pause/Stopp für die Boxen in maske (Bit 0 = Box 1), soweit möglich;
 * der erste Fehler erscheint als Hinweis. im_dialog: aus dem Auswahldialog
 * heraus (der wird geschlossen, der Hinweis erst danach gezeichnet). */
static void aktion_boxen(e1_ui_t *ui, e1_dialog_t aktion, unsigned maske, bool im_dialog) {
  bool fehler = false;
  unsigned fehler_box = 0;
  e1_ergebnis_t fehler_erg = E1_ERG_OK;
  for (unsigned k = 0; k < E1_UI_KAMMERN; ++k) {
    if ((maske & (1u << k)) && moeglich(ui, aktion, k)) {
      const e1_ergebnis_t erg = aktion_ausfuehren(ui, aktion, k);
      befehl_fertig(ui, k);
      if (erg != E1_ERG_OK && !fehler) {
        fehler = true;
        fehler_box = k;
        fehler_erg = erg;
      }
    }
  }
  if (im_dialog) dialog_schliessen(ui);
  if (fehler) {
    ui->dialog_spaeter = im_dialog;
    start_fehler(ui, fehler_box, fehler_erg);
    ui->dialog_spaeter = false;
  }
  anzeige_auffrischen(ui);
}

static void bei_dialog_knopf(lv_event_t *e) {
  e1_ui_t *ui = lv_event_get_user_data(e);
  const unsigned knopf_nr = index_von(e);
  const unsigned box = ui->dialog_box;
  switch (ui->dialog) {
    case E1_DIALOG_FEHLER:
      (void)e1_kammer_quittieren(ui->kammer[box]);
      befehl_fertig(ui, box);
      break;
    case E1_DIALOG_START:
    case E1_DIALOG_PAUSE:
    case E1_DIALOG_STOPP: {
      /* 1 = Box 1, 2 = Box 2, 3 = beide, 0 = Abbrechen */
      const unsigned maske = knopf_nr == 3u ? 3u : knopf_nr ? 1u << (knopf_nr - 1u) : 0u;
      aktion_boxen(ui, ui->dialog, maske, true);
      return;
    }
    case E1_DIALOG_UPDATE:
      /* Erneut prüfen: Zwischen Öffnen und Bestätigen kann z. B. über die
       * Konsole eine Trocknung gestartet worden sein (Review-Befund 4). */
      if (knopf_nr == 1u && trocknung_laeuft(ui)) {
        dialog_schliessen(ui);
        ui->dialog_spaeter = true;
        hinweis(ui, tx(ui, T_UPDATE), tx(ui, T_UPDATE_GESPERRT));
        ui->dialog_spaeter = false;
        return;
      }
      if (knopf_nr == 1u && ui->neustart) ui->neustart(ui->kontext);
      break;
    case E1_DIALOG_SPRACHE:
      if (knopf_nr > 0u && knopf_nr <= PRO_SEITE &&
          ui->sprache_seite * PRO_SEITE + knopf_nr <= SPRACHEN_WAEHLBAR &&
          e1_texte_sprache_verfuegbar(
              (e1_sprache_t)(ui->sprache_seite * PRO_SEITE + knopf_nr - 1u))) {
        ui->sprache = (e1_sprache_t)(ui->sprache_seite * PRO_SEITE + knopf_nr - 1u);
        ui->ziel_neu_aufbauen = true;
        spaeter(ui);
      }
      break;
    case E1_DIALOG_HINWEIS:
    case E1_DIALOG_FERTIG:
    case E1_DIALOG_KEINER:
    default:
      break;
  }
  dialog_schliessen(ui);
  anzeige_auffrischen(ui);
}

static void bei_sprache_seite(lv_event_t *e) {
  e1_ui_t *ui = lv_event_get_user_data(e);
  if (index_von(e)) {
    if (ui->sprache_seite + 1u < E1_UI_SPRACHEN_SEITEN) ++ui->sprache_seite;
  } else if (ui->sprache_seite) {
    --ui->sprache_seite;
  }
  ui->ziel_dialog = true;
  spaeter(ui);
}

/* Auswahldialog Box 1 / Box 2 / Beide: ✕ rechts oben in der 360 px breiten
 * Karte, Auswahlknöpfe mindestens so hoch */
#define DIALOG_X_X (360 - 12 - 56)
#define DIALOG_WAHL_H 96

static void dialog_zeichnen(e1_ui_t *ui) {
  lv_obj_clean(ui->dialog_ebene);
  if (ui->dialog == E1_DIALOG_KEINER) {
    lv_obj_set_hidden(ui->dialog_ebene, true);
    return;
  }
  lv_obj_set_hidden(ui->dialog_ebene, false);

  lv_obj_t *karte = flaeche(ui->dialog_ebene, 60, 50, 360, 220, F_FLAECHE, true);
  const char *symbol = LV_SYMBOL_WARNING;
  uint32_t farbe = F_GELB;
  if (ui->dialog == E1_DIALOG_FEHLER) {
    farbe = F_ROT;
  } else if (ui->dialog == E1_DIALOG_FERTIG) {
    symbol = E1_SYMBOL_OK_KREIS;
    farbe = F_GRUEN;
  } else if (ui->dialog == E1_DIALOG_STOPP) {
    symbol = LV_SYMBOL_STOP;
    farbe = F_TEXT;
  } else if (ui->dialog == E1_DIALOG_START) {
    symbol = LV_SYMBOL_PLAY;
    farbe = F_TEXT;
  } else if (ui->dialog == E1_DIALOG_PAUSE) {
    symbol = LV_SYMBOL_PAUSE;
    farbe = F_TEXT;
  } else if (ui->dialog == E1_DIALOG_UPDATE) {
    symbol = LV_SYMBOL_REFRESH;
    farbe = F_TEXT;
  } else if (ui->dialog == E1_DIALOG_SPRACHE) {
    symbol = LV_SYMBOL_SETTINGS;
    farbe = F_TEXT;
  }
  lv_obj_t *s = text(karte, &e1_schrift_28, farbe, symbol);
  lv_obj_set_pos(s, 20, 18);
  lv_obj_t *t = text(karte, &e1_schrift_20, F_TEXT, ui->dialog_titel);
  lv_label_set_long_mode(t, LV_LABEL_LONG_MODE_WRAP);
  /* Auswahldialog: rechts oben ✕ (Abbrechen), Titel entsprechend schmaler */
  lv_obj_set_width(t, auswahl_dialog(ui->dialog) ? DIALOG_X_X - 64 - 8 : 276);
  lv_obj_set_pos(t, 64, 22);
  lv_obj_update_layout(t);
  int32_t y_text = 22 + lv_obj_get_height(t) + 14;
  if (y_text < 70) y_text = 70;
  lv_obj_t *i = text(karte, &e1_schrift_14, F_GEDAEMPFT, ui->dialog_text);
  lv_label_set_long_mode(i, LV_LABEL_LONG_MODE_WRAP);
  lv_obj_set_width(i, 320);
  lv_obj_set_pos(i, 20, y_text);

  if (ui->dialog == E1_DIALOG_SPRACHE) {
    /* Zwei Spalten, Zeilenhöhe 44; Karte so hoch wie nötig, mittig */
    const unsigned zeilen = (PRO_SEITE + 1u) / 2u;
    for (unsigned slot = 0; slot < PRO_SEITE; ++slot) {
      const unsigned n = ui->sprache_seite * PRO_SEITE + slot;
      ui->dialog_knopf[slot + 1u] = NULL;
      if (n >= SPRACHEN_WAEHLBAR) continue;
      ui->dialog_knopf[slot + 1u] = knopf(karte, 20 + (int32_t)(slot % 2u) * 165,
          62 + (int32_t)(slot / 2u) * 44, 155, 38,
          n == (unsigned)ui->sprache ? F_PRIMAER : F_KNOPF,
          &e1_schrift_20, sprachname[n], bei_dialog_knopf, ui, slot + 1u);
      aktiviert(ui->dialog_knopf[slot + 1u], e1_texte_sprache_verfuegbar((e1_sprache_t)n));
    }
    int32_t y = 62 + (int32_t)zeilen * 44 + 8;
    if (!e1_texte_sprache_verfuegbar(E1_SPRACHE_FR)) {
      lv_obj_t *meldung = text(karte, &e1_schrift_14, F_GELB,
          ui->sprache == E1_SPRACHE_EN ? "Language pack missing" : "Sprachpaket fehlt");
      lv_obj_set_pos(meldung, 20, y - 4);
      y += 22;
    }
    ui->sprache_zurueck = knopf(karte, 20, y, 52, 44, F_KNOPF, &e1_schrift_20,
        LV_SYMBOL_LEFT, bei_sprache_seite, ui, 0);
    aktiviert(ui->sprache_zurueck, ui->sprache_seite > 0u);
    ui->sprache_vor = knopf(karte, 78, y, 52, 44, F_KNOPF, &e1_schrift_20,
        LV_SYMBOL_RIGHT, bei_sprache_seite, ui, 1);
    aktiviert(ui->sprache_vor, ui->sprache_seite + 1u < E1_UI_SPRACHEN_SEITEN);
    ui->dialog_knopf[0] = knopf(karte, 190, y, 150, 44, F_KNOPF,
        &e1_schrift_20, tx(ui, T_ABBRECHEN), bei_dialog_knopf, ui, 0);
    const int32_t hoehe = y + 44 + 18;
    lv_obj_set_height(karte, hoehe);
    lv_obj_set_y(karte, (320 - hoehe) / 2);
  } else if (auswahl_dialog(ui->dialog)) {
    /* Welche Box? Nur Boxen wählbar, für die die Aktion möglich ist.
     * Abbrechen = ✕ rechts oben; die drei Knöpfe füllen den Rest der Karte
     * (mindestens DIALOG_WAHL_H hoch, die Karte wächst bei Bedarf mit). */
    ui->dialog_knopf[0] = knopf(karte, DIALOG_X_X, 12, 56, 44, F_KNOPF, &e1_schrift_20,
                                LV_SYMBOL_CLOSE, bei_dialog_knopf, ui, 0);
    int32_t y = y_text - 6;
    if (ui->dialog_text[0]) {
      lv_obj_update_layout(i);
      y = y_text + lv_obj_get_height(i) + 12;
    }
    if (y < 76) y = 76;
    int32_t h = 220 - 20 - y;
    if (h < DIALOG_WAHL_H) {
      h = DIALOG_WAHL_H;
      const int32_t hoehe = y + h + 20;
      lv_obj_set_height(karte, hoehe);
      lv_obj_set_y(karte, (HOEHE - hoehe) / 2);
    }
    const uint32_t f = ui->dialog == E1_DIALOG_STOPP ? F_ROT : F_PRIMAER;
    char b[24];
    for (unsigned k = 0; k < E1_UI_KAMMERN; ++k) {
      lv_snprintf(b, sizeof b, "%s %u", tx(ui, T_BOX), k + 1u);
      ui->dialog_knopf[k + 1u] = knopf(karte, 20 + (int32_t)k * 110, y, 100, h, f,
                                       &e1_schrift_20, b, bei_dialog_knopf, ui, k + 1u);
      aktiviert(ui->dialog_knopf[k + 1u], moeglich(ui, ui->dialog, k));
    }
    ui->dialog_knopf[3] = knopf(karte, 240, y, 100, h, f, &e1_schrift_20, tx(ui, T_BEIDE),
                                bei_dialog_knopf, ui, 3);
    aktiviert(ui->dialog_knopf[3],
              moeglich(ui, ui->dialog, 0) && moeglich(ui, ui->dialog, 1));
  } else if (ui->dialog == E1_DIALOG_UPDATE) {
    ui->dialog_knopf[0] = knopf(karte, 20, 152, 150, 48, F_KNOPF, &e1_schrift_20,
                                tx(ui, T_ABBRECHEN), bei_dialog_knopf, ui, 0);
    ui->dialog_knopf[1] = knopf(karte, 190, 152, 150, 48, F_PRIMAER, &e1_schrift_20,
                                tx(ui, T_NEUSTART), bei_dialog_knopf, ui, 1);
  } else {
    const char *k = ui->dialog == E1_DIALOG_FEHLER ? tx(ui, T_QUITTIEREN) : tx(ui, T_OK);
    ui->dialog_knopf[0] = knopf(karte, 105, 152, 150, 48, F_PRIMAER, &e1_schrift_20, k,
                                bei_dialog_knopf, ui, 0);
    ui->dialog_knopf[1] = NULL;
  }
}

static void hinweis(e1_ui_t *ui, const char *titel, const char *inhalt) {
  dialog_oeffnen(ui, E1_DIALOG_HINWEIS, 0, titel, inhalt);
}

static void start_fehler(e1_ui_t *ui, unsigned box, e1_ergebnis_t erg) {
  char t[160];
  if (erg == E1_ERG_PARAMETER) {
    lv_snprintf(t, sizeof t, "%s", grund_text(ui, erg));
  } else {
    lv_snprintf(t, sizeof t, "%s %u %s", tx(ui, T_BOX), box + 1u, grund_text(ui, erg));
  }
  hinweis(ui, tx(ui, T_START_NICHT_MOEGLICH), t);
}

/* ---- Navigation ----------------------------------------------------------- */

/* Zahnrad (Startseite) bzw. Home (System) unten rechts */
static void bei_navigation(lv_event_t *e) {
  e1_ui_t *ui = lv_event_get_user_data(e);
  if (index_von(e) == E1_SEITE_SYSTEM) ui->system_seite = 0;
  seite_anfordern(ui, (e1_seite_t)index_von(e));
}

/* ---- Seite Start ------------------------------------------------------------ */

static void einstellen_oeffnen(e1_ui_t *ui, unsigned box);

/* Langer Druck: true und für das folgende CLICKED (LVGL sendet es auch nach
 * einem langen Druck beim Loslassen) merken; CLICKED danach: false. */
static bool lang_gedrueckt(e1_ui_t *ui, lv_event_t *e) {
  const lv_event_code_t c = lv_event_get_code(e);
  if (c == LV_EVENT_PRESSED) {
    ui->lang_gedrueckt = false;
    return false;
  }
  if (c == LV_EVENT_LONG_PRESSED) {
    ui->lang_gedrueckt = true;
    return true;
  }
  if (ui->lang_gedrueckt) {
    ui->lang_gedrueckt = false;
    return true;
  }
  return false;
}

static void auswahl_zeigen(e1_ui_t *ui) {
  for (unsigned i = 0; i < E1_UI_KAMMERN; ++i) {
    if (!ui->tab[i]) continue;
    const bool gewaehlt = ui->auswahl == i + 1u;
    lv_obj_set_style_border_width(ui->tab[i], gewaehlt ? 3 : 1, 0);
    lv_obj_set_style_border_color(ui->tab[i], lv_color_hex(gewaehlt ? F_PRIMAER : F_LINIE), 0);
  }
}

static void lang_registrieren(lv_obj_t *o, lv_event_cb_t cb, e1_ui_t *ui) {
  lv_obj_add_event_cb(o, cb, LV_EVENT_PRESSED, ui);
  lv_obj_add_event_cb(o, cb, LV_EVENT_LONG_PRESSED, ui);
  lv_obj_add_event_cb(o, cb, LV_EVENT_CLICKED, ui);
}

/* Box-Karte: kurz = Box auswählen (erneut kurz auf dieselbe Box hebt die
 * Auswahl auf), lang = Einstellen-Overlay */
static void bei_box_karte(lv_event_t *e) {
  e1_ui_t *ui = lv_event_get_user_data(e);
  const unsigned box = index_von(e);
  if (lv_event_get_code(e) == LV_EVENT_PRESSED) {
    (void)lang_gedrueckt(ui, e);
  } else if (lv_event_get_code(e) == LV_EVENT_LONG_PRESSED) {
    (void)lang_gedrueckt(ui, e);
    einstellen_oeffnen(ui, box);
  } else if (!lang_gedrueckt(ui, e)) {
    ui->auswahl = ui->auswahl == box + 1u ? 0u : box + 1u;
    auswahl_zeigen(ui);
  }
}

/* Stift auf der Karte bzw. „Box N“ auf Systemseite 1: Einstellen-Overlay
 * dieser Box über der Startseite öffnen */
static void bei_bearbeiten(lv_event_t *e) {
  e1_ui_t *ui = lv_event_get_user_data(e);
  seite_anfordern(ui, E1_SEITE_START);
  einstellen_oeffnen(ui, index_von(e));
}

/* Start, Pause, Stopp unten: kurz für die ausgewählte Box, wenn dort
 * möglich, sonst (und lang gedrückt) Auswahl Box 1 / Box 2 / Beide */
static void bei_aktion(lv_event_t *e) {
  e1_ui_t *ui = lv_event_get_user_data(e);
  static const e1_dialog_t aktion[3] = {E1_DIALOG_START, E1_DIALOG_PAUSE, E1_DIALOG_STOPP};
  static const e1_text_t frage[3] = {T_START_FRAGE, T_PAUSE_FRAGE, T_STOPP_FRAGE};
  const unsigned i = index_von(e);
  if (i >= 3u) return;
  const lv_event_code_t c = lv_event_get_code(e);
  const bool lang = lang_gedrueckt(ui, e);
  if (c == LV_EVENT_PRESSED || (lang && c != LV_EVENT_LONG_PRESSED)) return;
  if (!lang && ui->auswahl >= 1u && ui->auswahl <= E1_UI_KAMMERN &&
      moeglich(ui, aktion[i], ui->auswahl - 1u)) {
    aktion_boxen(ui, aktion[i], 1u << (ui->auswahl - 1u), false);
    return;
  }
  dialog_oeffnen(ui, aktion[i], 0, tx(ui, frage[i]), "");
}

/* Zwei Karten über die ganze Breite, darunter vier gleich breite Knöpfe:
 * Start, Pause, Stopp, System (auf der Seite System an derselben Stelle
 * Home) */
#define KARTE_B 226
#define KARTE_H 240
#define UNTEN_Y 256
#define UNTEN_B 107
#define UNTEN_X(i) ((int32_t)(i) * (UNTEN_B + 12))

/* Platz für den Status neben dem Namen: Kartenbreite ohne Ränder (je 12),
 * Abstand 10 und Rahmen (bis 3 bei Auswahl) */
#define KOPF_FREI (KARTE_B - 12 - 10 - 12 - 4)

static const lv_font_t *kopf_schrift(const e1_ui_t *ui, const char *name) {
  static const e1_text_t zustaende[] = {T_BEREIT, T_TROCKNET, T_PAUSIERT,
                                        T_FERTIG, T_FEHLER,   T_KEINE_BOX};
  lv_point_t g;
  lv_text_get_size(&g, name, &e1_schrift_20, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
  const int32_t frei = KOPF_FREI - g.x;
  for (unsigned z = 0; z < sizeof zustaende / sizeof zustaende[0]; ++z) {
    lv_text_get_size(&g, tx(ui, zustaende[z]), &e1_schrift_20, 0, 0, LV_COORD_MAX,
                     LV_TEXT_FLAG_NONE);
    if (g.x > frei) return &e1_schrift_14;
  }
  return &e1_schrift_20;
}

static void seite_start_bauen(e1_ui_t *ui, lv_obj_t *s) {
  for (unsigned i = 0; i < E1_UI_KAMMERN; ++i) {
    lv_obj_t *k = flaeche(s, (int32_t)i * (KARTE_B + 12), 8, KARTE_B, KARTE_H, F_FLAECHE, true);
    lv_obj_set_clickable(k, true);
    lv_obj_set_user_data(k, (void *)(uintptr_t)i);
    lang_registrieren(k, bei_box_karte, ui);
    lv_obj_set_style_border_width(k, 1, 0);
    lv_obj_set_style_border_color(k, lv_color_hex(F_LINIE), 0);
    lv_obj_set_style_border_color(k, lv_color_hex(F_TEXT), LV_STATE_PRESSED);
    char name[16];
    lv_snprintf(name, sizeof name, "%s %u", tx(ui, T_BOX), i + 1u);
    /* Name und Status gleich groß: 20 px, wenn jeder Status der Sprache
     * daneben passt, sonst beide 14 px (test_status_passt) */
    const lv_font_t *kopf = kopf_schrift(ui, name);
    lv_obj_t *n = text(k, kopf, F_TEXT, name);
    lv_obj_set_pos(n, 12, kopf == &e1_schrift_20 ? 8 : 12);
    lv_obj_update_layout(n);
    ui->tab_status[i] = text(k, kopf, F_GEDAEMPFT, "");
    lv_obj_set_width(ui->tab_status[i], KOPF_FREI - lv_obj_get_width(n));
    lv_label_set_long_mode(ui->tab_status[i], LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_style_text_align(ui->tab_status[i], LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_align(ui->tab_status[i], LV_ALIGN_TOP_RIGHT, -12, kopf == &e1_schrift_20 ? 8 : 12);

    /* Temperatur und Feuchte gleich groß (Nutzerwunsch 2026-12-06) */
    ui->ist[i] = text(k, &e1_schrift_48, F_TEXT, "");
    lv_obj_align(ui->ist[i], LV_ALIGN_TOP_MID, 0, 30);
    ui->soll[i] = text(k, &e1_schrift_20, F_GEDAEMPFT, "");
    lv_obj_align(ui->soll[i], LV_ALIGN_TOP_MID, 0, 84);

    /* Tropfen + Wert als Zeile, mittig; wächst mit dem Text mit */
    lv_obj_t *zeile = flaeche(k, 0, 0, LV_SIZE_CONTENT, LV_SIZE_CONTENT, F_DURCHSICHTIG, false);
    lv_obj_set_clickable(zeile, false); /* Tipp geht an die Karte */
    lv_obj_set_flex_flow(zeile, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(zeile, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(zeile, 10, 0);
    lv_obj_align(zeile, LV_ALIGN_TOP_MID, 0, 108);
    text(zeile, &e1_schrift_28, F_BLAU, E1_SYMBOL_TROPFEN);
    ui->feuchte[i] = text(zeile, &e1_schrift_48, F_TEXT, "");

    lv_obj_t *linie = flaeche(k, 12, 170, KARTE_B - 26, 1, F_LINIE, false);
    lv_obj_set_style_radius(linie, 0, 0);

    lv_obj_t *c = text(k, &e1_schrift_14, F_GEDAEMPFT, tx(ui, T_RESTZEIT));
    lv_obj_set_pos(c, 14, 176);
    ui->restzeit[i] = text(k, &e1_schrift_28, F_TEXT, "");
    lv_obj_set_pos(ui->restzeit[i], 14, 194);
    /* Stift rechts neben der Restzeit: sichtbarer Weg ins Einstellen-Overlay
     * (der lange Druck auf die Karte bleibt als Abkürzung) */
    ui->bearbeiten[i] = knopf(k, KARTE_B - 12 - 56, 176, 56, 48, F_KNOPF, &e1_schrift_28,
                              LV_SYMBOL_EDIT, bei_bearbeiten, ui, i);
    ui->tab[i] = k;
  }

  static const char *const symbole[3] = {LV_SYMBOL_PLAY, LV_SYMBOL_PAUSE, LV_SYMBOL_STOP};
  lv_obj_t *knoepfe[3];
  for (unsigned i = 0; i < 3u; ++i) {
    knoepfe[i] = knopf(s, UNTEN_X(i), UNTEN_Y, UNTEN_B, 56, F_KNOPF, &e1_schrift_28, symbole[i],
                       NULL, ui, i);
    lang_registrieren(knoepfe[i], bei_aktion, ui);
  }
  auswahl_zeigen(ui);
  ui->knopf_start = knoepfe[0];
  ui->knopf_pause = knoepfe[1];
  ui->knopf_stopp = knoepfe[2];
  ui->knopf_system = knopf(s, UNTEN_X(3), UNTEN_Y, UNTEN_B, 56, F_KNOPF, &e1_schrift_28,
                           LV_SYMBOL_SETTINGS, bei_navigation, ui, E1_SEITE_SYSTEM);
}

static void start_auffrischen(e1_ui_t *ui) {
  char t[32];
  bool start = false, pause = false, stopp = false;
  for (unsigned i = 0; i < E1_UI_KAMMERN; ++i) {
    const e1_kammer_t *k = ui->kammer[i];
    const e1_kammer_zustand_t z = k->zustand;
    const bool ohne_box = !k->box_vorhanden && (z == E1_KAMMER_BEREIT || z == E1_KAMMER_FERTIG);
    lv_label_set_text(ui->tab_status[i], ohne_box ? tx(ui, T_KEINE_BOX) : zustand_text(ui, z));
    lv_obj_set_style_text_color(ui->tab_status[i],
                                lv_color_hex(ohne_box ? F_GEDAEMPFT : zustand_farbe(z)), 0);

    const e1_ui_messung_t *m = &ui->messung[i];
    if (m->gueltig) {
      temp_zehntel(ui, t, sizeof t, m->temperatur_c100);
      lv_label_set_text(ui->ist[i], t);
      lv_label_set_text_fmt(ui->feuchte[i], "%d %%", (int)(m->feuchte_p100 / 100));
    } else {
      lv_label_set_text(ui->ist[i], tx(ui, T_KEINE_MESSUNG));
      lv_label_set_text(ui->feuchte[i], tx(ui, T_KEINE_MESSUNG));
    }

    const bool laeuft = z == E1_KAMMER_TROCKNEN || z == E1_KAMMER_PAUSE;
    char w[24];
    temp_ganz(ui, w, sizeof w, laeuft ? k->soll_c100 : ui->vorgabe[i].soll_c100);
    lv_label_set_text_fmt(ui->soll[i], "%s %s", tx(ui, T_SOLL), w);

    uint32_t rest_ms = ui->vorgabe[i].dauer_min * 60000u;
    if (laeuft) rest_ms = k->rest_ms;
    if (z == E1_KAMMER_FERTIG) rest_ms = 0;
    const uint32_t sek = (rest_ms + 999u) / 1000u;
    lv_label_set_text_fmt(ui->restzeit[i], "%02u:%02u:%02u", (unsigned)(sek / 3600u),
                          (unsigned)(sek / 60u % 60u), (unsigned)(sek % 60u));

    start = start || moeglich(ui, E1_DIALOG_START, i);
    pause = pause || moeglich(ui, E1_DIALOG_PAUSE, i);
    stopp = stopp || moeglich(ui, E1_DIALOG_STOPP, i);
  }
  aktiviert(ui->knopf_start, start);
  aktiviert(ui->knopf_pause, pause);
  aktiviert(ui->knopf_stopp, stopp);
}

/* ---- Seite Einstellen ------------------------------------------------------- */
/* Große −/+-Knöpfe statt Drehrollen: auf dem resistiven Touch ist Antippen
 * zuverlässig, Wischen nicht. Gedrückt halten wiederholt den Schritt. */

enum { WERT_TEMP = 0, WERT_DAUER, WERTE };

/* Dauer im Raster des Zeitschritts (10 oder 30 min), mindestens ein Schritt,
 * höchstens 99:59 abgerundet aufs Raster (99:50 bzw. 99:30) */
static uint32_t dauer_max(const e1_ui_t *ui) {
  return E1_DAUER_MAX_MIN / ui->zeit_schritt_min * ui->zeit_schritt_min;
}

/* Voreinstellung, deren Werte der Entwurf genau hat; VOR_ANZAHL = eigene
 * Werte. Abgeleitet statt gespeichert: Ändern der Werte zeigt „Eigene“,
 * Zurückstellen wieder den Namen. */
static unsigned entwurf_vorlage(const e1_ui_t *ui) {
  for (unsigned i = 0; i < VOR_ANZAHL; ++i) {
    if (voreinstellungen[i].soll_c100 == ui->entwurf.soll_c100 &&
        voreinstellungen[i].dauer_min == ui->entwurf.dauer_min) {
      return i;
    }
  }
  return VOR_ANZAHL;
}

static void entwurf_anzeigen(e1_ui_t *ui) {
  if (ui->wert[WERT_TEMP] == NULL) return;
  const int32_t soll = ui->entwurf.soll_c100;
  const uint32_t dauer = ui->entwurf.dauer_min;
  const unsigned v = entwurf_vorlage(ui);
  if (ui->vorlage_name) {
    lv_label_set_text(ui->vorlage_name,
                      v < VOR_ANZAHL ? voreinstellungen[v].name : tx(ui, T_EIGENE_WERTE));
    lv_obj_set_style_text_color(ui->vorlage_name,
                                lv_color_hex(v < VOR_ANZAHL ? F_TEXT : F_GEDAEMPFT), 0);
  }
  char t[24];
  temp_ganz(ui, t, sizeof t, soll);
  lv_label_set_text(ui->wert[WERT_TEMP], t);
  lv_label_set_text_fmt(ui->wert[WERT_DAUER], "%u:%02u", (unsigned)(dauer / 60u),
                        (unsigned)(dauer % 60u));
  aktiviert(ui->minus[WERT_TEMP], soll > E1_SOLL_MIN_C100);
  aktiviert(ui->plus[WERT_TEMP], soll < E1_SOLL_MAX_C100);
  aktiviert(ui->minus[WERT_DAUER], dauer > ui->zeit_schritt_min);
  aktiviert(ui->plus[WERT_DAUER], dauer < dauer_max(ui));
}

static void schritt(e1_ui_t *ui, unsigned wert, bool hoch) {
  if (wert == WERT_TEMP && ui->fahrenheit) {
    /* In °F im Raster von 5 oder 10 °F (103 → 110 bzw. 100), Grenzen
     * 95–176 °F; zurück in 1/100 °C gerundet */
    const int32_t d = (int32_t)e1_ui_temp_schritt_grad(ui);
    const int32_t min = (in_einheit(ui, E1_SOLL_MIN_C100) + 50) / 100;
    const int32_t max = (in_einheit(ui, E1_SOLL_MAX_C100) + 50) / 100;
    int32_t f = (in_einheit(ui, ui->entwurf.soll_c100) + 50) / 100;
    if (hoch && f < max) f = (f / d + 1) * d;
    if (!hoch && f > min) f = ((f + d - 1) / d - 1) * d;
    if (f > max) f = max;
    if (f < min) f = min;
    ui->entwurf.soll_c100 = e1_ui_fahrenheit_zu_c100(f);
  } else if (wert == WERT_TEMP) {
    /* Auf das Raster des Schritts (1 oder 5 °C): 47 → 50 bzw. 45 */
    const int32_t d = (int32_t)ui->temp_schritt_c * 100;
    int32_t soll = ui->entwurf.soll_c100;
    if (hoch && soll < E1_SOLL_MAX_C100) soll = (soll / d + 1) * d;
    if (!hoch && soll > E1_SOLL_MIN_C100) soll = ((soll + d - 1) / d - 1) * d;
    if (soll > E1_SOLL_MAX_C100) soll = E1_SOLL_MAX_C100;
    if (soll < E1_SOLL_MIN_C100) soll = E1_SOLL_MIN_C100;
    ui->entwurf.soll_c100 = soll;
  } else {
    /* Dauer als h:mm im Raster des Zeitschritts mit Übertrag:
     * 6:00 → 6:30 → 7:00 (30 min), 6:05 → 6:10 bzw. 6:00 (10 min) */
    const uint32_t d = ui->zeit_schritt_min;
    uint32_t dauer = ui->entwurf.dauer_min;
    if (hoch && dauer < dauer_max(ui)) dauer = (dauer / d + 1u) * d;
    if (!hoch && dauer > d) dauer = ((dauer + d - 1u) / d - 1u) * d;
    if (dauer > dauer_max(ui)) dauer = dauer_max(ui);
    ui->entwurf.dauer_min = dauer;
  }
  entwurf_anzeigen(ui);
}

/* ‹ › wählt die vorige/nächste Voreinstellung (im Kreis); von eigenen
 * Werten aus › die erste, ‹ die letzte */
static void bei_vorlage(lv_event_t *e) {
  e1_ui_t *ui = lv_event_get_user_data(e);
  const bool weiter = index_von(e) == 1u;
  unsigned v = entwurf_vorlage(ui);
  if (v == VOR_ANZAHL) {
    v = weiter ? 0u : (unsigned)VOR_ANZAHL - 1u;
  } else {
    v = weiter ? (v + 1u) % VOR_ANZAHL : (v + VOR_ANZAHL - 1u) % VOR_ANZAHL;
  }
  ui->entwurf.soll_c100 = voreinstellungen[v].soll_c100;
  ui->entwurf.dauer_min = voreinstellungen[v].dauer_min;
  entwurf_anzeigen(ui);
}

static void bei_schritt(lv_event_t *e) {
  const unsigned i = index_von(e); /* Wert * 2 + (plus ? 1 : 0) */
  schritt(lv_event_get_user_data(e), i / 2u, (i % 2u) == 1u);
}

/* Overlay aus dem eigenen Knopf heraus schließen: sofort ausblenden, die
 * Objekte erst nach dem Ereignis löschen. */
static void einstellen_schliessen(e1_ui_t *ui) {
  ui->einstellen_offen = false;
  ui->tastenfeld = 0;
  lv_obj_set_hidden(ui->einstellen_ebene, true);
  for (unsigned w = 0; w < WERTE; ++w) ui->wert[w] = ui->minus[w] = ui->plus[w] = NULL;
  ui->knopf_uebernehmen = ui->vorlage_name = NULL;
  ui->vorlage_knopf[0] = ui->vorlage_knopf[1] = NULL;
  ui->ziel_einstellen = true;
  spaeter(ui);
}

static void bei_einstellen_zu(lv_event_t *e) { einstellen_schliessen(lv_event_get_user_data(e)); }

/* Übernehmen: Werte als Vorgabe dieser Box setzen (ohne Start), schließen;
 * ein laufender oder pausierter Lauf übernimmt sie sofort */
static void bei_uebernehmen(lv_event_t *e) {
  e1_ui_t *ui = lv_event_get_user_data(e);
  const e1_ui_vorgabe_t *v = &ui->entwurf;
  if (v->soll_c100 < E1_SOLL_MIN_C100 || v->soll_c100 > E1_SOLL_MAX_C100 || v->dauer_min == 0u ||
      v->dauer_min > E1_DAUER_MAX_MIN) {
    hinweis(ui, tx(ui, T_UEBERNEHMEN_NICHT), tx(ui, T_GRUND_PARAMETER));
    return;
  }
  ui->vorgabe[ui->box] = *v;
  e1_kammer_t *k = ui->kammer[ui->box];
  if (k->zustand == E1_KAMMER_TROCKNEN || k->zustand == E1_KAMMER_PAUSE) {
    /* Laufender Lauf: Werte gelten sofort, die Dauer als neue Restzeit. */
    (void)e1_kammer_aendern(k, v->soll_c100, v->dauer_min); /* oben geprüft */
    befehl_fertig(ui, ui->box);
  } else if (k->zustand == E1_KAMMER_FERTIG) {
    /* Abgelaufener Lauf: neue Werte schließen ihn ab (Bereit), sonst zeigt
     * die Karte weiter „Fertig“ mit 00:00:00 statt der neuen Dauer. */
    e1_kammer_stoppen(k);
    befehl_fertig(ui, ui->box);
  }
  einstellen_schliessen(ui);
  anzeige_auffrischen(ui);
}

static lv_obj_t *schrittknopf(e1_ui_t *ui, lv_obj_t *s, int32_t x, int32_t y, unsigned wert,
                              bool plus) {
  lv_obj_t *k = knopf(s, x, y, 72, 56, F_KNOPF, &e1_schrift_28,
                      plus ? LV_SYMBOL_PLUS : LV_SYMBOL_MINUS, NULL, ui,
                      wert * 2u + (plus ? 1u : 0u));
  lv_obj_add_event_cb(k, bei_schritt, LV_EVENT_SHORT_CLICKED, ui);
  lv_obj_add_event_cb(k, bei_schritt, LV_EVENT_LONG_PRESSED_REPEAT, ui);
  return k;
}

/* ---- Tastenfeld im Einstellen-Overlay ------------------------------------------ */
/* Antippen eines Werts öffnet in derselben Tafel ein Tastenfeld. Der alte Wert
 * steht grau hinterlegt und wird von der ersten Ziffer ersetzt; ✓ setzt den
 * Wert nur in den Entwurf (gespeichert wird erst mit „Übernehmen“). Eingabe
 * ohne Schrittraster, Temperatur in der Anzeige-Einheit. */

static const e1_text_t wert_namen[WERTE] = {T_TEMPERATUR, T_DAUER};

/* Temperatur bis drei Stellen; Dauer bis vier Ziffern, gelesen als h:mm
 * (die letzten beiden sind die Minuten) */
static unsigned tf_stellen(unsigned w) { return w == WERT_TEMP ? 3u : 4u; }

/* Erlaubte Temperatur in der Anzeige-Einheit */
static void tf_grenzen(const e1_ui_t *ui, int32_t *min, int32_t *max) {
  *min = (in_einheit(ui, E1_SOLL_MIN_C100) + 50) / 100;
  *max = (in_einheit(ui, E1_SOLL_MAX_C100) + 50) / 100;
}

static int32_t tf_zahl(const e1_ui_t *ui) {
  int32_t z = 0;
  for (const char *p = ui->tf_eingabe; *p; ++p) z = z * 10 + (*p - '0');
  return z;
}

/* Eingegebener Wert (Grad in der Anzeige-Einheit bzw. Dauer in min); false,
 * wenn leer oder außerhalb des Bereichs. */
static bool tf_wert(const e1_ui_t *ui, int32_t *v) {
  if (ui->tastenfeld == 0u || ui->tf_eingabe[0] == 0) return false;
  const int32_t z = tf_zahl(ui);
  if (ui->tastenfeld - 1u == WERT_TEMP) {
    int32_t min, max;
    tf_grenzen(ui, &min, &max);
    *v = z;
    return z >= min && z <= max;
  }
  *v = z / 100 * 60 + z % 100;
  return z % 100 <= 59 && *v >= 1 && *v <= (int32_t)E1_DAUER_MAX_MIN;
}

static void tf_anzeigen(e1_ui_t *ui) {
  if (!ui->tf_anzeige) return;
  if (ui->tastenfeld - 1u == WERT_DAUER && ui->tf_eingabe[0]) {
    const int32_t z = tf_zahl(ui);
    lv_label_set_text_fmt(ui->tf_anzeige, "%d:%02d", (int)(z / 100), (int)(z % 100));
  } else {
    lv_label_set_text(ui->tf_anzeige, ui->tf_eingabe);
  }
  lv_obj_set_style_bg_opa(ui->tf_anzeige, ui->tf_alt ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
  /* außerhalb des Bereichs (auch Minuten über 59) rot, ✓ gesperrt */
  int32_t v;
  const bool gueltig = tf_wert(ui, &v);
  lv_obj_set_style_text_color(ui->tf_anzeige,
                              lv_color_hex(gueltig || !ui->tf_eingabe[0] ? F_TEXT : F_ROT), 0);
  aktiviert(ui->tf_ok, gueltig);
  aktiviert(ui->tf_loeschen, ui->tf_eingabe[0] != 0);
}

/* Tastenfeld öffnen bzw. schließen: Neuaufbau erst nach dem Ereignis */
static void tf_umschalten(e1_ui_t *ui, unsigned tastenfeld) {
  ui->tastenfeld = tastenfeld;
  ui->ziel_einstellen = true;
  spaeter(ui);
}

static void bei_wert_antippen(lv_event_t *e) {
  e1_ui_t *ui = lv_event_get_user_data(e);
  const unsigned w = index_von(e);
  if (w >= WERTE) return;
  if (w == WERT_TEMP) {
    const int32_t v = in_einheit(ui, ui->entwurf.soll_c100);
    lv_snprintf(ui->tf_eingabe, sizeof ui->tf_eingabe, "%d", (int)((v + 50) / 100));
  } else { /* 6:00 als Ziffern „600“ */
    const uint32_t d = ui->entwurf.dauer_min;
    lv_snprintf(ui->tf_eingabe, sizeof ui->tf_eingabe, "%u", (unsigned)(d / 60u * 100u + d % 60u));
  }
  ui->tf_alt = true;
  tf_umschalten(ui, w + 1u);
}

static void bei_tf_ziffer(lv_event_t *e) {
  e1_ui_t *ui = lv_event_get_user_data(e);
  if (ui->tastenfeld == 0u) return;
  size_t n = strlen(ui->tf_eingabe);
  /* alten Wert ersetzen; keine führende Null */
  if (ui->tf_alt || (n == 1u && ui->tf_eingabe[0] == '0')) n = 0;
  ui->tf_alt = false;
  if (n < tf_stellen(ui->tastenfeld - 1u)) {
    ui->tf_eingabe[n] = (char)('0' + index_von(e));
    ui->tf_eingabe[n + 1u] = 0;
  }
  tf_anzeigen(ui);
}

static void bei_tf_loeschen(lv_event_t *e) {
  e1_ui_t *ui = lv_event_get_user_data(e);
  const size_t n = strlen(ui->tf_eingabe);
  if (ui->tf_alt) {
    ui->tf_eingabe[0] = 0;
  } else if (n > 0u) {
    ui->tf_eingabe[n - 1u] = 0;
  }
  ui->tf_alt = false;
  tf_anzeigen(ui);
}

static void bei_tf_ok(lv_event_t *e) {
  e1_ui_t *ui = lv_event_get_user_data(e);
  int32_t v;
  if (!tf_wert(ui, &v)) return;
  if (ui->tastenfeld - 1u == WERT_TEMP) {
    /* °F gerundet auf 1/100 °C zurück; im Bereich bleibt es 35–80 °C */
    ui->entwurf.soll_c100 = ui->fahrenheit ? e1_ui_fahrenheit_zu_c100(v) : v * 100;
  } else {
    ui->entwurf.dauer_min = (uint32_t)v;
  }
  tf_umschalten(ui, 0);
}

static void bei_tf_abbrechen(lv_event_t *e) { tf_umschalten(lv_event_get_user_data(e), 0); }

/* Titel mit ✕, Anzeigefeld (Wert, Einheit, Bereich), Ziffern 1–9 und 0,
 * rechts ⌫ und ein hohes ✓ */
static void tastenfeld_bauen(e1_ui_t *ui, lv_obj_t *s) {
  const unsigned w = ui->tastenfeld - 1u;
  lv_obj_t *titel = text(s, &e1_schrift_20, F_TEXT, tx(ui, wert_namen[w]));
  lv_obj_set_pos(titel, 8, 14);
  ui->tf_abbrechen = knopf(s, INHALT_BREITE - 56, 2, 56, 44, F_KNOPF, &e1_schrift_20,
                           LV_SYMBOL_CLOSE, bei_tf_abbrechen, ui, 0);

  lv_obj_t *feld = flaeche(s, 0, 54, INHALT_BREITE, 60, F_FLAECHE, false);
  ui->tf_anzeige = text(feld, &e1_schrift_28, F_TEXT, "");
  lv_obj_set_style_bg_color(ui->tf_anzeige, lv_color_hex(F_KNOPF_GEDRUECKT), 0);
  lv_obj_set_style_radius(ui->tf_anzeige, 6, 0);
  lv_obj_set_style_pad_hor(ui->tf_anzeige, 8, 0);
  lv_obj_set_style_text_align(ui->tf_anzeige, LV_TEXT_ALIGN_RIGHT, 0);
  /* Zahl endet links der Mitte, Einheit rechts daneben */
  lv_obj_align(ui->tf_anzeige, LV_ALIGN_RIGHT_MID, -(INHALT_BREITE / 2 - 14), 0);
  lv_obj_t *e = text(feld, &e1_schrift_20, F_GEDAEMPFT, w == WERT_TEMP ? einheit(ui) : "h");
  lv_obj_align(e, LV_ALIGN_LEFT_MID, INHALT_BREITE / 2 + 20, 2);
  char bereich[24];
  if (w == WERT_TEMP) {
    int32_t min, max;
    tf_grenzen(ui, &min, &max);
    lv_snprintf(bereich, sizeof bereich, "%d\xE2\x80\x93%d", (int)min, (int)max);
  } else {
    lv_snprintf(bereich, sizeof bereich, "0:01\xE2\x80\x93%u:%02u",
                (unsigned)(E1_DAUER_MAX_MIN / 60u), (unsigned)(E1_DAUER_MAX_MIN % 60u));
  }
  lv_obj_t *b = text(feld, &e1_schrift_14, F_GEDAEMPFT, bereich);
  lv_obj_align(b, LV_ALIGN_RIGHT_MID, -12, 0);

  for (unsigned z = 0; z < 10u; ++z) {
    const int32_t x = z == 0u ? 0 : (int32_t)((z - 1u) % 3u) * 101;
    const int32_t y = 122 + (int32_t)(z == 0u ? 3u : (z - 1u) / 3u) * 50;
    char ziffer[2] = {(char)('0' + z), 0};
    ui->tf_ziffer[z] = knopf(s, x, y, z == 0u ? 297 : 95, 44, F_KNOPF, &e1_schrift_28, ziffer,
                             bei_tf_ziffer, ui, z);
  }
  ui->tf_loeschen = knopf(s, 303, 122, 95, 44, F_KNOPF, &e1_schrift_28, E1_SYMBOL_LOESCHEN,
                          bei_tf_loeschen, ui, 0);
  ui->tf_ok = knopf(s, 303, 172, 95, 144, F_PRIMAER, &e1_schrift_28, LV_SYMBOL_OK, bei_tf_ok, ui,
                    0);
  tf_anzeigen(ui);
}

static void tf_zeiger_loeschen(e1_ui_t *ui) {
  ui->tf_anzeige = ui->tf_loeschen = ui->tf_ok = ui->tf_abbrechen = NULL;
  for (unsigned z = 0; z < 10u; ++z) ui->tf_ziffer[z] = NULL;
}

static void einstellen_inhalt_bauen(e1_ui_t *ui, lv_obj_t *s) {
  char name[16];
  lv_snprintf(name, sizeof name, "%s %u", tx(ui, T_BOX), ui->box + 1u);
  lv_obj_t *titel = text(s, &e1_schrift_20, F_TEXT, name);
  lv_obj_set_pos(titel, 8, 14);
  (void)knopf(s, INHALT_BREITE - 56, 2, 56, 44, F_KNOPF, &e1_schrift_20, LV_SYMBOL_CLOSE,
              bei_einstellen_zu, ui, 0);
  /* Voreinstellung, Temperatur, Dauer zwischen Titel und „Übernehmen“ */
  lv_obj_t *vz = flaeche(s, 0, 54, INHALT_BREITE, 60, F_FLAECHE, false);
  for (unsigned k = 0; k < 2u; ++k) {
    ui->vorlage_knopf[k] = knopf(vz, k ? 326 : 2, 2, 72, 56, F_KNOPF, &e1_schrift_20,
                                 k ? LV_SYMBOL_RIGHT : LV_SYMBOL_LEFT, bei_vorlage, ui, k);
  }
  ui->vorlage_name = text(vz, &e1_schrift_20, F_TEXT, "");
  lv_obj_set_width(ui->vorlage_name, INHALT_BREITE - 2 * 84);
  lv_label_set_long_mode(ui->vorlage_name, LV_LABEL_LONG_MODE_DOTS);
  lv_obj_set_style_text_align(ui->vorlage_name, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_align(ui->vorlage_name, LV_ALIGN_CENTER, 0, 0);
  for (unsigned w = 0; w < WERTE; ++w) {
    const int32_t y = 120 + (int32_t)w * 66;
    lv_obj_t *zeile = flaeche(s, 0, y, INHALT_BREITE, 60, F_FLAECHE, false);
    lv_obj_t *n = text(zeile, &e1_schrift_20, F_GEDAEMPFT, tx(ui, wert_namen[w]));
    lv_obj_align(n, LV_ALIGN_LEFT_MID, 12, 0);
    ui->minus[w] = schrittknopf(ui, zeile, 152, 2, w, false);
    ui->plus[w] = schrittknopf(ui, zeile, 326, 2, w, true);
    ui->wert[w] = text(zeile, &e1_schrift_28, F_TEXT, "");
    lv_obj_set_width(ui->wert[w], 100);
    lv_obj_set_style_text_align(ui->wert[w], LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(ui->wert[w], LV_ALIGN_LEFT_MID, 226, 0);
    /* Antippen öffnet das Tastenfeld; gedrückt grau hinterlegt */
    lv_obj_set_clickable(ui->wert[w], true);
    lv_obj_set_user_data(ui->wert[w], (void *)(uintptr_t)w);
    lv_obj_set_ext_click_area(ui->wert[w], 12);
    lv_obj_set_style_radius(ui->wert[w], 8, 0);
    lv_obj_set_style_bg_color(ui->wert[w], lv_color_hex(F_KNOPF_GEDRUECKT), LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(ui->wert[w], LV_OPA_COVER, LV_STATE_PRESSED);
    lv_obj_add_event_cb(ui->wert[w], bei_wert_antippen, LV_EVENT_CLICKED, ui);
  }
  char setzen[32];
  lv_snprintf(setzen, sizeof setzen, LV_SYMBOL_OK "  %s", tx(ui, T_UEBERNEHMEN));
  ui->knopf_uebernehmen = knopf(s, 0, 258, INHALT_BREITE, 56, F_PRIMAER, &e1_schrift_20, setzen,
                                bei_uebernehmen, ui, 0);
  entwurf_anzeigen(ui);
}

/* Overlay: abgedunkelter Hintergrund, Tafel mit der Einstellen-Ansicht */
static void einstellen_zeichnen(e1_ui_t *ui) {
  lv_obj_clean(ui->einstellen_ebene);
  for (unsigned w = 0; w < WERTE; ++w) ui->wert[w] = ui->minus[w] = ui->plus[w] = NULL;
  ui->knopf_uebernehmen = ui->vorlage_name = NULL;
  ui->vorlage_knopf[0] = ui->vorlage_knopf[1] = NULL;
  tf_zeiger_loeschen(ui);
  lv_obj_set_hidden(ui->einstellen_ebene, !ui->einstellen_offen);
  if (!ui->einstellen_offen) return;
  lv_obj_t *tafel = flaeche(ui->einstellen_ebene, 30, 0, 420, HOEHE, F_HINTERGRUND, true);
  lv_obj_set_style_border_width(tafel, 1, 0);
  lv_obj_set_style_border_color(tafel, lv_color_hex(F_LINIE), 0);
  lv_obj_t *inhalt = flaeche(tafel, 10, 2, INHALT_BREITE, HOEHE - 4, F_DURCHSICHTIG, false);
  if (ui->tastenfeld) {
    tastenfeld_bauen(ui, inhalt);
  } else {
    einstellen_inhalt_bauen(ui, inhalt);
  }
}

static void einstellen_oeffnen(e1_ui_t *ui, unsigned box) {
  if (box >= E1_UI_KAMMERN) return;
  ui->box = box;
  ui->entwurf = ui->vorgabe[box];
  ui->tastenfeld = 0;
  ui->einstellen_offen = true;
  einstellen_zeichnen(ui);
}

/* ---- Seite System ------------------------------------------------------------ */

static void bei_sprache(lv_event_t *e) {
  e1_ui_t *ui = lv_event_get_user_data(e);
  ui->sprache_seite = (unsigned)ui->sprache / PRO_SEITE;
  dialog_oeffnen(ui, E1_DIALOG_SPRACHE, 0, tx(ui, T_SPRACHE), "");
}

static void bei_einheit(lv_event_t *e) {
  e1_ui_t *ui = lv_event_get_user_data(e);
  ui->fahrenheit = index_von(e) == 1u;
  ui->ziel_neu_aufbauen = true;
  spaeter(ui);
}

static void bei_temp_schritt(lv_event_t *e) {
  e1_ui_t *ui = lv_event_get_user_data(e);
  ui->temp_schritt_c = index_von(e) == 1u ? 5u : 1u;
  ui->ziel_neu_aufbauen = true;
  spaeter(ui);
}

static void bei_zeit_schritt(lv_event_t *e) {
  e1_ui_t *ui = lv_event_get_user_data(e);
  ui->zeit_schritt_min = index_von(e) == 1u ? 30u : 10u;
  ui->ziel_neu_aufbauen = true;
  spaeter(ui);
}

static void bei_box_erkennung(lv_event_t *e) {
  e1_ui_t *ui = lv_event_get_user_data(e);
  e1_ui_box_erkennung_setzen(ui, index_von(e) == 0u);
  ui->ziel_neu_aufbauen = true;
  spaeter(ui);
}

#define ZEILE_HOEHE 48

/* Text in 20 px, nur wenn er nicht in max_breite passt kleiner bzw. gekürzt. */
static void text_einpassen(lv_obj_t *t, int32_t max_breite) {
  lv_obj_update_layout(t);
  if (lv_obj_get_width(t) > max_breite) {
    lv_obj_set_style_text_font(t, &e1_schrift_14, 0);
    lv_obj_update_layout(t);
  }
  if (lv_obj_get_width(t) > max_breite) {
    lv_label_set_long_mode(t, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_width(t, max_breite);
  }
}

/* Zeile mit Beschriftung links; die Bedienelemente beginnen bei x = rechts. */
static lv_obj_t *system_zeile(lv_obj_t *s, int32_t y, const char *name, int32_t rechts) {
  lv_obj_t *z = flaeche(s, 0, y, SEITE_BREITE, ZEILE_HOEHE, F_FLAECHE, false);
  lv_obj_t *t = text(z, &e1_schrift_20, F_TEXT, name);
  text_einpassen(t, rechts - 16 - 4);
  lv_obj_align(t, LV_ALIGN_LEFT_MID, 16, 0);
  return z;
}

/* Zwei Auswahlknöpfe rechts in einer Zeile; der aktive ist hervorgehoben. */
/* Linke Kante eines Auswahlpaars (zwei Knöpfe der Breite breite rechts). */
#define PAAR_X(breite) (SEITE_BREITE - 8 - 2 * (breite) - 4)
/* Display-Abschaltung: −/Wert/+ rechts in der Zeile */
#define DA_KNOPF 52
#define DA_WERT 72
#define DA_X (SEITE_BREITE - 8 - 2 * DA_KNOPF - DA_WERT)

static void auswahl_paar(e1_ui_t *ui, lv_obj_t *z, int32_t breite, const char *a, const char *b,
                         bool a_aktiv, lv_event_cb_t aktion, uintptr_t index_a,
                         uintptr_t index_b) {
  const int32_t x = PAAR_X(breite);
  (void)knopf(z, x, 6, breite, 36, a_aktiv ? F_PRIMAER : F_KNOPF, &e1_schrift_20, a, aktion, ui,
              index_a);
  (void)knopf(z, x + breite + 4, 6, breite, 36, a_aktiv ? F_KNOPF : F_PRIMAER, &e1_schrift_20,
              b, aktion, ui, index_b);
}

static bool trocknung_laeuft(const e1_ui_t *ui) {
  for (unsigned i = 0; i < E1_UI_KAMMERN; ++i) {
    const e1_kammer_zustand_t z = ui->kammer[i]->zustand;
    if (z == E1_KAMMER_TROCKNEN || z == E1_KAMMER_PAUSE) return true;
  }
  return false;
}

/* Erstes "%s" der Vorlage durch datei ersetzen. Bewusst ohne printf: Die
 * Vorlage kann aus dem externen Sprachpaket stammen. */
static void datei_einsetzen(char *ziel, size_t n, const char *vorlage, const char *datei) {
  size_t l = 0;
  bool ersetzt = false;
  for (const char *q = vorlage; *q && l + 1u < n; ++q) {
    if (!ersetzt && q[0] == '%' && q[1] == 's') {
      for (const char *d = datei; *d && l + 1u < n; ++d) ziel[l++] = *d;
      ersetzt = true;
      ++q;
      continue;
    }
    ziel[l++] = *q;
  }
  ziel[l] = 0;
}

static void bei_update(lv_event_t *e) {
  e1_ui_t *ui = lv_event_get_user_data(e);
  if (trocknung_laeuft(ui)) {
    hinweis(ui, tx(ui, T_UPDATE), tx(ui, T_UPDATE_GESPERRT));
    return;
  }
  char text[sizeof ui->dialog_text];
  datei_einsetzen(text, sizeof text, tx(ui, T_UPDATE_TEXT),
                  ui->update_datei ? ui->update_datei : "update.GZH");
  dialog_oeffnen(ui, E1_DIALOG_UPDATE, 0, tx(ui, T_UPDATE), text);
}

static void bei_kalibrieren(lv_event_t *e) {
  e1_ui_kalibrierung_starten(lv_event_get_user_data(e));
}

/* ---- Seite System: Steuerung (Blätterseite 1) ---------------------------------- */

/* Blätterseiten der Seite System (ui->system_seite) */
enum { SYSTEM_EINHEIT = 0, SYSTEM_ANZEIGE, SYSTEM_GERAET };

static void bei_silent(lv_event_t *e) {
  e1_ui_t *ui = lv_event_get_user_data(e);
  ui->silent = index_von(e) == 0u;
  ui->ziel_neu_aufbauen = true;
  spaeter(ui);
}

static void display_aus_zeigen(e1_ui_t *ui) {
  lv_obj_t *t = ui->display_aus_wert;
  if (!t) return;
  if (ui->display_aus_min == 0u) {
    lv_label_set_text(t, tx(ui, T_NIE));
  } else {
    lv_label_set_text_fmt(t, "%u min", (unsigned)ui->display_aus_min);
  }
  /* 20 px wie die übrige Zeile, nur zu lange Werte kleiner */
  lv_obj_set_style_text_font(t, &e1_schrift_20, 0);
  lv_label_set_long_mode(t, LV_LABEL_LONG_MODE_WRAP);
  lv_obj_set_width(t, LV_SIZE_CONTENT);
  text_einpassen(t, DA_WERT);
  lv_obj_set_width(t, DA_WERT);
  lv_obj_align(t, LV_ALIGN_RIGHT_MID, -8 - DA_KNOPF, 0);
}

static void bei_display_aus(lv_event_t *e) {
  e1_ui_t *ui = lv_event_get_user_data(e);
  unsigned i = 0;
  while (i + 1u < E1_EINST_DISPLAY_AUS_STUFEN && e1_einst_display_aus_min[i] != ui->display_aus_min) {
    ++i;
  }
  if (index_von(e) == 1u && i + 1u < E1_EINST_DISPLAY_AUS_STUFEN) ++i;
  if (index_von(e) == 0u && i > 0u) --i;
  ui->display_aus_min = e1_einst_display_aus_min[i];
  display_aus_zeigen(ui);
}

/* ---- Seite Diagnose (versteckt) ------------------------------------------------ */

static const char *const test_namen[4] = {"PB10", "PB12", "PB13", "PB14"};

static void diagnose_auffrischen(e1_ui_t *ui) {
  static char puffer[700];
  puffer[0] = 0;
  if (ui->diagnose_text) ui->diagnose_text(ui->kontext, puffer, sizeof puffer);
  lv_label_set_text(ui->diag_text, puffer);
  for (unsigned i = 0; i < 4u; ++i) {
    lv_obj_set_style_bg_color(ui->diag_knopf[i],
                              lv_color_hex(ui->test_an[i] ? F_PRIMAER : F_KNOPF), 0);
  }
}

static void test_alle_aus(e1_ui_t *ui) {
  for (unsigned i = 0; i < 4u; ++i) {
    if (ui->test_an[i] && ui->testausgang) ui->testausgang(ui->kontext, i, false);
    ui->test_an[i] = false;
  }
}

static void bei_testausgang(lv_event_t *e) {
  e1_ui_t *ui = lv_event_get_user_data(e);
  const unsigned i = index_von(e);
  ui->test_an[i] = !ui->test_an[i];
  if (ui->testausgang) ui->testausgang(ui->kontext, i, ui->test_an[i]);
  diagnose_auffrischen(ui);
}

static void bei_diagnose_zurueck(lv_event_t *e) {
  e1_ui_t *ui = lv_event_get_user_data(e);
  ui->system_seite = SYSTEM_GERAET;
  seite_anfordern(ui, E1_SEITE_SYSTEM);
}

static void bei_diagnose(lv_event_t *e) {
  e1_ui_t *ui = lv_event_get_user_data(e);
  for (unsigned i = 0; i < E1_UI_KAMMERN; ++i) {
    const e1_kammer_zustand_t z = ui->kammer[i]->zustand;
    if (z == E1_KAMMER_TROCKNEN || z == E1_KAMMER_PAUSE) {
      hinweis(ui, tx(ui, T_DIAGNOSE), tx(ui, T_DIAG_GESPERRT));
      return;
    }
  }
  seite_anfordern(ui, E1_SEITE_DIAGNOSE);
}

static void seite_diagnose_bauen(e1_ui_t *ui, lv_obj_t *s) {
  lv_obj_t *t = text(s, &e1_schrift_20, F_TEXT, tx(ui, T_DIAGNOSE));
  lv_obj_set_pos(t, 4, 10);
  (void)knopf(s, SEITE_BREITE - 72, 4, 72, 36, F_KNOPF, &e1_schrift_20, LV_SYMBOL_LEFT,
              bei_diagnose_zurueck, ui, 0);
  ui->diag_text = text(s, &e1_schrift_14, F_TEXT, "");
  lv_obj_set_pos(ui->diag_text, 4, 46);
  lv_obj_set_width(ui->diag_text, SEITE_BREITE - 8);
  for (unsigned i = 0; i < 4u; ++i) {
    ui->diag_knopf[i] = knopf(s, UNTEN_X(i), 268, UNTEN_B, 44, F_KNOPF, &e1_schrift_20,
                              test_namen[i], bei_testausgang, ui, i);
  }
  diagnose_auffrischen(ui);
}

static void bei_system_blaettern(lv_event_t *e) {
  e1_ui_t *ui = lv_event_get_user_data(e);
  ui->system_seite = index_von(e) == 0u
                         ? (ui->system_seite + E1_SYSTEM_SEITEN - 1u) % E1_SYSTEM_SEITEN
                         : (ui->system_seite + 1u) % E1_SYSTEM_SEITEN;
  ui->ziel_neu_aufbauen = true;
  spaeter(ui);
}

/* Blätterseite 1: Einstellen (Temperatur & Zeit), Temperatureinheit,
 * Temperatur- und Zeitschritt */
static void system_seite_einheit(e1_ui_t *ui, lv_obj_t *s) {
  /* Temperatur und Zeit einer Box zuerst: führt zum Einstellen-Overlay (wer
   * es unter System sucht, findet es so auch hier) */
  lv_obj_t *z = system_zeile(s, 42, tx(ui, T_TEMP_ZEIT), PAAR_X(88));
  for (unsigned i = 0; i < E1_UI_KAMMERN; ++i) {
    char name[24];
    lv_snprintf(name, sizeof name, "%s %u", tx(ui, T_BOX), i + 1u);
    ui->system_einstellen[i] = knopf(z, PAAR_X(88) + (int32_t)i * (88 + 4), 6, 88, 36, F_KNOPF,
                                     &e1_schrift_20, name, bei_bearbeiten, ui, i);
  }
  z = system_zeile(s, 96, tx(ui, T_EINHEIT), PAAR_X(72));
  auswahl_paar(ui, z, 72, GRAD "C", GRAD "F", !ui->fahrenheit, bei_einheit, 0, 1);
  /* fein/grob in der Anzeige-Einheit: 1/5 °C bzw. 5/10 °F */
  z = system_zeile(s, 150, tx(ui, T_TEMP_SCHRITT), PAAR_X(72));
  auswahl_paar(ui, z, 72, ui->fahrenheit ? "5 " GRAD "F" : "1 " GRAD "C",
               ui->fahrenheit ? "10 " GRAD "F" : "5 " GRAD "C", ui->temp_schritt_c == 1u,
               bei_temp_schritt, 0, 1);
  /* breitere Knöpfe, damit „30 min“ in 20 px passt */
  z = system_zeile(s, 204, tx(ui, T_ZEIT_SCHRITT), PAAR_X(88));
  auswahl_paar(ui, z, 88, "10 min", "30 min", ui->zeit_schritt_min == 10u, bei_zeit_schritt, 0,
               1);
}

/* Blätterseite 2: Sprache, Display-Abschaltung, Silent, Box-Erkennung */
static void system_seite_anzeige(e1_ui_t *ui, lv_obj_t *s) {
  lv_obj_t *z = system_zeile(s, 42, tx(ui, T_SPRACHE), SEITE_BREITE - 8 - 188);
  ui->sprache_auswahl = knopf(z, SEITE_BREITE - 8 - 188, 6, 188, 36, F_KNOPF, &e1_schrift_20,
                              sprachname[ui->sprache], bei_sprache, ui, 0);
  z = system_zeile(s, 96, tx(ui, T_DISPLAY_AUS), DA_X);
  ui->display_aus_minus = knopf(z, DA_X, 6, DA_KNOPF, 36, F_KNOPF,
                                &e1_schrift_20, LV_SYMBOL_MINUS, bei_display_aus, ui, 0);
  ui->display_aus_plus = knopf(z, SEITE_BREITE - 8 - DA_KNOPF, 6, DA_KNOPF, 36, F_KNOPF,
                               &e1_schrift_20, LV_SYMBOL_PLUS, bei_display_aus, ui, 1);
  ui->display_aus_wert = text(z, &e1_schrift_20, F_TEXT, "");
  lv_obj_set_style_text_align(ui->display_aus_wert, LV_TEXT_ALIGN_CENTER, 0);
  display_aus_zeigen(ui);
  z = system_zeile(s, 150, tx(ui, T_SILENT), PAAR_X(72));
  auswahl_paar(ui, z, 72, tx(ui, T_EIN), tx(ui, T_AUS), ui->silent, bei_silent, 0, 1);
  z = system_zeile(s, 204, tx(ui, T_BOX_ERKENNUNG), PAAR_X(72));
  auswahl_paar(ui, z, 72, tx(ui, T_EIN), tx(ui, T_AUS), ui->box_erkennung, bei_box_erkennung, 0,
               1);
}

static void wlan_zeigen(e1_ui_t *ui) {
  if (ui->wlan_wert == NULL) return;
  char t[32];
  if (!ui->wlan[0]) {
    lv_snprintf(t, sizeof t, "\xE2\x80\x93");
  } else {
    lv_snprintf(t, sizeof t, "%s%s", ui->wlan_hotspot ? "Hotspot " : "", ui->wlan);
  }
  lv_label_set_text(ui->wlan_wert, t);
}

/* Blätterseite 3: Update, Kalibrieren, Adresse des WLAN-Moduls, Version */
static void system_seite_geraet(e1_ui_t *ui, lv_obj_t *s) {
  lv_obj_t *z = flaeche(s, 0, 42, SEITE_BREITE, ZEILE_HOEHE, F_FLAECHE, false);
  ui->knopf_update =
      knopf(z, 8, 6, 220, 36, F_KNOPF, &e1_schrift_20, tx(ui, T_UPDATE), bei_update, ui, 0);
  ui->knopf_kalibrieren = knopf(z, 236, 6, 220, 36, F_KNOPF, &e1_schrift_20,
                                tx(ui, T_KALIBRIEREN), bei_kalibrieren, ui, 0);

  z = system_zeile(s, 96, tx(ui, T_WLAN), 200);
  ui->wlan_wert = text(z, &e1_schrift_20, F_TEXT, "");
  lv_obj_align(ui->wlan_wert, LV_ALIGN_RIGHT_MID, -16, 0);
  wlan_zeigen(ui);

  z = flaeche(s, 0, 150, SEITE_BREITE, 56, F_FLAECHE, false);
  lv_obj_t *t = text(z, &e1_schrift_28, F_GEDAEMPFT, E1_SYMBOL_INFO);
  lv_obj_align(t, LV_ALIGN_LEFT_MID, 16, 0);
  char v[48];
  lv_snprintf(v, sizeof v, "%s %s", tx(ui, T_INFO), ui->version);
  t = text(z, &e1_schrift_20, F_TEXT, v);
  lv_obj_set_pos(t, 60, 4);
  t = text(z, &e1_schrift_14, F_GEDAEMPFT, tx(ui, T_LIZENZ));
  lv_obj_set_pos(t, 60, 32);
  lv_obj_set_clickable(z, true);
  lv_obj_add_event_cb(z, bei_diagnose, LV_EVENT_LONG_PRESSED, ui);
  ui->info_zeile = z;
}

static void seite_system_bauen(e1_ui_t *ui, lv_obj_t *s) {
  lv_obj_t *t = text(s, &e1_schrift_20, F_TEXT, tx(ui, T_SYSTEM));
  lv_obj_set_pos(t, 4, 10);
  if (ui->system_seite >= E1_SYSTEM_SEITEN) ui->system_seite = 0;
  switch (ui->system_seite) {
    case SYSTEM_EINHEIT: system_seite_einheit(ui, s); break;
    case SYSTEM_ANZEIGE: system_seite_anzeige(ui, s); break;
    default: system_seite_geraet(ui, s); break;
  }
  /* unten wie auf der Startseite: ‹ 1/3 › in den ersten drei Feldern, Home
   * an der Stelle des Zahnrads */
  (void)knopf(s, UNTEN_X(0), UNTEN_Y, UNTEN_B, 56, F_KNOPF, &e1_schrift_20, LV_SYMBOL_LEFT,
              bei_system_blaettern, ui, 0);
  (void)knopf(s, UNTEN_X(2), UNTEN_Y, UNTEN_B, 56, F_KNOPF, &e1_schrift_20, LV_SYMBOL_RIGHT,
              bei_system_blaettern, ui, 1);
  ui->system_seitenzahl = text(s, &e1_schrift_20, F_GEDAEMPFT, "");
  lv_label_set_text_fmt(ui->system_seitenzahl, "%u/%u", ui->system_seite + 1u,
                        (unsigned)E1_SYSTEM_SEITEN);
  lv_obj_set_width(ui->system_seitenzahl, UNTEN_B);
  lv_obj_set_style_text_align(ui->system_seitenzahl, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_pos(ui->system_seitenzahl, UNTEN_X(1), UNTEN_Y + 16);
  ui->knopf_home = knopf(s, UNTEN_X(3), UNTEN_Y, UNTEN_B, 56, F_KNOPF, &e1_schrift_28,
                         LV_SYMBOL_HOME, bei_navigation, ui, E1_SEITE_START);
}

/* ---- Aufbau und Aktualisierung ---------------------------------------------- */

static void diagnose_auffrischen(e1_ui_t *ui);

static void anzeige_auffrischen(e1_ui_t *ui) {
  if (ui->gebaut == E1_SEITE_START) start_auffrischen(ui);
  if (ui->gebaut == E1_SEITE_DIAGNOSE) diagnose_auffrischen(ui);
}

static void seiten_zeiger_loeschen(e1_ui_t *ui) {
  for (unsigned i = 0; i < E1_UI_KAMMERN; ++i) {
    ui->tab[i] = NULL;
    ui->tab_status[i] = NULL;
  }
  for (unsigned i = 0; i < E1_UI_KAMMERN; ++i) {
    ui->ist[i] = ui->soll[i] = ui->feuchte[i] = ui->restzeit[i] = NULL;
    ui->bearbeiten[i] = ui->system_einstellen[i] = NULL;
  }
  ui->knopf_start = ui->knopf_pause = ui->knopf_stopp = NULL;
  ui->knopf_system = ui->knopf_home = NULL;
  ui->display_aus_wert = ui->display_aus_minus = ui->display_aus_plus = NULL;
  ui->knopf_update = ui->knopf_kalibrieren = ui->info_zeile = ui->system_seitenzahl = NULL;
  ui->wlan_wert = NULL;
  ui->diag_text = NULL;
  for (unsigned i = 0; i < 4u; ++i) ui->diag_knopf[i] = NULL;
}

static void seite_bauen(e1_ui_t *ui, e1_seite_t seite) {
  if (ui->gebaut == E1_SEITE_DIAGNOSE && seite != E1_SEITE_DIAGNOSE) test_alle_aus(ui);
  lv_obj_clean(ui->inhalt);
  seiten_zeiger_loeschen(ui);
  ui->seite = seite;
  ui->ziel_seite = seite;
  switch (seite) {
    case E1_SEITE_SYSTEM: seite_system_bauen(ui, ui->inhalt); break;
    case E1_SEITE_DIAGNOSE: seite_diagnose_bauen(ui, ui->inhalt); break;
    case E1_SEITE_START:
    case E1_SEITEN:
    default: seite_start_bauen(ui, ui->inhalt); break;
  }
  ui->gebaut = seite;
  anzeige_auffrischen(ui);
}

static void aufbauen(e1_ui_t *ui) {
  lv_obj_t *bild = lv_screen_active();
  lv_obj_clean(bild);
  ui->startbild = NULL; /* liegt ebenfalls auf lv_layer_top */
  if (ui->kal_zeit) lv_timer_delete(ui->kal_zeit);
  ui->kal_zeit = NULL;
  ui->kal_ebene = NULL;
  lv_obj_clean(lv_layer_top());
  seiten_zeiger_loeschen(ui);
  lv_obj_set_style_bg_color(bild, lv_color_hex(F_HINTERGRUND), 0);
  lv_obj_set_style_bg_opa(bild, LV_OPA_COVER, 0);
  lv_obj_set_scrollable(bild, false);

  ui->inhalt = flaeche(bild, SEITE_X, 0, SEITE_BREITE, HOEHE, F_DURCHSICHTIG, false);
  lv_obj_set_style_radius(ui->inhalt, 0, 0);
  ui->gebaut = E1_SEITEN;

  /* Einstellen-Overlay unter den Dialogen (Hinweise erscheinen darüber) */
  ui->einstellen_ebene = flaeche(lv_layer_top(), 0, 0, 480, HOEHE, 0x000000u, false);
  lv_obj_set_style_radius(ui->einstellen_ebene, 0, 0);
  lv_obj_set_style_bg_opa(ui->einstellen_ebene, LV_OPA_60, 0);
  lv_obj_set_clickable(ui->einstellen_ebene, true);
  einstellen_zeichnen(ui);

  ui->dialog_ebene = flaeche(lv_layer_top(), 0, 0, 480, HOEHE, 0x000000u, false);
  lv_obj_set_style_radius(ui->dialog_ebene, 0, 0);
  lv_obj_set_style_bg_opa(ui->dialog_ebene, LV_OPA_60, 0);
  lv_obj_set_clickable(ui->dialog_ebene, true);
  dialog_zeichnen(ui);
  seite_bauen(ui, ui->seite);
}

void e1_ui_init(e1_ui_t *ui, e1_kammer_t *kammern[E1_UI_KAMMERN],
                const e1_ui_messung_t messungen[E1_UI_KAMMERN],
                e1_ui_nach_befehl_t nach_befehl, void *kontext, const char *version,
                const e1_einstellungen_t *start) {
  e1_einstellungen_t standard;
  if (start == NULL) {
    e1_einstellungen_standard(&standard);
    start = &standard;
  }
  lv_memzero(ui, sizeof *ui);
  for (unsigned i = 0; i < E1_UI_KAMMERN; ++i) {
    ui->kammer[i] = kammern[i];
    ui->vorgabe[i] = start->vorgabe[i];
    ui->gemeldet[i] = kammern[i]->zustand;
  }
  ui->messung = messungen;
  ui->nach_befehl = nach_befehl;
  ui->kontext = kontext;
  ui->version = version ? version : "?";
  ui->sprache = start->sprache < E1_SPRACHEN ? (e1_sprache_t)start->sprache : E1_SPRACHE_DE;
  if (!e1_texte_sprache_verfuegbar(ui->sprache)) ui->sprache = E1_SPRACHE_DE;
  ui->fahrenheit = start->fahrenheit; /* Standard: Celsius */
  ui->silent = start->silent;
  ui->display_aus_min = start->display_aus_min;
  ui->temp_schritt_c = start->temp_schritt_c == 1u ? 1u : 5u;
  ui->zeit_schritt_min = start->zeit_schritt_min == 10u ? 10u : 30u;
  ui->touch_kal = start->touch;
  ui->entwurf = ui->vorgabe[0];
  ui->seite = E1_SEITE_START;
  ui->ziel_seite = E1_SEITE_START;
  ui->gebaut = E1_SEITEN;

  e1_ui_box_erkennung_setzen(ui, start->box_erkennung);

  lv_theme_t *thema = lv_theme_default_init(lv_display_get_default(), lv_color_hex(F_PRIMAER),
                                            lv_color_hex(F_ROT), true, &e1_schrift_20);
  lv_display_set_theme(lv_display_get_default(), thema);
  aufbauen(ui);
}

void e1_ui_einstellen_oeffnen(e1_ui_t *ui, unsigned box) { einstellen_oeffnen(ui, box); }

void e1_ui_seite_zeigen(e1_ui_t *ui, e1_seite_t seite) {
  if ((unsigned)seite >= E1_SEITEN) return;
  seite_bauen(ui, seite);
}

void e1_ui_sprache_setzen(e1_ui_t *ui, e1_sprache_t sprache) {
  if (!e1_texte_sprache_verfuegbar(sprache)) return;
  ui->sprache = sprache;
  aufbauen(ui);
}

bool e1_ui_sprache_waehlbar(e1_sprache_t sprache) {
  return (unsigned)sprache < SPRACHEN_WAEHLBAR && e1_texte_sprache_verfuegbar(sprache);
}

bool e1_ui_sprache_waehlen(e1_ui_t *ui, e1_sprache_t sprache) {
  if (ui->kal_ebene || !e1_ui_sprache_waehlbar(sprache)) return false;
  if (sprache == ui->sprache) return true;
  ui->sprache = sprache;
  ui->ziel_neu_aufbauen = true;
  spaeter(ui);
  return true;
}

bool e1_ui_einstellung_setzen(e1_ui_t *ui, e1_ui_einst_t art, unsigned wert) {
  if (ui->kal_ebene) return false;
  switch (art) {
    case E1_UI_EINST_SILENT:
      if (wert > 1u) return false;
      ui->silent = wert != 0u;
      break;
    case E1_UI_EINST_BOX_ERKENNUNG:
      if (wert > 1u) return false;
      e1_ui_box_erkennung_setzen(ui, wert != 0u);
      break;
    case E1_UI_EINST_DISPLAY_AUS: {
      bool stufe = false;
      for (unsigned i = 0; i < E1_EINST_DISPLAY_AUS_STUFEN; ++i) {
        stufe = stufe || e1_einst_display_aus_min[i] == wert;
      }
      if (!stufe) return false;
      ui->display_aus_min = (uint8_t)wert;
      break;
    }
    case E1_UI_EINST_FAHRENHEIT:
      if (wert > 1u) return false;
      ui->fahrenheit = wert != 0u;
      break;
    case E1_UI_EINST_TEMP_SCHRITT:
      if (wert != 1u && wert != 5u) return false;
      ui->temp_schritt_c = (uint8_t)wert;
      break;
    case E1_UI_EINST_ZEIT_SCHRITT:
      if (wert != 10u && wert != 30u) return false;
      ui->zeit_schritt_min = (uint8_t)wert;
      break;
    default:
      return false;
  }
  /* Seite System bzw. Temperaturen neu zeichnen, wie nach einer Eingabe */
  ui->ziel_neu_aufbauen = true;
  spaeter(ui);
  return true;
}

int32_t e1_ui_fahrenheit_zu_c100(int32_t grad_f) {
  const int32_t z = (grad_f * 100 - 3200) * 5; /* 1/900 °C */
  return (z >= 0 ? z + 4 : z - 4) / 9;
}

unsigned e1_ui_temp_schritt_grad(const e1_ui_t *ui) {
  const bool fein = ui->temp_schritt_c == 1u;
  if (ui->fahrenheit) return fein ? 5u : 10u;
  return fein ? 1u : 5u;
}

void e1_ui_wlan_setzen(e1_ui_t *ui, const char *adresse, bool hotspot) {
  lv_snprintf(ui->wlan, sizeof ui->wlan, "%s", adresse ? adresse : "");
  ui->wlan_hotspot = hotspot && ui->wlan[0];
  wlan_zeigen(ui);
}

void e1_ui_fahrenheit_setzen(e1_ui_t *ui, bool fahrenheit) {
  ui->fahrenheit = fahrenheit;
  aufbauen(ui);
}

static void startbild_ende(lv_timer_t *t) {
  e1_ui_t *ui = lv_timer_get_user_data(t);
  if (ui->startbild) lv_obj_delete(ui->startbild);
  ui->startbild = NULL;
  ui->startbild_zeit = NULL; /* Einmal-Timer löscht sich selbst */
}

void e1_ui_startbild_zeigen(e1_ui_t *ui, uint32_t dauer_ms) {
  if (ui->startbild_zeit) lv_timer_delete(ui->startbild_zeit);
  if (ui->startbild) lv_obj_delete(ui->startbild);
  ui->startbild = flaeche(lv_layer_top(), 0, 0, 480, HOEHE, F_HINTERGRUND, false);
  lv_obj_set_style_radius(ui->startbild, 0, 0);
  lv_obj_set_clickable(ui->startbild, true); /* Berührungen abfangen */
  int32_t logo_hoehe = 0;
  for (unsigned n = 0; n < e1_logo_anzahl; ++n) logo_hoehe += (int32_t)e1_logo[n].header.h;
  int32_t y = (HOEHE - logo_hoehe) / 2 - 18;
  for (unsigned n = 0; n < e1_logo_anzahl; ++n) {
    lv_obj_t *logo = lv_image_create(ui->startbild);
    lv_image_set_src(logo, &e1_logo[n]);
    lv_obj_set_style_image_recolor(logo, lv_color_hex(F_TEXT), 0);
    lv_obj_set_style_image_recolor_opa(logo, LV_OPA_COVER, 0);
    lv_obj_set_pos(logo, (480 - (int32_t)e1_logo[n].header.w) / 2, y);
    y += (int32_t)e1_logo[n].header.h;
  }
  char v[48];
  lv_snprintf(v, sizeof v, "%s %s", tx(ui, T_INFO), ui->version);
  lv_obj_t *t = text(ui->startbild, &e1_schrift_14, F_GEDAEMPFT, v);
  lv_obj_align(t, LV_ALIGN_BOTTOM_MID, 0, -28);
  ui->startbild_zeit = lv_timer_create(startbild_ende, dauer_ms, ui);
  lv_timer_set_repeat_count(ui->startbild_zeit, 1);
}

/* ---- Touch-Kalibrierung ------------------------------------------------------ */

static const e1_punkt_t kal_ziel[3] = {{48, 40}, {432, 160}, {240, 280}};
#define KAL_PROBEN 8u

static void kal_kreuz_setzen(e1_ui_t *ui) {
  const e1_punkt_t p = kal_ziel[ui->kal_punkt];
  lv_obj_set_pos(ui->kal_kreuz, p.x - 15, p.y - 15);
}

static void kal_beenden(e1_ui_t *ui) {
  if (ui->kal_ebene) lv_obj_delete(ui->kal_ebene);
  ui->kal_ebene = NULL;
  ui->kal_kreuz = NULL;
  ui->kal_text = NULL;
}

static void kal_schritt(lv_timer_t *t) {
  e1_ui_t *ui = lv_timer_get_user_data(t);
  uint16_t x = 0, y = 0;
  const bool gedrueckt = ui->touch_roh != NULL && ui->touch_roh(&x, &y);
  if (ui->kal_warte_loslassen) {
    if (gedrueckt) return;
    ui->kal_warte_loslassen = false;
    if (ui->kal_punkt < 3u) {
      kal_kreuz_setzen(ui);
      return;
    }
    e1_touch_kal_t k;
    if (e1_touch_kal_berechnen(&k, kal_ziel, ui->kal_roh)) {
      ui->touch_kal = k;
      ui->touch_neu_kalibriert = true;
      lv_timer_delete(t);
      ui->kal_zeit = NULL;
      kal_beenden(ui);
      dialog_oeffnen(ui, E1_DIALOG_HINWEIS, 0, tx(ui, T_KAL_OK), "");
    } else {
      ui->kal_punkt = 0;
      lv_label_set_text(ui->kal_text, tx(ui, T_KAL_FEHLER));
      kal_kreuz_setzen(ui);
    }
    return;
  }
  if (!gedrueckt) {
    ui->kal_proben = 0;
    ui->kal_summe_x = ui->kal_summe_y = 0;
    /* Touch reagiert gar nicht (z. B. andere Touch-Variante): nach 30 s ohne
     * Berührung abbrechen, damit das Gerät nicht in diesem Bildschirm hängt. */
    if (++ui->kal_leerlauf >= 1000u) {
      lv_timer_delete(t);
      ui->kal_zeit = NULL;
      kal_beenden(ui);
    }
    return;
  }
  ui->kal_leerlauf = 0;
  ui->kal_summe_x += x;
  ui->kal_summe_y += y;
  if (++ui->kal_proben < KAL_PROBEN) return;
  ui->kal_roh[ui->kal_punkt].x = ui->kal_summe_x / (int32_t)KAL_PROBEN;
  ui->kal_roh[ui->kal_punkt].y = ui->kal_summe_y / (int32_t)KAL_PROBEN;
  ++ui->kal_punkt;
  ui->kal_proben = 0;
  ui->kal_summe_x = ui->kal_summe_y = 0;
  ui->kal_warte_loslassen = true;
}

void e1_ui_kalibrierung_starten(e1_ui_t *ui) {
  if (ui->kal_zeit) lv_timer_delete(ui->kal_zeit);
  kal_beenden(ui);
  ui->kal_ebene = flaeche(lv_layer_top(), 0, 0, 480, HOEHE, 0x000000u, false);
  lv_obj_set_style_radius(ui->kal_ebene, 0, 0);
  lv_obj_set_clickable(ui->kal_ebene, true); /* Berührungen abfangen */
  ui->kal_text = text(ui->kal_ebene, &e1_schrift_20, F_TEXT, tx(ui, T_KAL_ANLEITUNG));
  lv_obj_align(ui->kal_text, LV_ALIGN_CENTER, 0, 0);
  ui->kal_kreuz = flaeche(ui->kal_ebene, 0, 0, 30, 30, F_DURCHSICHTIG, false);
  lv_obj_t *h = flaeche(ui->kal_kreuz, 0, 14, 30, 2, F_ROT, false);
  lv_obj_t *v = flaeche(ui->kal_kreuz, 14, 0, 2, 30, F_ROT, false);
  lv_obj_set_style_radius(h, 0, 0);
  lv_obj_set_style_radius(v, 0, 0);
  ui->kal_punkt = 0;
  ui->kal_proben = 0;
  ui->kal_summe_x = ui->kal_summe_y = 0;
  ui->kal_warte_loslassen = false;
  ui->kal_leerlauf = 0;
  kal_kreuz_setzen(ui);
  ui->kal_zeit = lv_timer_create(kal_schritt, 30, ui);
}

void e1_ui_box_erkennung_setzen(e1_ui_t *ui, bool aktiv) {
  ui->box_erkennung = aktiv;
  for (unsigned i = 0; i < E1_UI_KAMMERN; ++i) e1_kammer_box_erkennung_setzen(ui->kammer[i], aktiv);
}

void e1_ui_aktualisieren(e1_ui_t *ui) {
  for (unsigned i = 0; i < E1_UI_KAMMERN; ++i) {
    const e1_kammer_t *k = ui->kammer[i];
    const e1_kammer_zustand_t z = k->zustand;
    const e1_kammer_zustand_t vorher = ui->gemeldet[i];
    if (z == vorher) continue;
    const bool fertig = z == E1_KAMMER_FERTIG && vorher == E1_KAMMER_TROCKNEN;
    const bool abgenommen = z == E1_KAMMER_BEREIT && k->abbruch_durch_box &&
                            (vorher == E1_KAMMER_TROCKNEN || vorher == E1_KAMMER_PAUSE);
    const bool fehler = z == E1_KAMMER_FEHLER;
    if (!fertig && !abgenommen && !fehler) {
      ui->gemeldet[i] = z;
      continue;
    }
    /* Fehler verdrängen andere Dialoge, aber keinen Fehlerdialog. */
    if (ui->dialog != E1_DIALOG_KEINER && (!fehler || ui->dialog == E1_DIALOG_FEHLER)) continue;

    char titel[128];
    lv_snprintf(titel, sizeof titel, "%s %u: %s", tx(ui, T_BOX), i + 1u,
                fehler ? fehler_text(ui, k->fehler)
                       : (fertig ? tx(ui, T_TROCKNUNG_FERTIG) : tx(ui, T_NICHT_ERKANNT)));
    if (fehler) {
      dialog_oeffnen(ui, E1_DIALOG_FEHLER, i, titel, tx(ui, T_FEHLER_TEXT));
    } else if (fertig) {
      dialog_oeffnen(ui, E1_DIALOG_FERTIG, i, titel, tx(ui, T_TROCKNUNG_FERTIG_TEXT));
    } else {
      dialog_oeffnen(ui, E1_DIALOG_HINWEIS, i, titel, tx(ui, T_HEIZUNG_DEAKTIVIERT));
    }
    ui->box = i;
    ui->gemeldet[i] = z;
  }
  anzeige_auffrischen(ui);
}
