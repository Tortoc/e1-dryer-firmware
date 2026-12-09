/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * Erzeugt Bildschirmfotos der Oberfläche (PPM) ohne Fenster.
 * Aufruf: e1_bildschirmfotos ZIELORDNER [en]
 * Mit „en“ zeigt die Oberfläche Englisch statt Deutsch (z. B. fürs Wiki).
 */
#include <stdio.h>
#include <string.h>

#include "kopflos.h"
#include "szenario.h"

static e1_szenario_t s;

static int foto(const char *ordner, const char *name) {
  char pfad[512];
  e1_ui_aktualisieren(&s.app.ui);
  e1_kopflos_zeit(50);
  e1_kopflos_zeichnen();
  snprintf(pfad, sizeof pfad, "%s/%s.ppm", ordner, name);
  if (e1_kopflos_ppm(pfad) != 0) {
    fprintf(stderr, "kann %s nicht schreiben\n", pfad);
    return 1;
  }
  printf("%s\n", pfad);
  return 0;
}

int main(int argc, char **argv) {
  if (argc < 2 || argc > 3 || (argc == 3 && strcmp(argv[2], "en") != 0)) {
    fprintf(stderr, "Aufruf: %s ZIELORDNER [en]\n", argv[0]);
    return 2;
  }
  const char *o = argv[1];
  const e1_sprache_t grund = argc == 3 ? E1_SPRACHE_EN : E1_SPRACHE_DE;
  int fehler = 0;
  e1_kopflos_init();
  e1_szenario_init(&s, 22.4, E1_VERSION);
  e1_ui_sprache_setzen(&s.app.ui, grund);
  e1_ui_startbild_zeigen(&s.app.ui, 2000);
  fehler |= foto(o, "00_startbild");
  e1_kopflos_zeit(2000);
  fehler |= foto(o, "01_start_bereit");

  (void)e1_kammer_starten(&s.app.kammer[0], 6000, 240);
  s.app.ui.vorgabe[0].soll_c100 = 6000;
  e1_szenario_laufen(&s, 40u * 60000u);
  fehler |= foto(o, "02_start_trocknet");
  /* Box 1 kurz angetippt: ausgewählt (Start/Pause/Stopp wirken direkt) */
  lv_obj_send_event(s.app.ui.tab[0], LV_EVENT_CLICKED, NULL);
  fehler |= foto(o, "24_start_auswahl");
  lv_obj_send_event(s.app.ui.tab[0], LV_EVENT_CLICKED, NULL);
  /* Stopp-Dialog: Box 1 läuft, Box 2 nicht */
  lv_obj_send_event(s.app.ui.knopf_stopp, LV_EVENT_CLICKED, NULL);
  e1_kopflos_zeit(1);
  fehler |= foto(o, "13_dialog_stopp");
  lv_obj_send_event(s.app.ui.dialog_knopf[0], LV_EVENT_CLICKED, NULL); /* Abbrechen */
  e1_kopflos_zeit(1);

  s.app.ui.box = 1;
  e1_sim.box[1] = false;
  e1_szenario_laufen(&s, 1000);
  fehler |= foto(o, "03_start_box2_fehlt");
  s.app.ui.box = 0;
  e1_sim.box[1] = true;

  e1_ui_seite_zeigen(&s.app.ui, E1_SEITE_START);
  e1_ui_einstellen_oeffnen(&s.app.ui, 0);
  fehler |= foto(o, "04_einstellen");
  /* Wert geändert: Voreinstellung zeigt „Benutzerdefiniert“ */
  lv_obj_send_event(s.app.ui.minus[0], LV_EVENT_SHORT_CLICKED, NULL);
  fehler |= foto(o, "23_einstellen_eigene");
  lv_obj_send_event(s.app.ui.plus[0], LV_EVENT_SHORT_CLICKED, NULL);
  /* Tastenfeld: Temperatur antippen (alter Wert grau), dann 6 eingeben */
  lv_obj_send_event(s.app.ui.wert[0], LV_EVENT_CLICKED, NULL);
  e1_kopflos_zeit(1);
  fehler |= foto(o, "19_tastenfeld");
  lv_obj_send_event(s.app.ui.tf_ziffer[6], LV_EVENT_CLICKED, NULL);
  fehler |= foto(o, "20_tastenfeld_eingabe");
  lv_obj_send_event(s.app.ui.tf_abbrechen, LV_EVENT_CLICKED, NULL);
  e1_kopflos_zeit(1);
  lv_obj_send_event(s.app.ui.wert[1], LV_EVENT_CLICKED, NULL); /* Dauer als h:mm */
  e1_kopflos_zeit(1);
  lv_obj_send_event(s.app.ui.tf_ziffer[4], LV_EVENT_CLICKED, NULL);
  lv_obj_send_event(s.app.ui.tf_ziffer[3], LV_EVENT_CLICKED, NULL);
  lv_obj_send_event(s.app.ui.tf_ziffer[0], LV_EVENT_CLICKED, NULL);
  fehler |= foto(o, "21_tastenfeld_dauer");
  lv_obj_send_event(s.app.ui.tf_abbrechen, LV_EVENT_CLICKED, NULL);
  e1_kopflos_zeit(1);
  e1_ui_seite_zeigen(&s.app.ui, E1_SEITE_START);
  lv_obj_send_event(lv_obj_get_child(lv_obj_get_child(lv_obj_get_child(s.app.ui.einstellen_ebene, 0), 0), 1),
                    LV_EVENT_CLICKED, NULL); /* ✕ */
  e1_kopflos_zeit(1);
  s.app.ui.system_seite = 0;
  e1_ui_seite_zeigen(&s.app.ui, E1_SEITE_SYSTEM);
  fehler |= foto(o, "06_system_1");
  s.app.ui.system_seite = 1;
  e1_ui_seite_zeigen(&s.app.ui, E1_SEITE_SYSTEM);
  fehler |= foto(o, "06_system_2");
  e1_ui_wlan_setzen(&s.app.ui, "192.168.1.23", false); /* Beispieladresse */
  s.app.ui.system_seite = 2;
  e1_ui_seite_zeigen(&s.app.ui, E1_SEITE_SYSTEM);
  fehler |= foto(o, "06_system_3");
  e1_ui_seite_zeigen(&s.app.ui, E1_SEITE_DIAGNOSE);
  e1_szenario_laufen(&s, 400);
  fehler |= foto(o, "12_diagnose");
  e1_ui_seite_zeigen(&s.app.ui, E1_SEITE_SYSTEM);
  e1_ui_kalibrierung_starten(&s.app.ui);
  fehler |= foto(o, "11_kalibrierung");
  e1_ui_seite_zeigen(&s.app.ui, E1_SEITE_SYSTEM); /* baut nicht neu: Ebene entfernen */
  e1_ui_sprache_setzen(&s.app.ui, grund);

  e1_ui_seite_zeigen(&s.app.ui, E1_SEITE_START);
  e1_sim.sensor_defekt[0] = true;
  e1_szenario_laufen(&s, 6000);
  fehler |= foto(o, "07_dialog_sensorfehler");
  e1_sim.sensor_defekt[0] = false;
  e1_szenario_laufen(&s, 200);
  lv_obj_send_event(s.app.ui.dialog_knopf[0], LV_EVENT_CLICKED, NULL); /* Quittieren */
  e1_kopflos_zeit(1);
  e1_szenario_laufen(&s, 200);
  e1_ui_aktualisieren(&s.app.ui);

  (void)e1_kammer_starten(&s.app.kammer[1], 5000, 1);
  e1_szenario_laufen(&s, 200);
  e1_ui_aktualisieren(&s.app.ui);
  e1_szenario_laufen(&s, 61000);
  fehler |= foto(o, "08_dialog_fertig");

  lv_obj_send_event(s.app.ui.dialog_knopf[0], LV_EVENT_CLICKED, NULL); /* OK */
  e1_kopflos_zeit(1);

  /* Box 1 während des Laufs abgenommen */
  (void)e1_kammer_starten(&s.app.kammer[0], 6000, 240);
  e1_szenario_laufen(&s, 200);
  e1_ui_aktualisieren(&s.app.ui);
  e1_sim.box[0] = false;
  e1_szenario_laufen(&s, 200);
  fehler |= foto(o, "10_dialog_box_nicht_erkannt");
  lv_obj_send_event(s.app.ui.dialog_knopf[0], LV_EVENT_CLICKED, NULL);
  e1_kopflos_zeit(1);
  e1_sim.box[0] = true;
  e1_szenario_laufen(&s, 200);
  s.app.ui.box = 0;
  e1_ui_sprache_setzen(&s.app.ui, E1_SPRACHE_EN);
  e1_ui_fahrenheit_setzen(&s.app.ui, true);
  fehler |= foto(o, "09_start_englisch_fahrenheit");
  s.app.ui.system_seite = 0;
  e1_ui_seite_zeigen(&s.app.ui, E1_SEITE_SYSTEM);
  fehler |= foto(o, "22_system_fahrenheit");
  e1_ui_seite_zeigen(&s.app.ui, E1_SEITE_START);

  e1_ui_sprache_setzen(&s.app.ui, E1_SPRACHE_FR);
  e1_ui_fahrenheit_setzen(&s.app.ui, false);
  fehler |= foto(o, "15_start_franzosisch");
  s.app.ui.system_seite = 1;
  e1_ui_seite_zeigen(&s.app.ui, E1_SEITE_SYSTEM);
  fehler |= foto(o, "16_system_franzosisch");
  lv_obj_send_event(s.app.ui.sprache_auswahl, LV_EVENT_CLICKED, NULL);
  e1_kopflos_zeit(1);
  fehler |= foto(o, "17_sprachauswahl");
  while (!lv_obj_has_state(s.app.ui.sprache_vor, LV_STATE_DISABLED)) {
    lv_obj_send_event(s.app.ui.sprache_vor, LV_EVENT_CLICKED, NULL);
    e1_kopflos_zeit(1);
  }
  fehler |= foto(o, "18_sprachauswahl_letzte_seite");
  lv_obj_send_event(s.app.ui.dialog_knopf[0], LV_EVENT_CLICKED, NULL);
  e1_kopflos_zeit(1);
  for (unsigned sprache = E1_SPRACHE_ES; sprache < E1_SPRACHEN; ++sprache) {
    char name[48];
    e1_ui_sprache_setzen(&s.app.ui, (e1_sprache_t)sprache);
    e1_ui_seite_zeigen(&s.app.ui, E1_SEITE_START);
    snprintf(name, sizeof name, "sprache_%u_start", sprache);
    fehler |= foto(o, name);
    e1_ui_einstellen_oeffnen(&s.app.ui, 0);
    snprintf(name, sizeof name, "sprache_%u_einstellen", sprache);
    fehler |= foto(o, name);
    s.app.ui.einstellen_offen = false;
    e1_ui_sprache_setzen(&s.app.ui, (e1_sprache_t)sprache);
    s.app.ui.system_seite = 0;
    e1_ui_seite_zeigen(&s.app.ui, E1_SEITE_SYSTEM);
    snprintf(name, sizeof name, "sprache_%u_system", sprache);
    fehler |= foto(o, name);
    s.app.ui.system_seite = 1;
    e1_ui_seite_zeigen(&s.app.ui, E1_SEITE_SYSTEM);
    snprintf(name, sizeof name, "sprache_%u_system2", sprache);
    fehler |= foto(o, name);
    s.app.ui.system_seite = 2;
    e1_ui_seite_zeigen(&s.app.ui, E1_SEITE_SYSTEM);
    snprintf(name, sizeof name, "sprache_%u_system3", sprache);
    fehler |= foto(o, name);
    lv_obj_send_event(s.app.ui.knopf_update, LV_EVENT_CLICKED, NULL);
    e1_kopflos_zeit(1);
    snprintf(name, sizeof name, "sprache_%u_update", sprache);
    fehler |= foto(o, name);
    lv_obj_send_event(s.app.ui.dialog_knopf[0], LV_EVENT_CLICKED, NULL);
    e1_kopflos_zeit(1);
    s.app.kammer[0].zustand = E1_KAMMER_FEHLER;
    s.app.kammer[0].fehler = E1_FEHLER_UEBERTEMPERATUR;
    e1_ui_aktualisieren(&s.app.ui);
    snprintf(name, sizeof name, "sprache_%u_fehler", sprache);
    fehler |= foto(o, name);
    lv_obj_send_event(s.app.ui.dialog_knopf[0], LV_EVENT_CLICKED, NULL);
    e1_kopflos_zeit(1);
  }

  lv_mem_monitor_t mon;
  lv_mem_monitor(&mon);
  printf("LVGL-Heap: %u von %u Byte belegt (Spitze %u)\n", (unsigned)(mon.total_size - mon.free_size),
         (unsigned)mon.total_size, (unsigned)mon.max_used);
  return fehler;
}
