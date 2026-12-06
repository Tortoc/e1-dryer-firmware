/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef E1_KENNBLOCK_H
#define E1_KENNBLOCK_H

#include <stdbool.h>
#include <stdint.h>

/*
 * Kennblock eines Firmware-Abbilds (Anwendung oder Bootloader): liegt fest
 * bei E1_KENNBLOCK_OFFSET hinter der Vektortabelle. Der eigene Bootloader
 * startet eine Anwendung nur, wenn Kennung, Art, Startadresse, Länge und
 * CRC-32 stimmen; ein abgebrochenes Update fällt so auf. Länge und CRC
 * setzt nach dem Bauen werkzeuge/kennblock.py. Der Chitu-Bootloader
 * ignoriert den Block.
 *
 * CRC-32 (wie zlib) über das ganze Abbild [0, laenge), die vier Bytes des
 * Feldes crc dabei als 0 gerechnet. Alle Zahlen little-endian.
 */
#define E1_KENNBLOCK_OFFSET 0x200u
#define E1_KENNBLOCK_MAGIE 0x424B3145u /* "E1KB" */
#define E1_KENNBLOCK_FORMAT 1u
#define E1_KENNBLOCK_GROESSE 36u
#define E1_KENNBLOCK_CRC_POS (E1_KENNBLOCK_OFFSET + 12u)

typedef enum { E1_BILD_ANWENDUNG = 1, E1_BILD_BOOTLOADER = 2 } e1_bild_art_t;

typedef struct {
  uint32_t magie;
  uint16_t format;
  uint16_t art;
  uint32_t laenge;
  uint32_t crc;
  uint32_t adresse; /* Link-/Startadresse des Abbilds */
  char version[16]; /* nullterminiert */
} e1_kennblock_t;

typedef enum {
  E1_KB_OK = 0,
  E1_KB_LEER,      /* gelöschter Flash */
  E1_KB_KENNUNG,   /* kein Kennblock (z. B. Originalfirmware) */
  E1_KB_ART,       /* falsche Art oder Startadresse */
  E1_KB_LAENGE,    /* Länge unmöglich oder größer als der Platz */
  E1_KB_CRC        /* Inhalt beschädigt oder unvollständig */
} e1_kb_ergebnis_t;

const char *e1_kb_text(e1_kb_ergebnis_t e);

/* Kennblock aus den Bytes ab E1_KENNBLOCK_OFFSET lesen (mind.
 * E1_KENNBLOCK_GROESSE Byte) und Kopfdaten prüfen: Kennung, Format, Art,
 * Adresse, laenge <= max. Ohne CRC. */
e1_kb_ergebnis_t e1_kennblock_lesen(const uint8_t *p, e1_bild_art_t art, uint32_t adresse,
                                    uint32_t max, e1_kennblock_t *kb);

/* CRC stückweise: zustand mit 0xFFFFFFFF beginnen, Stücke in Reihenfolge
 * mit ihrer Position im Abbild übergeben; Ergebnis ~zustand. */
uint32_t e1_kennblock_crc_weiter(uint32_t zustand, uint32_t pos, const uint8_t *d, uint32_t n);

/* Vollständige Prüfung eines Abbilds im Speicher (z. B. Flash direkt). */
e1_kb_ergebnis_t e1_kennblock_pruefen(const uint8_t *bild, e1_bild_art_t art, uint32_t adresse,
                                      uint32_t max, e1_kennblock_t *kb);

/* Prüfung eines Abbilds, das stückweise eintrifft (z. B. Datei vom
 * USB-Stick): Kennblock wird mitgelesen, CRC mitgerechnet. */
typedef struct {
  uint32_t groesse; /* erwartete Gesamtgröße (Dateigröße) */
  uint32_t pos;
  uint32_t crc;
  uint8_t kopf[E1_KENNBLOCK_GROESSE];
} e1_bildpruef_t;

void e1_bildpruef_start(e1_bildpruef_t *p, uint32_t groesse);
void e1_bildpruef_daten(e1_bildpruef_t *p, const uint8_t *d, uint32_t n);
/* Nach allen Stücken: OK nur, wenn genau groesse Byte kamen, der Kennblock
 * passt (Art, Adresse, laenge == groesse <= max) und die CRC stimmt. */
e1_kb_ergebnis_t e1_bildpruef_ende(e1_bildpruef_t *p, e1_bild_art_t art, uint32_t adresse,
                                   uint32_t max, e1_kennblock_t *kb);

#endif
