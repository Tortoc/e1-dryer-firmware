/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "e1/sprachspeicher.h"

#include <string.h>

#define COMMIT 0x31544d43u /* CMT1 */
static uint32_t r32(const uint8_t *p) {
  return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}
static void w32(uint8_t *p, uint32_t v) {
  for (unsigned i = 0; i < 4u; ++i) p[i] = (uint8_t)(v >> (8u * i));
}
static bool paket_lesen(void *ctx, uint32_t pos, uint8_t *p, uint32_t n) {
  e1_sprachspeicher_slot_t *slot = ctx;
  if (pos > E1_SPRACHSPEICHER_SLOT - E1_SPRACHSPEICHER_KOPF ||
      n > E1_SPRACHSPEICHER_SLOT - E1_SPRACHSPEICHER_KOPF - pos) return false;
  return slot->lesen(slot->ctx, slot->basis + E1_SPRACHSPEICHER_KOPF + pos, p, n);
}
static bool gueltig(e1_sprachspeicher_t *s, unsigned i, uint32_t *folge,
                    e1_sprachpaket_t *paket) {
  e1_sprachspeicher_slot_t *slot = &s->slot[i];
  uint8_t h[E1_SPRACHSPEICHER_KOPF];
  if (!slot->lesen(slot->ctx, slot->basis, h, sizeof h) || memcmp(h, "E1RS", 4) ||
      r32(h + 12) != COMMIT || r32(h + 8) > E1_SPRACHPAKET_MAX) return false;
  if (!e1_sprachpaket_pruefen(paket, paket_lesen, slot, r32(h + 8), s->sprachen, s->texte) ||
      paket->laenge != r32(h + 8)) return false;
  *folge = r32(h + 4);
  return true;
}
static bool leer(e1_sprachspeicher_slot_t *slot) {
  uint8_t b[128];
  for (uint32_t pos = 0; pos < E1_SPRACHSPEICHER_SLOT; pos += sizeof b) {
    if (!slot->lesen(slot->ctx, slot->basis + pos, b, sizeof b)) return false;
    for (unsigned i = 0; i < sizeof b; ++i) if (b[i] != 0xffu) return false;
  }
  return true;
}

bool e1_sprachspeicher_init(e1_sprachspeicher_t *s, e1_sprachspeicher_lesen_t lesen,
                            e1_sprachspeicher_schreiben_t schreiben, void *ctx, uint32_t basis,
                            uint16_t sprachen, uint32_t texte) {
  if (!s || !lesen || !schreiben || basis > UINT32_MAX - 2u * E1_SPRACHSPEICHER_SLOT ||
      !sprachen || sprachen > E1_SPRACHPAKET_MAX_SPRACHEN ||
      !texte || texte > E1_SPRACHPAKET_MAX_TEXTE) return false;
  memset(s, 0, sizeof *s);
  s->aktiv = -1;
  s->ziel = -1;
  s->raeum_ziel = -1;
  s->sprachen = sprachen;
  s->texte = texte;
  for (unsigned i = 0; i < 2u; ++i) {
    s->slot[i].lesen = lesen;
    s->slot[i].schreiben = schreiben;
    s->slot[i].ctx = ctx;
    s->slot[i].basis = basis + i * E1_SPRACHSPEICHER_SLOT;
  }
  for (unsigned i = 0; i < 2u; ++i) {
    uint32_t folge;
    e1_sprachpaket_t p;
    if (gueltig(s, i, &folge, &p) &&
        (s->aktiv < 0 || (int32_t)(folge - s->folge) > 0)) {
      s->aktiv = (int8_t)i;
      s->folge = folge;
      s->paket = p;
    }
  }
  return true;
}

bool e1_sprachspeicher_beginnen(e1_sprachspeicher_t *s, uint32_t laenge) {
  if (!s || s->ziel >= 0 || s->raeum_ziel >= 0 || laenge < 24u || laenge > E1_SPRACHPAKET_MAX) return false;
  for (unsigned i = 0; i < 2u; ++i) {
    if ((int)i == s->aktiv || !leer(&s->slot[i])) continue;
    uint8_t h[12];
    memcpy(h, "E1RS", 4);
    w32(h + 4, s->folge + 1u);
    w32(h + 8, laenge);
    if (!s->slot[i].schreiben(s->slot[i].ctx, s->slot[i].basis, h, sizeof h)) return false;
    s->ziel = (int8_t)i;
    s->schreiblaenge = laenge;
    s->schreibpos = 0;
    return true;
  }
  return false;
}

bool e1_sprachspeicher_schreiben(e1_sprachspeicher_t *s, const uint8_t *daten, uint32_t n) {
  if (!s || s->ziel < 0 || !daten || !n || n > s->schreiblaenge - s->schreibpos) return false;
  e1_sprachspeicher_slot_t *slot = &s->slot[(unsigned)s->ziel];
  if (!slot->schreiben(slot->ctx, slot->basis + E1_SPRACHSPEICHER_KOPF + s->schreibpos, daten, n))
    return false;
  s->schreibpos += n;
  return true;
}

bool e1_sprachspeicher_abschliessen(e1_sprachspeicher_t *s, uint8_t *puffer, uint32_t groesse,
                                    const char **texte, uint32_t texte_anzahl) {
  if (!s || s->ziel < 0 || s->schreibpos != s->schreiblaenge || texte_anzahl != s->texte)
    return false;
  e1_sprachspeicher_slot_t *slot = &s->slot[(unsigned)s->ziel];
  e1_sprachpaket_t p;
  if (!e1_sprachpaket_pruefen(&p, paket_lesen, slot, s->schreiblaenge, s->sprachen, s->texte) ||
      p.laenge != s->schreiblaenge) return false;
  for (uint16_t i = 0; i < s->sprachen; ++i) {
    if (!e1_sprachpaket_laden(&p, i, puffer, groesse, texte, texte_anzahl)) return false;
  }
  uint8_t commit[4];
  w32(commit, COMMIT);
  if (!slot->schreiben(slot->ctx, slot->basis + 12u, commit, sizeof commit)) return false;
  uint32_t folge;
  if (!gueltig(s, (unsigned)s->ziel, &folge, &p)) return false;
  s->aktiv = s->ziel;
  s->ziel = -1;
  s->folge = folge;
  s->paket = p;
  return true;
}
void e1_sprachspeicher_abbrechen(e1_sprachspeicher_t *s) {
  if (!s) return;
  s->ziel = -1;
  s->raeum_ziel = -1;
  s->raeum_rest = 0;
}

bool e1_sprachspeicher_freigabe_beginnen(e1_sprachspeicher_t *s, unsigned slot) {
  if (!s || s->aktiv < 0 || slot >= 2u || (int)slot == s->aktiv ||
      s->ziel >= 0 || s->raeum_ziel >= 0)
    return false;
  uint8_t h[E1_SPRACHSPEICHER_KOPF];
  e1_sprachspeicher_slot_t *p = &s->slot[slot];
  if (!p->lesen(p->ctx, p->basis, h, sizeof h) || memcmp(h, "E1RS", 4) ||
      r32(h + 8) < 24u || r32(h + 8) > E1_SPRACHPAKET_MAX ||
      (r32(h + 12) != COMMIT && r32(h + 12) != 0xffffffffu)) return false;
  s->raeum_ziel = (int8_t)slot;
  s->raeum_rest = E1_SPRACHSPEICHER_SLOT / 4096u;
  return true;
}

bool e1_sprachspeicher_freigabe_schritt(e1_sprachspeicher_t *s,
                                       e1_sprachspeicher_loeschen_t loeschen) {
  if (!s || !loeschen || s->raeum_ziel < 0 || !s->raeum_rest ||
      s->raeum_ziel == s->aktiv) return false;
  e1_sprachspeicher_slot_t *p = &s->slot[(unsigned)s->raeum_ziel];
  const uint32_t adr = p->basis + ((uint32_t)s->raeum_rest - 1u) * 4096u;
  if (!loeschen(p->ctx, adr)) return false;
  if (--s->raeum_rest == 0u) s->raeum_ziel = -1;
  return true;
}
