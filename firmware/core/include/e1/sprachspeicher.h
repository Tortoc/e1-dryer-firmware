/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef E1_SPRACHSPEICHER_H
#define E1_SPRACHSPEICHER_H

#include <stdbool.h>
#include <stdint.h>
#include "e1/sprachpaket.h"

/* Zwei 24-KiB-Plätze. Unbekannte Daten werden niemals gelöscht: ein neuer
 * Schreibvorgang benötigt einen vollständig leeren Platz.
 * Der Commit wird erst nach Prüfung des kompletten Pakets geschrieben. */
#define E1_SPRACHSPEICHER_SLOT 0x6000u
#define E1_SPRACHSPEICHER_KOPF 16u

typedef bool (*e1_sprachspeicher_lesen_t)(void *, uint32_t, uint8_t *, uint32_t);
typedef bool (*e1_sprachspeicher_schreiben_t)(void *, uint32_t, const uint8_t *, uint32_t);
typedef bool (*e1_sprachspeicher_loeschen_t)(void *, uint32_t);

typedef struct {
  e1_sprachspeicher_lesen_t lesen;
  e1_sprachspeicher_schreiben_t schreiben;
  void *ctx;
  uint32_t basis;
} e1_sprachspeicher_slot_t;

typedef struct {
  e1_sprachspeicher_slot_t slot[2];
  e1_sprachpaket_t paket;
  int8_t aktiv;
  int8_t ziel;
  int8_t raeum_ziel;
  uint8_t raeum_rest;
  uint32_t folge;
  uint32_t schreibpos;
  uint32_t schreiblaenge;
  uint16_t sprachen;
  uint32_t texte;
} e1_sprachspeicher_t;

bool e1_sprachspeicher_init(e1_sprachspeicher_t *s, e1_sprachspeicher_lesen_t lesen,
                            e1_sprachspeicher_schreiben_t schreiben, void *ctx, uint32_t basis,
                            uint16_t sprachen, uint32_t texte);
bool e1_sprachspeicher_beginnen(e1_sprachspeicher_t *s, uint32_t laenge);
bool e1_sprachspeicher_schreiben(e1_sprachspeicher_t *s, const uint8_t *daten, uint32_t n);
bool e1_sprachspeicher_abschliessen(e1_sprachspeicher_t *s, uint8_t *puffer, uint32_t groesse,
                                    const char **texte, uint32_t texte_anzahl);
void e1_sprachspeicher_abbrechen(e1_sprachspeicher_t *s);
/* Nur ein erkannter, inaktiver E1-Platz darf freigegeben werden. Ein Schritt
 * löscht höchstens einen Sektor, von hinten nach vorn. */
bool e1_sprachspeicher_freigabe_beginnen(e1_sprachspeicher_t *s, unsigned slot);
bool e1_sprachspeicher_freigabe_schritt(e1_sprachspeicher_t *s,
                                       e1_sprachspeicher_loeschen_t loeschen);
#endif
