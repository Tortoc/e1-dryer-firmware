/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef E1_KAMMER_H
#define E1_KAMMER_H

#include <stdbool.h>
#include <stdint.h>

#include "e1/einheiten.h"
#include "e1/regler.h"
#include "e1/schutz.h"

/*
 * Ablaufsteuerung einer Trockenkammer (Box). Rein logisch: Eingänge kommen
 * als Werte herein, Ausgänge gehen als Werte heraus; kein Hardwarezugriff.
 *
 * Die Anwendung ruft e1_kammer_zyklus() periodisch auf (z. B. alle 100 ms) und
 * zusätzlich direkt nach jedem Befehl, damit z. B. Pause die Heizung sofort
 * abschaltet.
 *
 * Wird die Box während eines Laufs (Trocknen oder Pause) abgenommen, endet
 * der Lauf (Zustand Bereit, abbruch_durch_box gesetzt). Die Box-Erkennung
 * lässt sich abschalten; dann gilt die Box immer als vorhanden.
 *
 * Grenzen: Soll 35–80 °C (80 °C wie der Sollwert-Setzer des Originals,
 * 35 °C Nutzerentscheidung 2026-11-18), Dauer 1 min bis 99 h 59 min. Alle
 * Eingabewege (Display, Konsole/WLAN, gespeicherte Einstellungen) prüfen
 * gegen diese Konstanten; e1_kammer_starten lehnt alles andere ab.
 */
#define E1_SOLL_MIN_C100 3500
#define E1_SOLL_MAX_C100 8000
#define E1_DAUER_MAX_MIN (99u * 60u + 59u)
/* Nachlauf-Lüfter: Abstand der Wiedereinschalt- zur Abschaltgrenze */
#define E1_LUEFTER_HYSTERESE_C100 200

typedef enum {
  E1_KAMMER_BEREIT = 0,
  E1_KAMMER_TROCKNEN,
  E1_KAMMER_PAUSE,
  E1_KAMMER_FERTIG,
  E1_KAMMER_FEHLER /* verriegelt, nur durch e1_kammer_quittieren() */
} e1_kammer_zustand_t;

typedef enum {
  E1_ERG_OK = 0,
  E1_ERG_ZUSTAND,   /* Befehl im aktuellen Zustand nicht erlaubt */
  E1_ERG_PARAMETER, /* Sollwert oder Dauer außerhalb der Grenzen */
  E1_ERG_KEINE_BOX, /* Box nicht auf dem Sockel */
  E1_ERG_SENSOR     /* keine gültige Messung */
} e1_ergebnis_t;

typedef struct {
  e1_regler_param_t regler;
  e1_schutz_param_t schutz;
  /* Lüfter läuft nach Heizende mindestens luefter_nachlauf_ms weiter
   * (Nutzerwunsch ca. 1 min) und darüber hinaus, bis es nicht mehr wärmer
   * als luefter_nachlauf_c100 ist (40 °C; 35 °C am Gerät verworfen); neu
   * anlaufen erst ab E1_LUEFTER_HYSTERESE_C100 darüber. Im Nachlauf
   * gedrosselt (luefter_leise). */
  int32_t luefter_nachlauf_c100;
  uint32_t luefter_nachlauf_ms;
  /* Sollwert-Rampe (Nutzerwunsch 2026-11-17, Filament schonen): Der
   * wirksame Sollwert steigt ab der Kammertemperatur beim Start höchstens
   * so schnell. 0 = keine Rampe. */
  int32_t rampe_c100_pro_min;
} e1_kammer_param_t;

typedef struct {
  bool messung_gueltig;
  int32_t ist_c100;
  bool box_vorhanden;
  /* Messwert über dem Plausibilitätsbereich (E1_SENSOR_ZU_HEISS): führt in
   * jedem Zustand zum Fehler Übertemperatur. */
  bool zu_heiss;
} e1_eingaenge_t;

typedef struct {
  uint16_t heizung_promille;
  bool luefter_ein;
  /* Lüfter nur zum Nachkühlen an (nicht Trocknung/Fehler): gedrosselt */
  bool luefter_leise;
} e1_ausgaenge_t;

typedef struct {
  e1_kammer_param_t param;
  e1_kammer_zustand_t zustand;
  e1_fehler_t fehler;
  int32_t soll_c100;
  uint32_t rest_ms;
  /* true, wenn der letzte Lauf durch Abnehmen der Box beendet wurde. */
  bool abbruch_durch_box;
  /* Box-Erkennung aktiv (Standard). Aus: Box gilt immer als vorhanden. */
  bool box_erkennung;
  /* Stand des letzten Zyklus */
  uint32_t letzter_zyklus_ms;
  uint16_t leistung_promille;
  uint32_t nachlauf_rest_ms; /* Lüfter-Nachlauf nach Trocknungsende */
  bool kuehlen;              /* Kammer warm: Nachlauf bis luefter_nachlauf_c100 */
  int32_t rampe_m100;        /* wirksamer Sollwert in 1/100 000 °C */
  int32_t letzte_ist_c100;   /* letzte gültige Messung */
  bool box_vorhanden; /* wirksam, d. h. nach Box-Erkennung */
  bool messung_gueltig;
  e1_regler_t regler;
  e1_schutz_t schutz;
} e1_kammer_t;

/* Vorläufige Standardwerte, am Gerät zu überprüfen. */
void e1_kammer_param_standard(e1_kammer_param_t *param);

void e1_kammer_init(e1_kammer_t *k, const e1_kammer_param_t *param,
                    uint32_t jetzt_ms);
e1_ausgaenge_t e1_kammer_zyklus(e1_kammer_t *k, uint32_t jetzt_ms,
                                const e1_eingaenge_t *ein);

e1_ergebnis_t e1_kammer_starten(e1_kammer_t *k, int32_t soll_c100,
                                uint32_t dauer_min);
/* Laufenden oder pausierten Lauf ändern: neuer Sollwert, dauer_min wird die
 * neue Restzeit ab jetzt. */
e1_ergebnis_t e1_kammer_aendern(e1_kammer_t *k, int32_t soll_c100,
                                uint32_t dauer_min);
e1_ergebnis_t e1_kammer_pausieren(e1_kammer_t *k);
e1_ergebnis_t e1_kammer_fortsetzen(e1_kammer_t *k);
e1_ergebnis_t e1_kammer_stoppen(e1_kammer_t *k);
e1_ergebnis_t e1_kammer_quittieren(e1_kammer_t *k);
void e1_kammer_box_erkennung_setzen(e1_kammer_t *k, bool aktiv);

#endif
