/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef E1_EINSTELLUNGEN_H
#define E1_EINSTELLUNGEN_H

#include <stdbool.h>
#include <stdint.h>

#include "e1/touch_kal.h"

/*
 * Dauerhaft gespeicherte Einstellungen. Gespeichert wird ein festes
 * Byteformat (e1_einstellungen_packen), nicht das C-Struct, damit Compiler
 * und Füllbytes keine Rolle spielen. Ungültige Felder ersetzt
 * e1_einstellungen_pruefen durch Standardwerte (wie die Prüfroutine des
 * Originals).
 */
#define E1_EINST_KAMMERN 2u
#define E1_EINST_FORMAT 1u
#define E1_EINST_GROESSE 64u
#define E1_EINST_SPRACHEN 14u
/* Display aus nach … Minuten ohne Berührung (0 = nie) */
#define E1_EINST_DISPLAY_AUS_STUFEN 5u
extern const uint8_t e1_einst_display_aus_min[E1_EINST_DISPLAY_AUS_STUFEN];

typedef struct {
  int32_t soll_c100;
  uint32_t dauer_min;
} e1_vorgabe_t;

typedef struct {
  uint8_t sprache;          /* Sprachindex, siehe ui/e1_texte.h */
  bool fahrenheit;          /* Standard: Celsius */
  bool box_erkennung;       /* Standard: ein */
  bool silent;              /* Lüfter 70 % statt 100 % */
  uint8_t display_aus_min;  /* Standard: 0 = nie; sonst e1_einst_display_aus_min */
  /* −/+ der Solltemperatur: 1 = fein (1 °C bzw. 5 °F bei Anzeige in °F),
   * 5 = grob (5 °C bzw. 10 °F, Standard) */
  uint8_t temp_schritt_c;
  uint8_t zeit_schritt_min; /* −/+ der Minuten: 10 oder 30 min (Standard) */
  e1_vorgabe_t vorgabe[E1_EINST_KAMMERN];
  bool touch_kalibriert;
  e1_touch_kal_t touch;
} e1_einstellungen_t;

void e1_einstellungen_standard(e1_einstellungen_t *e);
/* Ersetzt ungültige Felder; true, wenn alles gültig war. */
bool e1_einstellungen_pruefen(e1_einstellungen_t *e);
void e1_einstellungen_packen(const e1_einstellungen_t *e, uint8_t puffer[E1_EINST_GROESSE]);
/* false bei falschem Format; e bleibt dann unverändert. */
bool e1_einstellungen_entpacken(e1_einstellungen_t *e, const uint8_t puffer[E1_EINST_GROESSE]);
bool e1_einstellungen_gleich(const e1_einstellungen_t *a, const e1_einstellungen_t *b);

#endif
