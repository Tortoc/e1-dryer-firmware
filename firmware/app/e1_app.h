/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef E1_APP_H
#define E1_APP_H

/*
 * Anwendung: verbindet Kern (Kammern, Schutz, Einstellungen),
 * Oberfläche und Hardware (e1_hal.h). Hardwareunabhängig; läuft unverändert
 * im Simulator und auf dem Gerät.
 *
 * Zyklus alle 100 ms: Sensoren abholen und neu auslösen, Kammerzyklus,
 * Ausgänge setzen, Watchdog. Alle 200 ms: Oberfläche und
 * Einstellungen (gespeichert 3 s nach der letzten Änderung).
 */
#include <stdbool.h>
#include <stdint.h>

#include "e1/einstellungen.h"
#include "e1/kammer.h"
#include "e1/sensor.h"
#include "e1/speicher.h"
#include "e1/sprachspeicher.h"
#include "e1_ui.h"

#define E1_APP_ZYKLUS_MS 100u
#define E1_APP_UI_MS 200u
/* Wandlungszeit des Sensors (HDC1080: Temperatur + Feuchte je 14 Bit
 * ~13 ms). Früher abgeholt antwortet er mit NACK. */
#define E1_APP_SENSOR_WANDLUNG_MS 20u
#define E1_APP_SPEICHERN_NACH_MS 3000u
/* Fehlgeschlagenes Sichern: so oft im Abstand von
 * E1_APP_SPEICHERN_WIEDERHOLEN_MS wiederholen, danach erst bei der nächsten
 * Änderung (Flash schonen). */
#define E1_APP_SPEICHERN_VERSUCHE 3u
#define E1_APP_SPEICHERN_WIEDERHOLEN_MS 60000u
/* Kühlkörper-Lüfter (PB13) läuft nach dem letzten Heiz-/Trocknungsbedarf
 * noch so lange nach. */
#define E1_APP_KUEHLER_NACHLAUF_MS 300000u
/* Kammerlüfter im Nachlauf (nach Trocknung, Pause, Box-Abbruch) gedrosselt
 * und leiser (Nutzerwunsch 2026-12-06); am Gerät prüfen, ob er sicher anläuft. */
#define E1_APP_LUEFTER_LEISE_PROZENT 50u
/* Einstellungen: letzte zwei 4-KiB-Sektoren des 4-MiB-SPI-Flashs (außerhalb
 * von Chitu-Ressourcen 0..0x3EFFFF und Chitu-Einstellungen bei 0x3F0000). */
#define E1_APP_EINST_ADRESSE 0x3FE000u
#define E1_APP_SPRACHEN_ADRESSE 0x3F2000u
/* Serielle Konsole: max. Zeilenlänge, Zeichen je Hauptschleifendurchlauf */
#define E1_KONSOLE_ZEILE 64u
#define E1_KONSOLE_ZEICHEN_JE_SCHRITT 32u

typedef struct {
  e1_kammer_t kammer[E1_UI_KAMMERN];
  e1_ui_messung_t messung[E1_UI_KAMMERN];
  uint8_t sensor_fehler[E1_UI_KAMMERN];
  uint8_t roh[E1_UI_KAMMERN][4]; /* letzte Sensor-Rohbytes (Diagnose) */
  bool roh_ok[E1_UI_KAMMERN];
  uint32_t sensor_ausgeloest_ms[E1_UI_KAMMERN];
  bool zu_heiss[E1_UI_KAMMERN];    /* Messwert über dem plausiblen Bereich */
  bool eingefroren[E1_UI_KAMMERN]; /* Rohwerte hängen fest (Heizbetrieb) */
  e1_sensor_wache_t wache[E1_UI_KAMMERN];
  e1_einstellungen_t einst;
  e1_speicher_t speicher;
  e1_sprachspeicher_t sprachspeicher;
  bool einst_geladen;
  bool einst_offen;
  uint16_t speicher_fehler; /* fehlgeschlagene Sicherungen (Diagnose) */
  uint8_t speicher_versuche; /* Fehlversuche für den aktuellen Stand */
  uint32_t einst_geaendert_ms;
  uint32_t letzter_zyklus_ms;
  uint32_t letzte_ui_ms;
  uint32_t zyklen;
  /* zuletzt ausgegeben (Konsole, Diagnose) */
  uint16_t heizung_ist[E1_UI_KAMMERN];
  uint8_t luefter_ist[E1_UI_KAMMERN];
  bool kuehler_ist;          /* Kühlkörper-Lüfter PB13 */
  bool kuehler_nachlauf;
  uint32_t kuehler_bis_ms;
  /* Serielle Konsole (e1_konsole.c) */
  char konsole_zeile[E1_KONSOLE_ZEILE];
  uint8_t konsole_laenge;
  bool konsole_ueberlauf;
  bool konsole_empfangsfehler; /* Zeichen verloren: Zeile verwerfen */
  bool konsole_cr;
  uint8_t konsole_gemeldet[E1_UI_KAMMERN]; /* zuletzt gemeldeter Zustand (@E) */
  bool testmodus; /* Heizung gesperrt, Ausgänge per Konsole */
  uint32_t testmodus_ms;
  bool wlan_bekannt; /* WLAN-Modul hat seine Adresse gemeldet („wlan …“) */
  uint32_t wlan_ms;  /* letzte Meldung */
  /* Display-Abschaltung */
  bool display_dunkel;
  e1_dialog_t letzter_dialog;
  uint32_t bedient_ms;     /* letzte Bedienung (Anwendungszeit) */
  uint32_t lv_inaktiv_ms;  /* letzter Wert von lv_display_get_inactive_time */
  e1_ui_t ui;
} e1_app_t;

/* LVGL und das Display müssen bereits eingerichtet sein. */
void e1_app_init(e1_app_t *a, const char *version);
/* So oft wie möglich aufrufen (Hauptschleife). */
void e1_app_schritt(e1_app_t *a);

#endif
