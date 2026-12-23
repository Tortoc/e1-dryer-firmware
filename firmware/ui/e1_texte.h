/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef E1_TEXTE_H
#define E1_TEXTE_H

#include <stdbool.h>
#include "e1/sprachspeicher.h"

typedef enum {
  E1_SPRACHE_DE = 0, E1_SPRACHE_EN, E1_SPRACHE_FR,
  E1_SPRACHE_ES, E1_SPRACHE_IT, E1_SPRACHE_PT,
  E1_SPRACHE_TR, E1_SPRACHE_CS, E1_SPRACHE_PL,
  E1_SPRACHE_UK, E1_SPRACHE_EL,
  /* Nur in der vollen Variante (E1_CJK, Schriften im internen Flash): */
  E1_SPRACHE_ZH, E1_SPRACHE_JA, E1_SPRACHE_KO,
  E1_SPRACHEN
} e1_sprache_t;

/* Das externe SPI-Sprachpaket enthält nur die Sprachen bis einschließlich
 * Griechisch (Format unverändert); CJK gibt es nur intern. */
#define E1_SPRACHEN_PAKET (E1_SPRACHE_EL + 1)

typedef enum {
  T_BOX = 0,
  T_BEREIT,
  T_TROCKNET,
  T_PAUSIERT,
  T_FERTIG,
  T_FEHLER,
  T_IST,
  T_SOLL,
  T_FEUCHTE,
  T_RESTZEIT,
  T_TEMPERATUR,
  T_DAUER,
  T_EIGENE_WERTE,
  T_WLAN,
  T_SYSTEM,
  T_SPRACHE,
  T_EINHEIT,
  T_INFO,
  T_BOX_ERKENNUNG,
  T_EIN,
  T_AUS,
  T_STARTEN,
  T_UEBERNEHMEN,
  T_UEBERNEHMEN_NICHT,
  T_LIZENZ,
  T_OK,
  T_JA,
  T_NEIN,
  T_QUITTIEREN,
  T_KEINE_BOX_GEWAEHLT,
  T_START_NICHT_MOEGLICH,
  T_GRUND_KEINE_BOX,
  T_GRUND_SENSOR,
  T_GRUND_ZUSTAND,
  T_GRUND_PARAMETER,
  T_STOPP_FRAGE,
  T_START_FRAGE,
  T_PAUSE_FRAGE,
  T_BEIDE,
  T_TROCKNUNG_FERTIG,
  T_TROCKNUNG_FERTIG_TEXT,
  T_NICHT_ERKANNT,
  T_HEIZUNG_DEAKTIVIERT,
  T_FEHLER_SENSOR,
  T_FEHLER_UEBERTEMPERATUR,
  T_FEHLER_HEIZUNG,
  T_FEHLER_TEXT,
  T_KEINE_MESSUNG,
  T_KEINE_BOX,
  T_DISPLAY_AUS,
  T_NIE,
  T_SILENT,
  T_KALIBRIEREN,
  T_KAL_ANLEITUNG,
  T_KAL_FEHLER,
  T_KAL_OK,
  T_DIAGNOSE,
  T_DIAG_GESPERRT,
  T_UPDATE,
  T_UPDATE_TEXT, /* mit %s = Name der Update-Datei (kein printf, s. e1_ui.c) */
  T_NEUSTART,
  T_ABBRECHEN,
  T_UPDATE_GESPERRT,
  T_TEMP_SCHRITT,
  T_ZEIT_SCHRITT,
  T_TEMP_ZEIT, /* Systemseite 1: Einstellen-Fenster einer Box öffnen */
  T_TEXTE
} e1_text_t;

const char *e1_text(e1_sprache_t sprache, e1_text_t id);
/* Das Paket muss für die gesamte Dauer der Verwendung gültig bleiben. */
void e1_texte_paket_setzen(const e1_sprachpaket_t *paket);
bool e1_texte_sprache_verfuegbar(e1_sprache_t sprache);
/* ISO-639-1-Kürzel ("de", "en", …) für Konsole und WLAN-Modul. */
const char *e1_sprache_kuerzel(e1_sprache_t sprache);
bool e1_sprache_aus_kuerzel(const char *kuerzel, e1_sprache_t *sprache);
bool e1_texte_installation_abschliessen(e1_sprachspeicher_t *speicher);

#endif
