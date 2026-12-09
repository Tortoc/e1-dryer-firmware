/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef E1_KONSOLE_H
#define E1_KONSOLE_H

/*
 * Serielle Konsole (Debug-Header TX/RX, 115200 8N1) für den Gerätetest ohne
 * funktionierendes Display bzw. ohne Touch. Zeilenbefehle, Echo, Rücktaste.
 *
 * Start/Pause/Stopp mit denselben Prüfungen wie am Display (für das
 * WLAN-Modul). Zustandswechsel meldet die Konsole von selbst als
 * Ereigniszeile: „@E1 start“, „@E1 fertig“, „@E1 fehler f=<Code>“,
 * „@E1 box“ (Lauf durch Abnehmen der Box beendet) – nie mitten in eine
 * gerade empfangene Eingabezeile. Der
 * Testmodus („test an“) sperrt die Heizung wie die Diagnose-Seite und
 * erlaubt die Ausgänge PB10/PB12/PB13/PB14 zu schalten; er ist nur ohne
 * laufende Trocknung möglich, endet beim Start einer Trocknung und nach
 * E1_KONSOLE_TEST_MS ohne Testbefehl („test“, „ausgang“); Statusabfragen
 * verlängern ihn nicht.
 *
 * Meldet die HAL einen Empfangsfehler (E1_HAL_KONSOLE_FEHLER), wird die
 * betroffene Zeile mit „Fehler: Empfangsfehler“ verworfen.
 */
#include <stdint.h>

#include "e1_app.h"

#define E1_KONSOLE_TEST_MS (5u * 60u * 1000u)
/* Adresse des WLAN-Moduls gilt so lange ohne neue Meldung („wlan …“, alle 10 s) */
#define E1_KONSOLE_WLAN_MS (60u * 1000u)

/* Ein empfangenes Zeichen verarbeiten (ruft die Anwendung selbst auf). */
void e1_konsole_zeichen(e1_app_t *a, char c, uint32_t jetzt);
/* Empfangsfehler der HAL: laufende Zeile bis zum Zeilenende verwerfen. */
void e1_konsole_empfangsfehler(e1_app_t *a);
/* Eine vollständige Befehlszeile ausführen. */
void e1_konsole_befehl(e1_app_t *a, const char *zeile, uint32_t jetzt);
/* Im Regelzyklus: Testmodus beenden, wenn eine Trocknung läuft oder die
 * Zeit abgelaufen ist. */
void e1_konsole_zyklus(e1_app_t *a, uint32_t jetzt);

#endif
