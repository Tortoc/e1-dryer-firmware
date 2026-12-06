/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef E1_SPRACHPAKET_H
#define E1_SPRACHPAKET_H

#include <stdbool.h>
#include <stdint.h>

/* Sprachdaten im externen Speicher. Adressen des Lesers sind Paketoffsets.
 * Prüfen vor jedem Laden; für die Ausgabe wird nur der Puffer des Aufrufers
 * verwendet. Die Zeiger sind gültig, bis dieser Puffer verändert wird. */
#define E1_SPRACHPAKET_MAX 20480u
#define E1_SPRACHPAKET_MAX_TEXTE 128u
#define E1_SPRACHPAKET_MAX_SPRACHEN 32u

typedef bool (*e1_sprachpaket_lesen_t)(void *ctx, uint32_t offset, uint8_t *ziel, uint32_t n);
typedef struct {
  e1_sprachpaket_lesen_t lesen;
  void *ctx;
  uint32_t laenge;
  uint16_t sprachen;
  uint32_t texte;
} e1_sprachpaket_t;

bool e1_sprachpaket_pruefen(e1_sprachpaket_t *p, e1_sprachpaket_lesen_t lesen, void *ctx,
                            uint32_t verfuegbar, uint16_t sprachen, uint32_t texte);
bool e1_sprachpaket_laden(const e1_sprachpaket_t *p, uint16_t sprache, uint8_t *puffer,
                          uint32_t puffer_groesse, const char **texte, uint32_t texte_anzahl);
#endif
