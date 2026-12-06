/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef E1_SPEICHER_H
#define E1_SPEICHER_H

#include <stdbool.h>
#include <stdint.h>

/*
 * Ausfallsicheres Speichern eines kleinen Datensatzes im NOR-Flash
 * (externer SPI-Flash) mit zwei 4-KiB-Sektoren im Wechsel: Datensatz mit
 * Magic, Folgenummer, Länge und CRC-32. Geschrieben wird immer in den
 * Sektor, der nicht die neueste gültige Kopie enthält; ein Stromausfall
 * während des Schreibens lässt die vorige Kopie unberührt.
 */
#define E1_SPEICHER_SEKTOR 4096u
#define E1_SPEICHER_MAX 240u

typedef struct {
  bool (*lesen)(void *ctx, uint32_t adr, uint8_t *ziel, uint32_t n);
  bool (*schreiben)(void *ctx, uint32_t adr, const uint8_t *quelle, uint32_t n);
  bool (*loeschen)(void *ctx, uint32_t sektor_adr);
  void *ctx;
  uint32_t basis; /* Sektor A; Sektor B = basis + E1_SPEICHER_SEKTOR */
  /* intern */
  uint32_t folge;
  int8_t aktiv; /* -1 keiner, 0 = A, 1 = B */
} e1_speicher_t;

/* CRC-32 (IEEE, wie zlib.crc32). Stückweise: z = 0xFFFFFFFF,
 * z = e1_crc32_weiter(z, …) je Stück, Ergebnis ~z. */
uint32_t e1_crc32(const uint8_t *daten, uint32_t n);
uint32_t e1_crc32_weiter(uint32_t zustand, const uint8_t *daten, uint32_t n);

/* Lädt die neueste gültige Kopie (Länge muss passen). */
bool e1_speicher_laden(e1_speicher_t *s, uint8_t *daten, uint16_t laenge);
/* Schreibt eine neue Kopie und prüft sie durch Zurücklesen. */
bool e1_speicher_sichern(e1_speicher_t *s, const uint8_t *daten, uint16_t laenge);

#endif
