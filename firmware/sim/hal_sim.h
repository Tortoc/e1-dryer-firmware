/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef E1_HAL_SIM_H
#define E1_HAL_SIM_H

/* PC-Umsetzung von e1_hal.h: Ersatzkammern, simulierter SPI-Flash (nur der
 * Einstellungsbereich), Touch-Rohwerte, Zeit wird vom Aufrufer vorgerückt. */
#include <stdbool.h>
#include <stdint.h>

#include "e1/touch_kal.h"
#include "ersatzkammer.h"

#define E1_SIM_FLASH_BASIS 0x3F2000u
#define E1_SIM_SENSOR_WANDLUNG_MS 13u /* HDC1080, 14 Bit Temperatur + Feuchte */
#define E1_SIM_FLASH_GROESSE 0xE000u

typedef struct {
  uint32_t jetzt_ms;
  e1_ersatzkammer_t ersatz[2];
  bool box[2];
  bool sensor_defekt[2];
  bool sensor_fest[2];        /* liefert immer sensor_fest_roh (hängt fest) */
  uint8_t sensor_fest_roh[2][4];
  uint32_t sensor_lesungen[2]; /* für das Messrauschen beim Heizen */
  uint32_t sensor_ausgeloest_ms[2]; /* wie der HDC1080: NACK vor Wandlungsende */
  bool flash_defekt;          /* Schreiben/Löschen schlägt fehl */
  bool eigener_bootloader;    /* bleibt wie der Flash bei einem Neustart */
  bool bild_beschaedigt;      /* e1_hal_bild_pruefen meldet CRC falsch */
  uint16_t heizung[2];
  uint8_t luefter[2];
  uint32_t watchdog;
  uint8_t flash[E1_SIM_FLASH_GROESSE];
  bool touch_gedrueckt;
  uint16_t touch_x, touch_y; /* Rohwerte */
  e1_touch_kal_t kal;
  bool kal_gesetzt;
  bool kalibrierung_noetig;
  bool sonder[2]; /* PB10, PB13 */
  unsigned neustarts;
  bool licht; /* Hintergrundlicht */
  /* Serielle Konsole: Eingabe wird zeichenweise gelesen, Ausgabe angehängt
   * (Überlauf verwirft den Anfang nicht, sondern setzt aus_voll). */
  char konsole_ein[256];
  unsigned konsole_ein_pos;
  char konsole_aus[4096];
  unsigned konsole_aus_len;
  bool konsole_aus_voll;
  bool konsole_stdout; /* Ausgabe zusätzlich auf stdout (SDL-Simulator) */
} e1_sim_t;

extern e1_sim_t e1_sim;

/* Alles zurücksetzen; Flash optional behalten (Neustart des Geräts). */
void e1_sim_init(double t_start, bool flash_behalten);
/* Ersatzkammern um dt_ms mit den aktuellen Heizleistungen weiterrechnen. */
void e1_sim_physik(uint32_t dt_ms);
/* Touch-Rohwerte aus Bildschirmkoordinaten (absichtlich verdreht/gespiegelt). */
void e1_sim_touch(bool gedrueckt, int32_t x, int32_t y);
/* Text in die Konsoleneingabe stellen bzw. Ausgabe leeren. */
/* Eingabe für die Konsole; das Zeichen E1_SIM_KONSOLE_FEHLER steht für
 * einen Empfangsfehler (verlorene Zeichen). */
#define E1_SIM_KONSOLE_FEHLER '\x01'
void e1_sim_konsole_eingeben(const char *text);
void e1_sim_konsole_leeren(void);

#endif
