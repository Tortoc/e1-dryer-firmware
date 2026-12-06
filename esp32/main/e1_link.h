/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef E1_LINK_H
#define E1_LINK_H

/*
 * Verbindung zur E1-Firmware über UART: fragt alle 0,5 s den Status ab ("st")
 * und reicht Befehle durch. Eine Task besitzt die UART; Aufrufe aus Web und
 * MQTT werden über eine Warteschlange serialisiert.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "e1_protokoll.h"

typedef struct {
  bool verbunden;            /* letzte Statusabfrage < 6 s her */
  uint32_t alter_ms;         /* seit der letzten gültigen Statuszeile */
  e1_box_status_t box[E1_BOXEN];
  e1_geraet_t geraet;        /* Sprache, Einstellungen, Vorgaben (sprache "" = unbekannt) */
} e1_link_status_t;

void e1_link_start(void);
void e1_link_status(e1_link_status_t *s);

/* Führt einen nach e1_protokoll_befehl gebauten Befehl aus (wartet bis
 * ~2 s). true = "ok"; sonst steht der Grund in grund. */
bool e1_link_befehl(const char *zeile, char *grund, size_t n);

/* Beliebige Konsolenzeile (nur intern, z. B. "version", "neustart"): true,
 * wenn eine Zeile mit dem Anfang erwartet kommt (steht dann in antwort);
 * "Fehler: …" oder Zeitablauf → false. */
bool e1_link_anfrage(const char *zeile, const char *erwartet, char *antwort, size_t n);

/* Ereigniszeilen der E1-Firmware (@E…) an diese Funktion melden (aus der
 * Link-Task heraus; kurz halten, nicht blockieren). */
typedef void (*e1_link_ereignis_t)(unsigned box, const char *art, int fehler);
void e1_link_ereignisse_an(e1_link_ereignis_t f);

/* UART für den ROM-Bootloader überlassen (e1_stm32): Statusabfragen ruhen,
 * Befehle werden mit „Firmware-Update läuft“ abgelehnt. */
#define E1_LINK_UART 1 /* UART_NUM_1 */
void e1_link_uart_nehmen(void);

/* Diagnose: letzte Bytes der Konsolenleitung als Text (gesendete Zeilen mit
 * ">> ", Steuerzeichen als \xNN). Gibt die Länge zurück. */
size_t e1_link_roh(char *aus, size_t n);
void e1_link_uart_geben(void);

#endif
