/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Bedienabläufe der Oberfläche ohne Fenster: Klicks werden als LVGL-Ereignisse
 * gesendet, geprüft wird die Wirkung auf die Kammern (echter Kern). */
#include <string.h>

#include "e1_konsole.h"
#include "kopflos.h"
#include "pruefung.h"
#include "szenario.h"

static e1_szenario_t s;

/* Klick senden und verzögerte Änderungen (lv_async_call) ausführen lassen. */
static void klick(lv_obj_t *o) {
  PRUEFE(o != NULL);
  if (o) lv_obj_send_event(o, LV_EVENT_CLICKED, NULL);
  e1_kopflos_zeit(1);
}

/* Start/Pause/Stopp unten antippen und im Auswahldialog wählen:
 * wahl 1 = Box 1, 2 = Box 2, 3 = beide, 0 = Abbrechen */
static void aktion(lv_obj_t *knopf_unten, unsigned wahl) {
  klick(knopf_unten);
  klick(s.app.ui.dialog_knopf[wahl]);
}
static void starten(unsigned box) { aktion(s.app.ui.knopf_start, box + 1u); }

/* −/+-Knopf antippen (n-mal) */
static void tippen(lv_obj_t *o, unsigned n) {
  PRUEFE(o != NULL);
  for (unsigned i = 0; o && i < n; ++i) lv_obj_send_event(o, LV_EVENT_SHORT_CLICKED, NULL);
}

static void neu(void) {
  e1_szenario_init(&s, 22.0, "test");
}

/* Einstellen-Overlay über die Box-Karte: Werte ändern, Übernehmen setzt nur
 * die Vorgabe dieser Box (kein Start) und schließt das Overlay */
/* Hauptschleife blockiert länger als ein Zyklus: Die nachgeholten Zyklen
 * dürfen den Sensor nicht vor Wandlungsende abholen (Anzeige blinkte "--"). */
static void test_sensor_nachholen(void) {
  neu();
  e1_szenario_laufen(&s, 1000);
  PRUEFE(s.app.messung[0].gueltig && s.app.messung[1].gueltig);
  e1_sim.jetzt_ms += 350; /* z. B. langes Neuzeichnen */
  for (unsigned i = 0; i < 4u; ++i) {
    e1_app_schritt(&s.app); /* holt Zyklen ohne Zeitfortschritt nach */
    PRUEFE(s.app.messung[0].gueltig && s.app.messung[1].gueltig);
  }
  e1_szenario_laufen(&s, 1000);
  PRUEFE(s.app.messung[0].gueltig && s.app.messung[1].gueltig);
  PRUEFE(s.app.sensor_fehler[0] == 0u && s.app.sensor_fehler[1] == 0u);
}

static void test_einstellen_uebernehmen(void) {
  neu();
  s.app.ui.vorgabe[1].soll_c100 = 7000;
  PRUEFE(!s.app.ui.einstellen_offen);
  klick(s.app.ui.tab[1]); /* Karte Box 2: Overlay mit ihren Werten */
  PRUEFE(s.app.ui.einstellen_offen);
  PRUEFE_GLEICH(s.app.ui.box, 1);
  PRUEFE_GLEICH(s.app.ui.gebaut, E1_SEITE_START); /* Startseite bleibt darunter */
  PRUEFE(strcmp(lv_label_get_text(s.app.ui.wert[0]), "70\xC2\xB0" "C") == 0);
  /* 70 °C / 6:00 (PLA-Werkseinstellung) -> 65 °C / 3:30 */
  PRUEFE(strcmp(lv_label_get_text(s.app.ui.wert[1]), "6") == 0);
  tippen(s.app.ui.minus[0], 5);
  tippen(s.app.ui.minus[1], 3);
  tippen(s.app.ui.plus[2], 6);
  PRUEFE(strcmp(lv_label_get_text(s.app.ui.wert[0]), "65\xC2\xB0" "C") == 0);
  PRUEFE(strcmp(lv_label_get_text(s.app.ui.wert[1]), "3") == 0);
  PRUEFE(strcmp(lv_label_get_text(s.app.ui.wert[2]), "30") == 0);
  klick(s.app.ui.knopf_uebernehmen);
  e1_kopflos_zeit(1);
  PRUEFE(!s.app.ui.einstellen_offen);
  PRUEFE(s.app.ui.wert[0] == NULL);
  PRUEFE_GLEICH(s.app.ui.vorgabe[1].soll_c100, 6500);
  PRUEFE_GLEICH(s.app.ui.vorgabe[1].dauer_min, 210);
  PRUEFE_GLEICH(s.app.ui.vorgabe[0].soll_c100, 5000); /* Box 1 unverändert */
  PRUEFE_GLEICH(s.app.kammer[1].zustand, E1_KAMMER_BEREIT); /* nicht gestartet */
  PRUEFE_GLEICH(s.app.ui.gebaut, E1_SEITE_START);
  PRUEFE(strcmp(lv_label_get_text(s.app.ui.soll[1]), "Soll 65\xC2\xB0" "C") == 0);
  PRUEFE(strcmp(lv_label_get_text(s.app.ui.restzeit[1]), "03:30:00") == 0);
  /* Start nutzt die übernommene Vorgabe */
  starten(1);
  PRUEFE_GLEICH(s.app.kammer[1].zustand, E1_KAMMER_TROCKNEN);
  PRUEFE_GLEICH(s.app.kammer[1].soll_c100, 6500);
  PRUEFE_GLEICH(s.app.kammer[1].rest_ms, 210u * 60000u);
  e1_szenario_laufen(&s, 2000);
  PRUEFE(s.app.kammer[1].leistung_promille > 0);
}

/* Overlay: ✕ verwirft Änderungen; Box ohne Sockel zeigt „Keine Box“;
 * Sprachwechsel baut ein offenes Overlay mit neu auf */
static void test_box_karte(void) {
  neu();
  s.app.ui.vorgabe[1].soll_c100 = 7500;
  e1_sim.box[1] = false;
  e1_szenario_laufen(&s, 300);
  e1_ui_aktualisieren(&s.app.ui);
  PRUEFE(strcmp(lv_label_get_text(s.app.ui.tab_status[1]), "Keine Box") == 0);
  klick(s.app.ui.tab[1]);
  PRUEFE(s.app.ui.einstellen_offen);
  PRUEFE(strcmp(lv_label_get_text(s.app.ui.wert[0]), "75\xC2\xB0" "C") == 0);
  tippen(s.app.ui.plus[0], 3);
  e1_ui_sprache_setzen(&s.app.ui, E1_SPRACHE_EN); /* Neuaufbau: Overlay bleibt */
  PRUEFE(s.app.ui.einstellen_offen && s.app.ui.wert[0] != NULL);
  PRUEFE(strcmp(lv_label_get_text(s.app.ui.wert[0]), "78\xC2\xB0" "C") == 0);
  e1_ui_sprache_setzen(&s.app.ui, E1_SPRACHE_DE);
  /* ✕ = zweites Kind des Overlay-Inhalts nach dem Titel */
  lv_obj_t *tafel = lv_obj_get_child(s.app.ui.einstellen_ebene, 0);
  lv_obj_t *inhalt = lv_obj_get_child(tafel, 0);
  klick(lv_obj_get_child(inhalt, 1));
  e1_kopflos_zeit(1);
  PRUEFE(!s.app.ui.einstellen_offen);
  PRUEFE_GLEICH(s.app.ui.vorgabe[1].soll_c100, 7500); /* verworfen */
  /* nur noch drei Symbole: Start, Voreinstellungen, System */
  PRUEFE_GLEICH(E1_NAV_SEITEN, 3);
  PRUEFE_GLEICH(E1_SEITE_SYSTEM, 2);
}

static void test_pause_und_stopp(void) {
  neu();
  /* nichts läuft: Pause und Stopp gesperrt */
  PRUEFE(lv_obj_has_state(s.app.ui.knopf_pause, LV_STATE_DISABLED));
  PRUEFE(lv_obj_has_state(s.app.ui.knopf_stopp, LV_STATE_DISABLED));
  klick(s.app.ui.knopf_start);
  PRUEFE_GLEICH(s.app.ui.dialog, E1_DIALOG_START);
  klick(s.app.ui.dialog_knopf[0]); /* Abbrechen */
  PRUEFE_GLEICH(s.app.kammer[0].zustand, E1_KAMMER_BEREIT);
  starten(0); /* Box 1 mit Vorgabe 50 °C / 4 h */
  PRUEFE_GLEICH(s.app.kammer[0].zustand, E1_KAMMER_TROCKNEN);
  PRUEFE_GLEICH(s.app.kammer[0].soll_c100, 5000);
  PRUEFE_GLEICH(s.app.kammer[1].zustand, E1_KAMMER_BEREIT);
  e1_szenario_laufen(&s, 10000);
  klick(s.app.ui.knopf_pause);
  PRUEFE_GLEICH(s.app.ui.dialog, E1_DIALOG_PAUSE);
  PRUEFE(lv_obj_has_state(s.app.ui.dialog_knopf[2], LV_STATE_DISABLED)); /* Box 2 läuft nicht */
  klick(s.app.ui.dialog_knopf[1]);
  PRUEFE_GLEICH(s.app.kammer[0].zustand, E1_KAMMER_PAUSE);
  PRUEFE_GLEICH(s.app.kammer[0].leistung_promille, 0);
  starten(0); /* Start setzt die Pause fort */
  PRUEFE_GLEICH(s.app.kammer[0].zustand, E1_KAMMER_TROCKNEN);
  /* beide: Box 2 starten, beide pausieren, beide fortsetzen */
  starten(1);
  PRUEFE_GLEICH(s.app.kammer[1].zustand, E1_KAMMER_TROCKNEN);
  aktion(s.app.ui.knopf_pause, 3);
  PRUEFE_GLEICH(s.app.kammer[0].zustand, E1_KAMMER_PAUSE);
  PRUEFE_GLEICH(s.app.kammer[1].zustand, E1_KAMMER_PAUSE);
  aktion(s.app.ui.knopf_start, 3);
  PRUEFE_GLEICH(s.app.kammer[0].zustand, E1_KAMMER_TROCKNEN);
  PRUEFE_GLEICH(s.app.kammer[1].zustand, E1_KAMMER_TROCKNEN);
  aktion(s.app.ui.knopf_stopp, 2);
  PRUEFE_GLEICH(s.app.kammer[1].zustand, E1_KAMMER_BEREIT);
  klick(s.app.ui.knopf_stopp);
  PRUEFE_GLEICH(s.app.ui.dialog, E1_DIALOG_STOPP);
  klick(s.app.ui.dialog_knopf[0]); /* Abbrechen */
  PRUEFE_GLEICH(s.app.kammer[0].zustand, E1_KAMMER_TROCKNEN);
  klick(s.app.ui.knopf_stopp);
  klick(s.app.ui.dialog_knopf[1]); /* Box 1 */
  PRUEFE_GLEICH(s.app.kammer[0].zustand, E1_KAMMER_BEREIT);
  PRUEFE_GLEICH(s.app.ui.dialog, E1_DIALOG_KEINER);
}

/* „Beide starten“, aber Box 2 fehlt: Box 1 läuft, Hinweis zu Box 2 */
static void test_start_beide_fehler(void) {
  neu();
  e1_sim.box[1] = false;
  e1_szenario_laufen(&s, 300);
  aktion(s.app.ui.knopf_start, 3);
  e1_kopflos_zeit(1);
  PRUEFE_GLEICH(s.app.kammer[0].zustand, E1_KAMMER_TROCKNEN);
  PRUEFE_GLEICH(s.app.kammer[1].zustand, E1_KAMMER_BEREIT);
  PRUEFE_GLEICH(s.app.ui.dialog, E1_DIALOG_HINWEIS);
  PRUEFE(strstr(s.app.ui.dialog_text, "Box 2") != NULL);
  PRUEFE(s.app.ui.dialog_knopf[0] != NULL);
  klick(s.app.ui.dialog_knopf[0]);
  PRUEFE_GLEICH(s.app.ui.dialog, E1_DIALOG_KEINER);
}

/* Stopp-Dialog: Box 1, Box 2, beide oder Abbrechen */
static void test_stopp_auswahl(void) {
  neu();
  PRUEFE_GLEICH(e1_kammer_starten(&s.app.kammer[0], 5000, 60), E1_ERG_OK);
  e1_szenario_laufen(&s, 300);
  klick(s.app.ui.knopf_stopp);
  PRUEFE_GLEICH(s.app.ui.dialog, E1_DIALOG_STOPP);
  /* nur Box 1 läuft: Box 2 und Beide gesperrt */
  PRUEFE(!lv_obj_has_state(s.app.ui.dialog_knopf[1], LV_STATE_DISABLED));
  PRUEFE(lv_obj_has_state(s.app.ui.dialog_knopf[2], LV_STATE_DISABLED));
  PRUEFE(lv_obj_has_state(s.app.ui.dialog_knopf[3], LV_STATE_DISABLED));
  klick(s.app.ui.dialog_knopf[0]);
  PRUEFE_GLEICH(e1_kammer_starten(&s.app.kammer[1], 5000, 60), E1_ERG_OK);
  e1_szenario_laufen(&s, 300);
  /* nur Box 2 beenden */
  klick(s.app.ui.knopf_stopp);
  PRUEFE(!lv_obj_has_state(s.app.ui.dialog_knopf[3], LV_STATE_DISABLED));
  klick(s.app.ui.dialog_knopf[2]);
  PRUEFE_GLEICH(s.app.kammer[0].zustand, E1_KAMMER_TROCKNEN);
  PRUEFE_GLEICH(s.app.kammer[1].zustand, E1_KAMMER_BEREIT);
  /* beide beenden */
  PRUEFE_GLEICH(e1_kammer_starten(&s.app.kammer[1], 5000, 60), E1_ERG_OK);
  e1_szenario_laufen(&s, 300);
  klick(s.app.ui.knopf_stopp);
  klick(s.app.ui.dialog_knopf[3]);
  PRUEFE_GLEICH(s.app.kammer[0].zustand, E1_KAMMER_BEREIT);
  PRUEFE_GLEICH(s.app.kammer[1].zustand, E1_KAMMER_BEREIT);
  PRUEFE_GLEICH(s.app.ui.dialog, E1_DIALOG_KEINER);
}

static void test_meldungen(void) {
  neu();
  starten(0);
  e1_szenario_laufen(&s, 1000);
  e1_sim.sensor_defekt[0] = true;
  e1_szenario_laufen(&s, 6000);
  e1_ui_aktualisieren(&s.app.ui);
  PRUEFE_GLEICH(s.app.kammer[0].zustand, E1_KAMMER_FEHLER);
  PRUEFE_GLEICH(s.app.ui.dialog, E1_DIALOG_FEHLER);
  PRUEFE(strstr(s.app.ui.dialog_titel, "Sensorfehler") != NULL);
  e1_sim.sensor_defekt[0] = false;
  e1_szenario_laufen(&s, 200);
  klick(s.app.ui.dialog_knopf[0]); /* Quittieren */
  PRUEFE_GLEICH(s.app.kammer[0].zustand, E1_KAMMER_BEREIT);
  PRUEFE_GLEICH(s.app.ui.dialog, E1_DIALOG_KEINER);

  /* Fertig-Meldung */
  s.app.ui.vorgabe[1].dauer_min = 1;
  starten(1);
  e1_ui_aktualisieren(&s.app.ui);
  e1_szenario_laufen(&s, 61000);
  e1_ui_aktualisieren(&s.app.ui);
  PRUEFE_GLEICH(s.app.kammer[1].zustand, E1_KAMMER_FERTIG);
  PRUEFE_GLEICH(s.app.ui.dialog, E1_DIALOG_FERTIG);
  klick(s.app.ui.dialog_knopf[0]);

  /* Box abgenommen: Lauf endet, Dialog „Nicht erkannt“ mit OK */
  starten(0);
  e1_ui_aktualisieren(&s.app.ui);
  PRUEFE_GLEICH(s.app.kammer[0].zustand, E1_KAMMER_TROCKNEN);
  e1_sim.box[0] = false;
  e1_szenario_laufen(&s, 200);
  e1_ui_aktualisieren(&s.app.ui);
  PRUEFE_GLEICH(s.app.kammer[0].zustand, E1_KAMMER_BEREIT);
  PRUEFE_GLEICH(s.app.kammer[0].leistung_promille, 0);
  PRUEFE_GLEICH(s.app.ui.dialog, E1_DIALOG_HINWEIS);
  PRUEFE(strcmp(s.app.ui.dialog_titel, "Box 1: Nicht erkannt") == 0);
  PRUEFE(strcmp(s.app.ui.dialog_text, "Heizung wurde deaktiviert.") == 0);
  PRUEFE(s.app.ui.dialog_knopf[1] == NULL);
  klick(s.app.ui.dialog_knopf[0]);
  PRUEFE_GLEICH(s.app.ui.dialog, E1_DIALOG_KEINER);
}

static void test_grenzen_einstellen(void) {
  neu();
  e1_ui_einstellen_oeffnen(&s.app.ui, 0);
  tippen(s.app.ui.plus[0], 100);
  PRUEFE_GLEICH(s.app.ui.entwurf.soll_c100, E1_SOLL_MAX_C100);
  PRUEFE(lv_obj_has_state(s.app.ui.plus[0], LV_STATE_DISABLED));
  tippen(s.app.ui.minus[0], 100);
  PRUEFE_GLEICH(s.app.ui.entwurf.soll_c100, E1_SOLL_MIN_C100);
  tippen(s.app.ui.plus[1], 200);
  tippen(s.app.ui.plus[2], 100);
  PRUEFE_GLEICH(s.app.ui.entwurf.dauer_min, 99u * 60u + 55u);
  tippen(s.app.ui.minus[1], 200);
  tippen(s.app.ui.minus[2], 100);
  PRUEFE_GLEICH(s.app.ui.entwurf.dauer_min, 0);
  klick(s.app.ui.knopf_uebernehmen); /* Dauer 0 -> Hinweis */
  PRUEFE_GLEICH(s.app.kammer[0].zustand, E1_KAMMER_BEREIT);
  PRUEFE_GLEICH(s.app.ui.dialog, E1_DIALOG_HINWEIS);
  /* Wiederholung beim Gedrückthalten */
  lv_obj_send_event(s.app.ui.plus[1], LV_EVENT_LONG_PRESSED_REPEAT, NULL);
  PRUEFE_GLEICH(s.app.ui.entwurf.dauer_min, 60);
}

static void test_system(void) {
  neu();
  PRUEFE(!s.app.ui.fahrenheit);
  PRUEFE(!s.app.ui.zeit_12h);
  PRUEFE(s.app.ui.box_erkennung);
  PRUEFE(s.app.kammer[0].box_erkennung && s.app.kammer[1].box_erkennung);
  e1_ui_box_erkennung_setzen(&s.app.ui, false);
  PRUEFE(!s.app.kammer[0].box_erkennung && !s.app.kammer[1].box_erkennung);
  e1_sim.box[0] = false;
  e1_szenario_laufen(&s, 100);
  starten(0);
  PRUEFE_GLEICH(s.app.kammer[0].zustand, E1_KAMMER_TROCKNEN);
  e1_ui_box_erkennung_setzen(&s.app.ui, true);
  e1_szenario_laufen(&s, 100);
  PRUEFE_GLEICH(s.app.kammer[0].zustand, E1_KAMMER_BEREIT);
}

static void test_voreinstellung_sprache_einheit(void) {
  neu();
  e1_ui_seite_zeigen(&s.app.ui, E1_SEITE_VOREINSTELLUNGEN);
  /* Antippen fragt nach der Box; Abbrechen ändert nichts */
  klick(s.app.ui.vor_zeile[1]); /* PETG / TPU */
  PRUEFE_GLEICH(s.app.ui.dialog, E1_DIALOG_PRESET);
  PRUEFE(strstr(s.app.ui.dialog_titel, "PETG") != NULL);
  PRUEFE(strstr(s.app.ui.dialog_text, "60\xC2\xB0" "C") != NULL);
  klick(s.app.ui.dialog_knopf[0]);
  PRUEFE_GLEICH(s.app.ui.vorgabe[1].soll_c100, 5000);
  PRUEFE_GLEICH(s.app.ui.seite, E1_SEITE_VOREINSTELLUNGEN);
  /* Box 2: übernimmt PETG, Box 1 bleibt, danach Startseite */
  klick(s.app.ui.vor_zeile[1]);
  klick(s.app.ui.dialog_knopf[2]);
  e1_kopflos_zeit(1);
  PRUEFE_GLEICH(s.app.ui.vorgabe[1].soll_c100, 6000);
  PRUEFE_GLEICH(s.app.ui.vorgabe[1].dauer_min, 360);
  PRUEFE_GLEICH(s.app.ui.vorgabe[0].soll_c100, 5000);
  PRUEFE_GLEICH(s.app.ui.gebaut, E1_SEITE_START);
  PRUEFE(strcmp(lv_label_get_text(s.app.ui.soll[1]), "Soll 60\xC2\xB0" "C") == 0);
  PRUEFE_GLEICH(s.app.kammer[1].zustand, E1_KAMMER_BEREIT); /* nur gesetzt, nicht gestartet */
  /* Beide: PA (Nylon) / PC */
  e1_ui_seite_zeigen(&s.app.ui, E1_SEITE_VOREINSTELLUNGEN);
  klick(s.app.ui.vor_zeile[3]);
  klick(s.app.ui.dialog_knopf[3]);
  PRUEFE(s.app.ui.vorgabe[0].soll_c100 == 8000 && s.app.ui.vorgabe[1].soll_c100 == 8000);
  PRUEFE(s.app.ui.vorgabe[0].dauer_min == 720 && s.app.ui.vorgabe[1].dauer_min == 720);

  e1_ui_sprache_setzen(&s.app.ui, E1_SPRACHE_EN);
  e1_ui_seite_zeigen(&s.app.ui, E1_SEITE_START);
  PRUEFE(strcmp(lv_label_get_text(s.app.ui.tab_status[0]), "Ready") == 0);
  e1_ui_fahrenheit_setzen(&s.app.ui, true);
  PRUEFE(strstr(lv_label_get_text(s.app.ui.soll[0]), "176\xC2\xB0" "F") != NULL); /* 80 °C */
  e1_ui_sprache_setzen(&s.app.ui, E1_SPRACHE_DE);
  PRUEFE(strcmp(lv_label_get_text(s.app.ui.tab_status[0]), "Bereit") == 0);
}

static void test_startbild(void) {
  neu();
  e1_ui_startbild_zeigen(&s.app.ui, 2000);
  PRUEFE(s.app.ui.startbild != NULL);
  e1_kopflos_zeit(1900);
  PRUEFE(s.app.ui.startbild != NULL);
  e1_kopflos_zeit(200);
  PRUEFE(s.app.ui.startbild == NULL);
  /* Neuaufbau während des Startbilds entfernt es sauber */
  e1_ui_startbild_zeigen(&s.app.ui, 2000);
  e1_ui_sprache_setzen(&s.app.ui, E1_SPRACHE_DE);
  PRUEFE(s.app.ui.startbild == NULL);
  /* Erneut zeigen, während der alte Timer läuft: volle neue Dauer */
  e1_ui_startbild_zeigen(&s.app.ui, 2000);
  e1_kopflos_zeit(500);
  PRUEFE(s.app.ui.startbild != NULL);
  e1_kopflos_zeit(1600);
  PRUEFE(s.app.ui.startbild == NULL);
}

static void test_einstellungen_neustart(void) {
  neu();
  e1_ui_sprache_setzen(&s.app.ui, E1_SPRACHE_EN);
  e1_ui_fahrenheit_setzen(&s.app.ui, true);
  s.app.ui.silent = true;
  s.app.ui.vorgabe[1].soll_c100 = 7000;
  e1_szenario_laufen(&s, 1000);
  PRUEFE(s.app.einst_offen);              /* geändert, noch nicht gespeichert */
  e1_szenario_laufen(&s, 4000);
  PRUEFE(!s.app.einst_offen);
  e1_szenario_neustart(&s, "test");       /* Flash bleibt erhalten */
  PRUEFE(s.app.einst_geladen);
  PRUEFE_GLEICH(s.app.ui.sprache, E1_SPRACHE_EN);
  PRUEFE(s.app.ui.fahrenheit);
  PRUEFE(s.app.ui.silent);
  PRUEFE_GLEICH(s.app.ui.vorgabe[1].soll_c100, 7000);
  /* Erstes Einschalten: Standardwerte */
  neu();
  PRUEFE(!s.app.einst_geladen);
  PRUEFE_GLEICH(s.app.ui.sprache, E1_SPRACHE_DE);
  PRUEFE(!s.app.ui.fahrenheit && !s.app.ui.zeit_12h);
}

static void test_sprache_fr(void) {
  neu();
  s.app.ui.system_seite = 1;
  e1_ui_seite_zeigen(&s.app.ui, E1_SEITE_SYSTEM);
  klick(s.app.ui.sprache_auswahl);
  PRUEFE_GLEICH(s.app.ui.dialog, E1_DIALOG_SPRACHE);
  klick(s.app.ui.dialog_knopf[3]);
  PRUEFE_GLEICH(s.app.ui.sprache, E1_SPRACHE_FR);
  PRUEFE_GLEICH(s.app.ui.dialog, E1_DIALOG_KEINER);
  e1_ui_seite_zeigen(&s.app.ui, E1_SEITE_START);
  PRUEFE(strcmp(lv_label_get_text(s.app.ui.tab_status[0]), "Prêt") == 0);
  e1_szenario_laufen(&s, 5000);
  e1_szenario_neustart(&s, "test");
  PRUEFE_GLEICH(s.app.ui.sprache, E1_SPRACHE_FR);
  PRUEFE(strcmp(lv_label_get_text(s.app.ui.tab_status[0]), "Prêt") == 0);
  for (int i = 0; i < T_TEXTE; ++i) PRUEFE(strcmp(e1_text(E1_SPRACHE_FR, i), "?") != 0);
}

static void test_weitere_sprachen(void) {
  neu();
  s.app.ui.system_seite = 1;
  e1_ui_seite_zeigen(&s.app.ui, E1_SEITE_SYSTEM);
  klick(s.app.ui.sprache_auswahl);
  PRUEFE(!lv_obj_has_state(s.app.ui.sprache_vor, LV_STATE_DISABLED));
  klick(s.app.ui.dialog_knopf[4]); /* Español */
  PRUEFE_GLEICH(s.app.ui.sprache, E1_SPRACHE_ES);
  klick(s.app.ui.sprache_auswahl);
  klick(s.app.ui.dialog_knopf[6]); /* Português, noch Seite 1 */
  PRUEFE_GLEICH(s.app.ui.sprache, E1_SPRACHE_PT);
  e1_szenario_laufen(&s, 5000);
  e1_szenario_neustart(&s, "test");
  PRUEFE_GLEICH(s.app.ui.sprache, E1_SPRACHE_PT);
  PRUEFE(strcmp(lv_label_get_text(s.app.ui.tab_status[0]), "Pronta") == 0);
  s.app.ui.system_seite = 1;
  e1_ui_seite_zeigen(&s.app.ui, E1_SEITE_SYSTEM);
  klick(s.app.ui.sprache_auswahl);
  PRUEFE_GLEICH(s.app.ui.sprache_seite, 0);
  klick(s.app.ui.sprache_vor);
  PRUEFE_GLEICH(s.app.ui.sprache_seite, 1);
  klick(s.app.ui.dialog_knopf[1]); /* Čeština */
  PRUEFE_GLEICH(s.app.ui.sprache, E1_SPRACHE_CS);
  e1_ui_seite_zeigen(&s.app.ui, E1_SEITE_START);
  PRUEFE(strcmp(lv_label_get_text(s.app.ui.tab_status[0]), "Připraven") == 0);
  /* Wieder auf der Seite der gewählten Sprache; Seite 2 ist die letzte */
  s.app.ui.system_seite = 1;
  e1_ui_seite_zeigen(&s.app.ui, E1_SEITE_SYSTEM);
  klick(s.app.ui.sprache_auswahl);
  PRUEFE_GLEICH(s.app.ui.sprache_seite, 1);
  PRUEFE(lv_obj_has_state(s.app.ui.sprache_vor, LV_STATE_DISABLED));
  klick(s.app.ui.sprache_zurueck);
  klick(s.app.ui.dialog_knopf[5]); /* Italiano */
  PRUEFE_GLEICH(s.app.ui.sprache, E1_SPRACHE_IT);
}

static void test_alle_sprachen(void) {
  for (unsigned n = 0; n < E1_SPRACHEN; ++n) {
    neu();
    s.app.ui.system_seite = 1;
    e1_ui_seite_zeigen(&s.app.ui, E1_SEITE_SYSTEM);
    klick(s.app.ui.sprache_auswahl);
    while (s.app.ui.sprache_seite < n / E1_UI_SPRACHEN_PRO_SEITE) klick(s.app.ui.sprache_vor);
    klick(s.app.ui.dialog_knopf[n % E1_UI_SPRACHEN_PRO_SEITE + 1u]);
    PRUEFE_GLEICH(s.app.ui.sprache, n);
    e1_szenario_laufen(&s, 5000);
    e1_szenario_neustart(&s, "test");
    PRUEFE_GLEICH(s.app.ui.sprache, n);
  }
}

#if defined(E1_CJK)
/* Nächstes UTF-8-Zeichen (Texte sind gültiges UTF-8), 0 am Ende. */
static uint32_t utf8_naechstes(const char *t, uint32_t *i) {
  const unsigned char *p = (const unsigned char *)t + *i;
  if (!p[0]) return 0;
  const unsigned n = p[0] < 0x80u ? 1u : p[0] < 0xE0u ? 2u : p[0] < 0xF0u ? 3u : 4u;
  uint32_t cp = n == 1u ? p[0] : (uint32_t)(p[0] & (0x7Fu >> n));
  for (unsigned k = 1; k < n; ++k) cp = (cp << 6) | (uint32_t)(p[k] & 0x3Fu);
  *i += n;
  return cp;
}

/* CJK (volle Variante): Texte und Glyphen über die Fallback-Schrift. */
static void test_cjk(void) {
  neu();
  e1_ui_sprache_setzen(&s.app.ui, E1_SPRACHE_ZH);
  e1_ui_seite_zeigen(&s.app.ui, E1_SEITE_START);
  PRUEFE(strcmp(lv_label_get_text(s.app.ui.tab_status[0]), "就绪") == 0);
  e1_ui_sprache_setzen(&s.app.ui, E1_SPRACHE_KO);
  PRUEFE(strcmp(lv_label_get_text(s.app.ui.tab_status[0]), "준비") == 0);
  /* Alle Zeichen aller CJK-Texte sind in 14 und 20 px darstellbar. */
  const lv_font_t *schriften[] = {&e1_schrift_14, &e1_schrift_20};
  for (unsigned sp = E1_SPRACHE_ZH; sp <= E1_SPRACHE_KO; ++sp) {
    for (int id = 0; id < T_TEXTE; ++id) {
      const char *t = e1_text((e1_sprache_t)sp, (e1_text_t)id);
      uint32_t i = 0;
      for (uint32_t cp = utf8_naechstes(t, &i); cp; cp = utf8_naechstes(t, &i)) {
        for (unsigned f = 0; f < 2u; ++f) {
          lv_font_glyph_dsc_t g;
          const bool da = lv_font_get_glyph_dsc(schriften[f], &g, cp, 0) && !g.is_placeholder;
          if (!da) fprintf(stderr, "fehlt: U+%04X\n", (unsigned)cp);
          PRUEFE(da);
        }
      }
    }
  }
}
#endif

static void test_silent_watchdog(void) {
  neu();
  const uint32_t wd = e1_sim.watchdog;
  e1_szenario_laufen(&s, 1000);
  PRUEFE(e1_sim.watchdog - wd >= 9u); /* jeder 100-ms-Zyklus füttert */
  /* Silent: Lüfter 70 % während des Laufs */
  s.app.ui.silent = true;
  e1_szenario_laufen(&s, 300);
  starten(0);
  e1_szenario_laufen(&s, 300);
  PRUEFE_GLEICH(e1_sim.luefter[0], 70);
  s.app.ui.silent = false;
  e1_szenario_laufen(&s, 300);
  PRUEFE_GLEICH(e1_sim.luefter[0], 100);
  klick(s.app.ui.knopf_stopp);
  klick(s.app.ui.dialog_knopf[1]);
  /* Kein Auto-Trocknen mehr (entfernt 2026-11-18): feuchte Box startet nie */
  neu();
  e1_sim.ersatz[1].feuchte_basis = 70.0;
  e1_szenario_laufen(&s, 120000);
  PRUEFE_GLEICH(s.app.kammer[1].zustand, E1_KAMMER_BEREIT);
}

/* System: zwei Blätterseiten, Navigation führt immer auf Seite 1 */
static void test_system_seiten(void) {
  neu();
  e1_ui_seite_zeigen(&s.app.ui, E1_SEITE_SYSTEM);
  PRUEFE_GLEICH(s.app.ui.system_seite, 0);
  PRUEFE(s.app.ui.display_aus_wert != NULL);
  PRUEFE(strcmp(lv_label_get_text(s.app.ui.display_aus_wert), "nie") == 0);
  PRUEFE(s.app.ui.info_zeile == NULL);
  PRUEFE(strcmp(lv_label_get_text(s.app.ui.system_seitenzahl), "1/2") == 0);
  /* Blättern (rechter Pfeil = vorletztes Kind vor der Seitenzahl) */
  lv_obj_t *seite = s.app.ui.inhalt;
  klick(lv_obj_get_child(seite, (int32_t)lv_obj_get_child_count(seite) - 2));
  e1_kopflos_zeit(1);
  PRUEFE_GLEICH(s.app.ui.system_seite, 1);
  PRUEFE(s.app.ui.display_aus_wert == NULL);
  PRUEFE(s.app.ui.info_zeile != NULL && s.app.ui.knopf_update != NULL);
  PRUEFE(strcmp(lv_label_get_text(s.app.ui.system_seitenzahl), "2/2") == 0);
  /* Navigation (Zahnrad) beginnt wieder auf Seite 1 */
  klick(s.app.ui.nav[E1_SEITE_START]);
  e1_kopflos_zeit(1);
  klick(s.app.ui.nav[E1_SEITE_SYSTEM]);
  e1_kopflos_zeit(1);
  PRUEFE_GLEICH(s.app.ui.gebaut, E1_SEITE_SYSTEM);
  PRUEFE_GLEICH(s.app.ui.system_seite, 0);
}

static void test_display_aus(void) {
  neu();
  PRUEFE(e1_sim.licht);
  e1_ui_seite_zeigen(&s.app.ui, E1_SEITE_SYSTEM);
  PRUEFE(strcmp(lv_label_get_text(s.app.ui.display_aus_wert), "nie") == 0);
  klick(s.app.ui.display_aus_minus); /* bleibt bei „nie“ */
  klick(s.app.ui.display_aus_plus);  /* 1 min */
  PRUEFE(strcmp(lv_label_get_text(s.app.ui.display_aus_wert), "1 min") == 0);
  klick(s.app.ui.display_aus_plus);
  klick(s.app.ui.display_aus_minus);
  PRUEFE_GLEICH(s.app.ui.display_aus_min, 1);
  e1_szenario_laufen(&s, 30000);
  PRUEFE(e1_sim.licht);
  e1_szenario_laufen(&s, 31000);
  PRUEFE(!e1_sim.licht);
  PRUEFE(s.app.display_dunkel);
  /* Berührung weckt */
  e1_sim_touch(true, 200, 100);
  e1_szenario_laufen(&s, 50);
  e1_sim_touch(false, 0, 0);
  PRUEFE(e1_sim.licht);
  e1_szenario_laufen(&s, 59000);
  PRUEFE(e1_sim.licht);
  e1_szenario_laufen(&s, 2000);
  PRUEFE(!e1_sim.licht);
  /* neue Meldung weckt (Sensorfehler während einer Trocknung) */
  s.app.kammer[0].zustand = E1_KAMMER_BEREIT;
  PRUEFE_GLEICH(e1_kammer_starten(&s.app.kammer[0], 5000, 60), E1_ERG_OK);
  e1_sim.sensor_defekt[0] = true;
  e1_szenario_laufen(&s, 10000);
  PRUEFE(s.app.ui.dialog != E1_DIALOG_KEINER);
  PRUEFE(e1_sim.licht);
  /* Einstellung bleibt über den Neustart erhalten */
  e1_szenario_laufen(&s, 4000);
  e1_szenario_neustart(&s, "test");
  PRUEFE_GLEICH(s.app.einst.display_aus_min, 1);
  PRUEFE_GLEICH(s.app.ui.display_aus_min, 1);
}

static void test_kalibrierung(void) {
  neu();
  e1_ui_kalibrierung_starten(&s.app.ui);
  PRUEFE(s.app.ui.kal_ebene != NULL);
  static const int32_t ziel[3][2] = {{48, 40}, {432, 160}, {240, 280}};
  for (unsigned i = 0; i < 3u; ++i) {
    e1_sim_touch(true, ziel[i][0] + 1, ziel[i][1] - 1); /* leicht daneben */
    for (int n = 0; n < 20; ++n) e1_kopflos_zeit(30);
    e1_sim_touch(false, 0, 0);
    for (int n = 0; n < 4; ++n) e1_kopflos_zeit(30);
  }
  PRUEFE(s.app.ui.kal_ebene == NULL);
  PRUEFE(s.app.ui.touch_neu_kalibriert);
  e1_szenario_laufen(&s, 300); /* Anwendung übernimmt die Kalibrierung */
  PRUEFE(e1_sim.kal_gesetzt);
  PRUEFE(s.app.einst.touch_kalibriert);
  e1_punkt_t p = e1_touch_kal_anwenden(&e1_sim.kal, (e1_punkt_t){0, 0});
  e1_sim_touch(true, 300, 200);
  p = e1_touch_kal_anwenden(&e1_sim.kal, (e1_punkt_t){e1_sim.touch_x, e1_sim.touch_y});
  PRUEFE(p.x >= 298 && p.x <= 302 && p.y >= 198 && p.y <= 202);
  e1_sim_touch(false, 0, 0);
  klick(s.app.ui.dialog_knopf[0]);
  /* Touch reagiert nie: Kalibrierung schließt nach 30 s von selbst */
  e1_ui_kalibrierung_starten(&s.app.ui);
  for (int n = 0; n < 990; ++n) e1_kopflos_zeit(30);
  PRUEFE(s.app.ui.kal_ebene != NULL);
  for (int n = 0; n < 20; ++n) e1_kopflos_zeit(30);
  PRUEFE(s.app.ui.kal_ebene == NULL);
  /* Gerät ohne Kalibrierung: Bildschirm erscheint beim Start */
  e1_sim_init(22.0, false);
  e1_sim.kalibrierung_noetig = true;
  e1_app_init(&s.app, "test");
  PRUEFE(s.app.ui.kal_ebene != NULL);
}

/* Systemseite auf Blätterseite 2 (Firmware-Zeile, Update, Kalibrieren) */
static void system_seite_2(void) {
  s.app.ui.system_seite = 1;
  e1_ui_seite_zeigen(&s.app.ui, E1_SEITE_SYSTEM);
}

static lv_obj_t *info_zeile(void) { return s.app.ui.info_zeile; }

static void test_diagnose(void) {
  neu();
  /* während einer Trocknung gesperrt */
  starten(0);
  system_seite_2();
  lv_obj_send_event(info_zeile(), LV_EVENT_LONG_PRESSED, NULL);
  e1_kopflos_zeit(1);
  PRUEFE_GLEICH(s.app.ui.gebaut, E1_SEITE_SYSTEM);
  PRUEFE_GLEICH(s.app.ui.dialog, E1_DIALOG_HINWEIS);
  klick(s.app.ui.dialog_knopf[0]);
  e1_ui_seite_zeigen(&s.app.ui, E1_SEITE_START);
  klick(s.app.ui.knopf_stopp);
  klick(s.app.ui.dialog_knopf[1]);
  e1_szenario_laufen(&s, 61000); /* Lüfter-Nachlauf abwarten */
  /* ohne Trocknung: öffnet */
  system_seite_2();
  lv_obj_send_event(info_zeile(), LV_EVENT_LONG_PRESSED, NULL);
  e1_kopflos_zeit(1);
  PRUEFE_GLEICH(s.app.ui.gebaut, E1_SEITE_DIAGNOSE);
  e1_szenario_laufen(&s, 400);
  const char *t = lv_label_get_text(s.app.ui.diag_text);
  PRUEFE(strstr(t, "Simulator") != NULL);
  PRUEFE(strstr(t, "Box 1: ok") != NULL);
  PRUEFE(strstr(t, "Box 2: ok") != NULL);
  /* Testausgänge */
  klick(s.app.ui.diag_knopf[0]); /* PB10 */
  PRUEFE(e1_sim.sonder[0]);
  klick(s.app.ui.diag_knopf[1]); /* PB12 = Lüfter Box 1 */
  e1_szenario_laufen(&s, 200);
  PRUEFE_GLEICH(e1_sim.luefter[0], 100);
  PRUEFE_GLEICH(e1_sim.luefter[1], 0);
  PRUEFE_GLEICH(e1_sim.heizung[0], 0);
  /* Verlassen schaltet alles ab */
  e1_ui_seite_zeigen(&s.app.ui, E1_SEITE_SYSTEM);
  e1_szenario_laufen(&s, 200);
  PRUEFE(!e1_sim.sonder[0]);
  PRUEFE_GLEICH(e1_sim.luefter[0], 0);
}

static void test_kuehler(void) {
  neu();
  e1_szenario_laufen(&s, 500);
  PRUEFE(!e1_sim.sonder[1]); /* Leerlauf: PB13 aus */
  starten(0);
  e1_szenario_laufen(&s, 500);
  PRUEFE(e1_sim.sonder[1]); /* Trocknung: an */
  klick(s.app.ui.knopf_stopp);
  klick(s.app.ui.dialog_knopf[1]);
  e1_szenario_laufen(&s, E1_APP_KUEHLER_NACHLAUF_MS - 10000u);
  PRUEFE(e1_sim.sonder[1]); /* Nachlauf */
  e1_szenario_laufen(&s, 20000);
  PRUEFE(!e1_sim.sonder[1]);
}

static void test_update(void) {
  neu();
  system_seite_2();
  klick(s.app.ui.knopf_update);
  PRUEFE_GLEICH(s.app.ui.dialog, E1_DIALOG_UPDATE);
  /* Chitu-Bootloader: update.GZH */
  PRUEFE(strstr(s.app.ui.dialog_text, "update.GZH") != NULL);
  PRUEFE(strstr(s.app.ui.dialog_text, "%s") == NULL);
  klick(s.app.ui.dialog_knopf[0]); /* Abbrechen */
  PRUEFE_GLEICH(e1_sim.neustarts, 0);
  klick(s.app.ui.knopf_update);
  klick(s.app.ui.dialog_knopf[1]); /* Neustart */
  PRUEFE_GLEICH(e1_sim.neustarts, 1);
  /* während einer Trocknung gesperrt */
  e1_ui_seite_zeigen(&s.app.ui, E1_SEITE_START);
  starten(0);
  system_seite_2();
  klick(s.app.ui.knopf_update);
  PRUEFE_GLEICH(s.app.ui.dialog, E1_DIALOG_HINWEIS);
  PRUEFE_GLEICH(e1_sim.neustarts, 1);

  /* Eigener Bootloader: E1_FW.BIN, auch auf Chinesisch */
  neu();
  e1_sim.eigener_bootloader = true;
  e1_szenario_neustart(&s, "test");
  system_seite_2();
  klick(s.app.ui.knopf_update);
  PRUEFE(strstr(s.app.ui.dialog_text, "Stick mit E1_FW.BIN einstecken") != NULL);
  klick(s.app.ui.dialog_knopf[0]);
#if defined(E1_CJK)
  e1_ui_sprache_setzen(&s.app.ui, E1_SPRACHE_ZH);
  system_seite_2();
  klick(s.app.ui.knopf_update);
  PRUEFE(strstr(s.app.ui.dialog_text, "含有 E1_FW.BIN 的 U 盘") != NULL);
  klick(s.app.ui.dialog_knopf[0]);
#endif
}

/* Konsolenbefehl senden, Ausgabe zurückgeben */
static const char *konsole(const char *eingabe) {
  e1_sim_konsole_leeren();
  e1_sim_konsole_eingeben(eingabe);
  e1_szenario_laufen(&s, 100);
  return e1_sim.konsole_aus;
}

static void test_konsole(void) {
  neu();
  PRUEFE(strstr(konsole("hilfe\r\n"), "Befehle:") != NULL);
  PRUEFE(strstr(e1_sim.konsole_aus, "> ") != NULL);
  PRUEFE(strstr(e1_sim.konsole_aus, "> > ") == NULL); /* CR LF = eine Zeile */
  const char *t = konsole("status\n");
  PRUEFE(strstr(t, "Box 1: bereit, 21.99 \xC2\xB0" "C, 47.99 %rF") != NULL);
  PRUEFE(strstr(t, "Box 2: bereit") != NULL);
  PRUEFE(strstr(konsole("M105\r"), "Box 1: bereit") != NULL);
  PRUEFE(strstr(konsole("statx\x7fus\n"), "Box 2: bereit") != NULL); /* Rücktaste */
  PRUEFE(strstr(konsole("blabla\n"), "Unbekannter Befehl") != NULL);
  PRUEFE(strstr(konsole("xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx\n"),
                "zu lang") != NULL);
  PRUEFE(strstr(konsole("diag\n"), "Box 1: ok") != NULL);
  PRUEFE(strstr(konsole("touch\n"), "Touch frei") != NULL);
  PRUEFE(strstr(konsole("version\n"), "E1-Firmware test") != NULL);
  PRUEFE(strstr(konsole("bild\n"), "Bild: ok 4660 89abcdef\n") != NULL);
  /* Sprache per Konsole; @G vor den Box-Zeilen */
  PRUEFE(strstr(konsole("sprache\n"), "Sprache: de\n") != NULL);
  t = konsole("st\n");
  PRUEFE(strstr(t, "@G sp=de ") != NULL && strstr(t, "@G sp=de ") < strstr(t, "@S1 "));
  PRUEFE(strstr(konsole("sprache fr\n"), "ok\n") != NULL);
  e1_szenario_laufen(&s, 300); /* Neuaufbau */
  PRUEFE(s.app.ui.sprache == E1_SPRACHE_FR);
  PRUEFE(strstr(konsole("st\n"), "@G sp=fr ") != NULL);
  PRUEFE(strstr(konsole("sprache xx\n"), "Fehler: Sprache nicht verfuegbar") != NULL);
  PRUEFE(strstr(konsole("sprachen\n"), "Sprachen: de en fr") != NULL);
  konsole("sprache de\n");
  e1_szenario_laufen(&s, 300);
  PRUEFE(s.app.ui.sprache == E1_SPRACHE_DE);
  e1_sim.bild_beschaedigt = true;
  PRUEFE(strstr(konsole("bild\n"), "Bild: Fehler CRC falsch") != NULL);
  e1_sim.bild_beschaedigt = false;

  /* Ausgänge nur im Testmodus */
  PRUEFE(strstr(konsole("ausgang PB12 an\n"), "erst") != NULL);
  PRUEFE(!s.app.ui.test_an[1]);
  konsole("test an\n");
  PRUEFE(s.app.testmodus);
  PRUEFE(strstr(konsole("ausgang PB12 an\n"), "ok") != NULL);
  konsole("ausgang pb10 1\n");
  PRUEFE(strstr(konsole("ausgang pb11 1\n"), "Fehler") != NULL);
  e1_szenario_laufen(&s, 200);
  PRUEFE(e1_sim.sonder[0]);
  PRUEFE_GLEICH(e1_sim.luefter[0], 100);
  PRUEFE_GLEICH(e1_sim.luefter[1], 0);
  PRUEFE_GLEICH(e1_sim.heizung[0], 0);
  PRUEFE(strstr(konsole("status\n"), "Testmodus aktiv") != NULL);

  /* Start einer Trocknung beendet den Testmodus */
  e1_sim_konsole_leeren();
  starten(0);
  e1_szenario_laufen(&s, 300);
  PRUEFE(!s.app.testmodus);
  PRUEFE(!e1_sim.sonder[0]);
  PRUEFE(strstr(e1_sim.konsole_aus, "Trocknung gestartet") != NULL);
  PRUEFE(e1_sim.heizung[0] > 0);
  /* während der Trocknung: kein Testmodus, kein Neustart; stopp geht */
  PRUEFE(strstr(konsole("test an\n"), "erst alle") != NULL);
  PRUEFE(strstr(konsole("neustart\n"), "erst alle") != NULL);
  PRUEFE_GLEICH(e1_sim.neustarts, 0);
  PRUEFE(strstr(konsole("stopp 3\n"), "Fehler") != NULL);
  PRUEFE(strstr(konsole("stopp 1\n"), "ok") != NULL);
  PRUEFE(s.app.kammer[0].zustand != E1_KAMMER_TROCKNEN);
  konsole("stopp 2\n");
  e1_szenario_laufen(&s, 200);
  PRUEFE_GLEICH(e1_sim.heizung[0], 0);

  /* Testmodus endet nach 5 min ohne Eingabe */
  konsole("test an\n");
  konsole("ausgang pb14 an\n");
  e1_szenario_laufen(&s, 200);
  PRUEFE_GLEICH(e1_sim.luefter[1], 100);
  e1_szenario_laufen(&s, E1_KONSOLE_TEST_MS);
  PRUEFE(!s.app.testmodus);
  e1_szenario_laufen(&s, 200);
  PRUEFE_GLEICH(e1_sim.luefter[1], 0);
  PRUEFE(strstr(e1_sim.konsole_aus, "5 min ohne Eingabe") != NULL);

  PRUEFE(strstr(konsole("neustart\n"), "Neustart") != NULL);
  PRUEFE_GLEICH(e1_sim.neustarts, 1);
}

/* ---- Review-Befunde (Firmware-Review 2026-11-18) ------------------------- */

/* Befund 2: Testmodus und Diagnose dürfen die Kühlung nicht abschalten. */
static void test_review_kuehlung_im_testmodus(void) {
  e1_szenario_init(&s, 60.0, "test"); /* Kammern noch heiß */
  e1_szenario_laufen(&s, 500);
  PRUEFE_GLEICH(e1_sim.luefter[0], E1_APP_LUEFTER_LEISE_PROZENT); /* Nachkühlen gedrosselt */
  PRUEFE(e1_sim.sonder[1]); /* Kühlkörper wegen heißer Kammer */
  konsole("test an\n");
  konsole("ausgang pb12 aus\n");
  konsole("ausgang pb13 aus\n");
  e1_szenario_laufen(&s, 200);
  PRUEFE(s.app.testmodus);
  PRUEFE_GLEICH(e1_sim.luefter[0], E1_APP_LUEFTER_LEISE_PROZENT);
  PRUEFE(e1_sim.sonder[1]);
  PRUEFE_GLEICH(e1_sim.heizung[0], 0);
  konsole("test aus\n");
}

/* Befund 3: Nach einem Neustart mit heißer Kammer läuft der Kühlkörper. */
static void test_review_kuehler_nach_neustart(void) {
  e1_szenario_init(&s, 50.0, "test");
  e1_szenario_laufen(&s, 500);
  PRUEFE(e1_sim.sonder[1]);
}

/* Befund 4: Update-Bestätigung prüft erneut auf laufende Trocknung. */
static void test_review_update_bestaetigung(void) {
  neu();
  system_seite_2();
  klick(s.app.ui.knopf_update);
  PRUEFE_GLEICH(s.app.ui.dialog, E1_DIALOG_UPDATE);
  PRUEFE(strstr(konsole("start 1 50 60\n"), "ok") != NULL);
  klick(s.app.ui.dialog_knopf[1]);
  e1_kopflos_zeit(1);
  PRUEFE_GLEICH(e1_sim.neustarts, 0);
  PRUEFE_GLEICH(s.app.ui.dialog, E1_DIALOG_HINWEIS);
  PRUEFE_GLEICH(s.app.kammer[0].zustand, E1_KAMMER_TROCKNEN);
}

/* Befund 5: Festhängender Sensor im Heizbetrieb wird zum Sensorfehler. */
static void test_review_sensor_eingefroren(void) {
  neu();
  starten(0);
  e1_szenario_laufen(&s, 60000);
  PRUEFE_GLEICH(s.app.kammer[0].zustand, E1_KAMMER_TROCKNEN);
  const uint8_t fest[4] = {0x60, 0x00, 0x40, 0x00};
  memcpy(e1_sim.sensor_fest_roh[0], fest, 4);
  e1_sim.sensor_fest[0] = true;
  e1_szenario_laufen(&s, E1_SENSOR_EINGEFROREN_MS - 1000u);
  PRUEFE_GLEICH(s.app.kammer[0].zustand, E1_KAMMER_TROCKNEN);
  e1_szenario_laufen(&s, 2000);
  PRUEFE(strstr(konsole("diag\n"), "eingefroren") != NULL);
  PRUEFE_GLEICH(e1_sim.heizung[0], 0); /* ungültige Messung: sofort aus */
  e1_szenario_laufen(&s, 6000);
  PRUEFE_GLEICH(s.app.kammer[0].zustand, E1_KAMMER_FEHLER);
  PRUEFE_GLEICH(s.app.kammer[0].fehler, E1_FEHLER_SENSOR);
  PRUEFE_GLEICH(e1_sim.heizung[0], 0);
  e1_sim.sensor_fest[0] = false;
}

/* Lange Trocknung im Simulator ohne Fehlalarm der Festhänge-Erkennung. */
static void test_review_kein_fehlalarm(void) {
  neu();
  starten(1);
  e1_szenario_laufen(&s, 20u * 60000u);
  PRUEFE_GLEICH(s.app.kammer[1].zustand, E1_KAMMER_TROCKNEN);
}

/* Befund 8: Statusabfragen verlängern den Testmodus nicht. */
static void test_review_testmodus_frist(void) {
  neu();
  konsole("test an\n");
  for (uint32_t t = 0; t < E1_KONSOLE_TEST_MS + 10000u; t += 2000u) {
    konsole("st\n");
    e1_szenario_laufen(&s, 1900);
  }
  PRUEFE(!s.app.testmodus);
}

/* Befund 9: Fehlgeschlagenes Speichern wird wiederholt, begrenzt. */
static void test_review_speichern_wiederholen(void) {
  neu();
  e1_sim.flash_defekt = true;
  s.app.ui.silent = true;
  e1_szenario_laufen(&s, 4000);
  PRUEFE_GLEICH(s.app.speicher_fehler, 1);
  PRUEFE(s.app.einst_offen);
  e1_sim.flash_defekt = false;
  e1_szenario_laufen(&s, E1_APP_SPEICHERN_WIEDERHOLEN_MS + 1000u);
  PRUEFE(!s.app.einst_offen);
  PRUEFE_GLEICH(s.app.speicher_fehler, 1);
  e1_szenario_neustart(&s, "test");
  PRUEFE(s.app.ui.silent);
  /* Dauerhaft defekt: nach E1_APP_SPEICHERN_VERSUCHE Versuchen Ruhe */
  e1_sim.flash_defekt = true;
  s.app.ui.silent = false;
  e1_szenario_laufen(&s, 4000u + E1_APP_SPEICHERN_VERSUCHE * E1_APP_SPEICHERN_WIEDERHOLEN_MS);
  PRUEFE(!s.app.einst_offen);
  PRUEFE_GLEICH(s.app.speicher_fehler, E1_APP_SPEICHERN_VERSUCHE);
  e1_sim.flash_defekt = false;
}

/* Befund 10: Empfangsfehler verwirft die betroffene Zeile. */
static void test_review_empfangsfehler(void) {
  neu();
  const char *t = konsole("sta\x01tus\n");
  PRUEFE(strstr(t, "Fehler: Empfangsfehler") != NULL);
  PRUEFE(strstr(t, "Box 1:") == NULL);
  /* verlorenes Zeilenende: beide Zeilen verworfen, eine Meldung */
  t = konsole("stopp 1\x01start 1 50 60\n");
  PRUEFE(strstr(t, "Empfangsfehler") != NULL);
  PRUEFE_GLEICH(s.app.kammer[0].zustand, E1_KAMMER_BEREIT);
  PRUEFE(strstr(konsole("status\n"), "Box 1: bereit") != NULL);
}

/* Befund 12: Messwert über 120 °C ist auch im Leerlauf Übertemperatur. */
static void test_review_zu_heiss(void) {
  neu();
  e1_sim.ersatz[0].t = 130.0;
  e1_szenario_laufen(&s, 300);
  PRUEFE_GLEICH(s.app.kammer[0].zustand, E1_KAMMER_FEHLER);
  PRUEFE_GLEICH(s.app.kammer[0].fehler, E1_FEHLER_UEBERTEMPERATUR);
  PRUEFE_GLEICH(e1_sim.luefter[0], 100);
  PRUEFE(e1_sim.sonder[1]);
  PRUEFE(strstr(konsole("diag\n"), "zu heiß") != NULL);
}

/* Befehle für das WLAN-Modul (esp32/README.md) */
/* Einstellungen der Seite System per Konsole (für die Weboberfläche) */
static void test_konsole_einstellung(void) {
  neu();
  e1_szenario_laufen(&s, 300);
  PRUEFE(strstr(konsole("einstellung\n"), "Einstellungen: silent=0 box=1 display=0 einheit=c\n") !=
         NULL);
  PRUEFE(strstr(konsole("st\n"), "@G sp=de si=0 be=1 da=0 fa=0 v1=5000,360 v2=5000,360\n") != NULL);
  PRUEFE(strstr(konsole("einstellung silent 1\n"), "ok\n") != NULL);
  PRUEFE(s.app.ui.silent);
  PRUEFE(strstr(konsole("einstellung box 0\n"), "ok\n") != NULL);
  PRUEFE(!s.app.ui.box_erkennung);
  PRUEFE(!s.app.kammer[0].box_erkennung && !s.app.kammer[1].box_erkennung);
  PRUEFE(strstr(konsole("einstellung display 10\n"), "ok\n") != NULL);
  PRUEFE_GLEICH(s.app.ui.display_aus_min, 10);
  PRUEFE(strstr(konsole("einstellung display 7\n"), "Fehler: Wert nicht erlaubt") != NULL);
  PRUEFE(strstr(konsole("einstellung silent 2\n"), "Fehler: Wert nicht erlaubt") != NULL);
  PRUEFE(strstr(konsole("einstellung einheit x\n"), "Fehler: Wert nicht erlaubt") != NULL);
  PRUEFE(strstr(konsole("einstellung box\n"), "Fehler: Wert nicht erlaubt") != NULL);
  PRUEFE(strstr(konsole("einstellung farbe 1\n"), "Fehler: einstellung") != NULL);
  PRUEFE(strstr(konsole("einstellung einheit f\n"), "ok\n") != NULL);
  e1_szenario_laufen(&s, 300); /* Neuaufbau */
  PRUEFE(s.app.ui.fahrenheit);
  PRUEFE_GLEICH(s.app.ui.display_aus_min, 10); /* unverändert durch den Fehlversuch */
  PRUEFE(strstr(konsole("st\n"), "@G sp=de si=1 be=0 da=10 fa=1 ") != NULL);
  /* Start per Konsole merkt die Werte als Vorgabe der Box (wie am Display) */
  konsole("einstellung box 1\n");
  PRUEFE(strstr(konsole("start 2 65 120\n"), "ok") != NULL);
  PRUEFE_GLEICH(s.app.ui.vorgabe[1].soll_c100, 6500);
  PRUEFE_GLEICH(s.app.ui.vorgabe[1].dauer_min, 120);
  PRUEFE(strstr(konsole("st\n"), " v1=5000,360 v2=6500,120\n") != NULL);
  PRUEFE(strstr(konsole("start 1 99 60\n"), "Fehler") != NULL);
  PRUEFE_GLEICH(s.app.ui.vorgabe[0].soll_c100, 5000); /* abgelehnt: unverändert */
  konsole("stopp 2\n");
  /* gespeichert wie am Display */
  e1_szenario_laufen(&s, E1_APP_SPEICHERN_NACH_MS + 1000u);
  e1_szenario_neustart(&s, "test");
  e1_szenario_laufen(&s, 300);
  PRUEFE(s.app.ui.silent && s.app.ui.fahrenheit && s.app.ui.box_erkennung);
  PRUEFE_GLEICH(s.app.ui.display_aus_min, 10);
  PRUEFE_GLEICH(s.app.ui.vorgabe[1].soll_c100, 6500);
}

static void test_konsole_maschine(void) {
  neu();
  e1_szenario_laufen(&s, 500);
  const char *t = konsole("st\n");
  PRUEFE(strstr(t, "@S1 z=bereit f=0 soll=0 ist=2199 rf=4799 rest=0 p=0 l=0 box=1 kl=0") != NULL);
  PRUEFE(strstr(t, "@S2 z=bereit") != NULL);
  PRUEFE(strstr(konsole("start 1 55\n"), "Fehler: start") != NULL);
  PRUEFE(strstr(konsole("start 3 55 60\n"), "Fehler: Box") != NULL);
  PRUEFE(strstr(konsole("start 1 5x 60\n"), "Fehler: start") != NULL);
  PRUEFE(strstr(konsole("start 1 150 60\n"), "Fehler: Parameter") != NULL);
  /* Grenzen 35–80 °C und 1 min bis 99:59 h gelten auch über die Konsole */
  PRUEFE(strstr(konsole("start 1 34 60\n"), "Fehler: Parameter") != NULL);
  PRUEFE(strstr(konsole("start 1 81 60\n"), "Fehler: Parameter") != NULL);
  PRUEFE(strstr(konsole("start 1 50 6000\n"), "Fehler: Parameter") != NULL);
  PRUEFE(strstr(konsole("start 1 50 0\n"), "Fehler") != NULL);
  PRUEFE(strstr(konsole("pause 1\n"), "Fehler: Zustand") != NULL);
  PRUEFE(strstr(konsole("start 1 55 90\n"), "ok") != NULL);
  PRUEFE_GLEICH(s.app.kammer[0].zustand, E1_KAMMER_TROCKNEN);
  PRUEFE_GLEICH(s.app.kammer[0].soll_c100, 5500);
  PRUEFE(s.app.kammer[0].rest_ms > 89u * 60000u && s.app.kammer[0].rest_ms <= 90u * 60000u);
  e1_szenario_laufen(&s, 3000);
  t = konsole("st\n");
  PRUEFE(strstr(t, "@S1 z=trocknen f=0 soll=5500") != NULL);
  PRUEFE(strstr(t, " kl=1") != NULL);
  PRUEFE(strstr(konsole("start 1 55 90\n"), "Fehler: Zustand") != NULL);
  PRUEFE(strstr(konsole("pause 1\n"), "ok") != NULL);
  PRUEFE_GLEICH(s.app.kammer[0].zustand, E1_KAMMER_PAUSE);
  PRUEFE(strstr(konsole("weiter 1\n"), "ok") != NULL);
  PRUEFE_GLEICH(s.app.kammer[0].zustand, E1_KAMMER_TROCKNEN);
  PRUEFE(strstr(konsole("quittieren 1\n"), "Fehler: Zustand") != NULL);
  PRUEFE(strstr(konsole("stopp 1\n"), "ok") != NULL);
  /* ohne Box kein Start */
  e1_sim.box[1] = false;
  e1_szenario_laufen(&s, 300);
  PRUEFE(strstr(konsole("start 2 50 60\n"), "Fehler: keine Box") != NULL);
  e1_sim.box[1] = true;
}

/* Ereigniszeilen von selbst (@E) */
static void test_konsole_ereignisse(void) {
  neu();
  e1_szenario_laufen(&s, 500);
  e1_sim_konsole_leeren();
  e1_szenario_laufen(&s, 1000);
  PRUEFE(strstr(e1_sim.konsole_aus, "@E") == NULL); /* ohne Wechsel still */

  PRUEFE(strstr(konsole("start 1 50 1\n"), "ok") != NULL);
  e1_szenario_laufen(&s, 300); /* Ausgabe sammelt weiter */
  PRUEFE(strstr(e1_sim.konsole_aus, "@E1 start\n") != NULL);
  /* Pause/Weiter melden keinen neuen Start */
  konsole("pause 1\n");
  konsole("weiter 1\n");
  e1_sim_konsole_leeren();
  e1_szenario_laufen(&s, 300);
  PRUEFE(strstr(e1_sim.konsole_aus, "@E1 start") == NULL);
  e1_sim_konsole_leeren();
  e1_szenario_laufen(&s, 61000);
  PRUEFE(strstr(e1_sim.konsole_aus, "@E1 fertig\n") != NULL);

  /* Box im Lauf abgenommen */
  PRUEFE(strstr(konsole("start 2 50 60\n"), "ok") != NULL);
  e1_szenario_laufen(&s, 300);
  e1_sim_konsole_leeren();
  e1_sim.box[1] = false;
  e1_szenario_laufen(&s, 300);
  PRUEFE(strstr(e1_sim.konsole_aus, "@E2 box\n") != NULL);
  e1_sim.box[1] = true;
  e1_szenario_laufen(&s, 300);

  /* Sensorfehler im Lauf */
  PRUEFE(strstr(konsole("start 2 50 60\n"), "ok") != NULL);
  e1_szenario_laufen(&s, 300);
  e1_sim_konsole_leeren();
  e1_sim.sensor_defekt[1] = true;
  e1_szenario_laufen(&s, 7000);
  PRUEFE(strstr(e1_sim.konsole_aus, "@E2 fehler f=1\n") != NULL);
  e1_sim.sensor_defekt[1] = false;

  /* Nie mitten in eine halb empfangene Eingabezeile */
  konsole("quittieren 2\n");
  e1_sim_konsole_leeren();
  e1_sim_konsole_eingeben("sta");
  PRUEFE(e1_kammer_starten(&s.app.kammer[1], 5000, 60) == E1_ERG_OK);
  e1_szenario_laufen(&s, 500);
  PRUEFE(strstr(e1_sim.konsole_aus, "@E2") == NULL);
  e1_sim_konsole_eingeben("tus\n");
  e1_szenario_laufen(&s, 300);
  PRUEFE(strstr(e1_sim.konsole_aus, "@E2 start\n") != NULL);
}

int main(void) {
  e1_kopflos_init();
  test_start_beide_fehler();
  test_stopp_auswahl();
  test_konsole();
  test_konsole_maschine();
  test_konsole_ereignisse();
  test_display_aus();
  test_update();
  test_diagnose();
  test_kuehler();
  test_einstellungen_neustart();
  test_review_kuehlung_im_testmodus();
  test_review_kuehler_nach_neustart();
  test_review_update_bestaetigung();
  test_review_sensor_eingefroren();
  test_review_kein_fehlalarm();
  test_review_testmodus_frist();
  test_review_speichern_wiederholen();
  test_review_empfangsfehler();
  test_review_zu_heiss();
  test_sprache_fr();
  test_konsole_einstellung();
  test_weitere_sprachen();
  test_alle_sprachen();
#if defined(E1_CJK)
  test_cjk();
#endif
  test_silent_watchdog();
  test_system_seiten();
  test_kalibrierung();
  test_startbild();
  test_einstellen_uebernehmen();
  test_sensor_nachholen();
  test_box_karte();
  test_pause_und_stopp();
  test_meldungen();
  test_grenzen_einstellen();
  test_system();
  test_voreinstellung_sprache_einheit();
  e1_kopflos_zeichnen();
  lv_mem_monitor_t mon;
  lv_mem_monitor(&mon);
  printf("  LVGL-Heap Spitze %u von %u Byte\n", (unsigned)mon.max_used, (unsigned)mon.total_size);
  PRUEFE(mon.max_used < mon.total_size * 9u / 10u);
  return pruefung_ende("test_ui");
}
