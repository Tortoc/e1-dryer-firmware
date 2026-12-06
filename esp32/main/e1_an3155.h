/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef E1_AN3155_H
#define E1_AN3155_H

/*
 * USART-Protokoll des STM32-ROM-Bootloaders (ST AN3155), 8E1, nach
 * BOOT0 = 1 und Reset. Nur die nötigen Befehle: Get, Get ID, Read Memory,
 * Write Memory, (Extended) Erase. Option Bytes, Read-/Write-Protect und
 * Go werden bewusst nicht angeboten. Ohne ESP-IDF, auf dem Host gegen einen
 * nachgebildeten Bootloader getestet (test/test_an3155.c).
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
  bool (*senden)(void *ctx, const uint8_t *d, size_t n);
  /* liest genau n Byte oder weniger bei Zeitablauf; Rückgabe = gelesen */
  size_t (*empfangen)(void *ctx, uint8_t *d, size_t n, uint32_t ms);
  void *ctx;
} e1_an_port_t;

typedef enum {
  E1_AN_OK = 0,
  E1_AN_KEINE_ANTWORT,
  E1_AN_NACK,
  E1_AN_PROTOKOLL, /* unerwartete Antwort oder ungültige Parameter */
} e1_an_t;

const char *e1_an_text(e1_an_t e);

/* 0x7F → ACK (ein NACK zählt ebenfalls: Bootloader war schon synchron). */
e1_an_t e1_an_sync(const e1_an_port_t *p);
/* Get: Protokollversion und ob Extended Erase (0x44) unterstützt wird. */
e1_an_t e1_an_get(const e1_an_port_t *p, uint8_t *version, bool *erweitert);
e1_an_t e1_an_id(const e1_an_port_t *p, uint16_t *pid);
/* n = 1..256 */
e1_an_t e1_an_lesen(const e1_an_port_t *p, uint32_t adr, uint8_t *d, size_t n);
/* n = 1..256, Vielfaches von 4 */
e1_an_t e1_an_schreiben(const e1_an_port_t *p, uint32_t adr, const uint8_t *d, size_t n);
/* Sektornummern löschen (Extended Erase bzw. klassisch). */
e1_an_t e1_an_loeschen(const e1_an_port_t *p, const uint16_t *sektoren, size_t n, bool erweitert);

/* Plausibilität eines Images für adresse (Vektortabelle: Stackpointer im
 * SRAM des F401xE, Reset-Vektor Thumb und innerhalb des Images). NULL = ok. */
const char *e1_an_bild_pruefen(const uint8_t vektoren[8], uint32_t adresse, size_t groesse);

/* Kennblock eines eigenen Abbilds (firmware/core/include/e1/kennblock.h):
 * kopf = die 36 Byte ab Offset 0x200. Prüft Kennung, Art (1 Anwendung,
 * 2 Bootloader), Startadresse und Länge == groesse. NULL = ok. Die CRC
 * prüft danach der vollständige Vergleich bzw. der Bootloader selbst. */
#define E1_AN_KENNBLOCK_OFFSET 0x200u
#define E1_AN_KENNBLOCK_GROESSE 36u
const char *e1_an_kennblock_pruefen(const uint8_t kopf[E1_AN_KENNBLOCK_GROESSE], unsigned art,
                                    uint32_t adresse, size_t groesse);

/* Antwort der eigenen Firmware auf "bild" ("Bild: ok <Länge> <CRC hex>",
 * Firmware ab 0.17.7) mit dem Kennblock-Kopf der hochgeladenen Datei
 * vergleichen. true = im Flash steht genau dieses Abbild (die Firmware hat
 * die CRC über das ganze Abbild selbst gerechnet). */
bool e1_an_bild_antwort_passt(const char *zeile, const uint8_t kopf[E1_AN_KENNBLOCK_GROESSE]);

/* STM32F401 (512 KiB): Sektoren, die [adr, adr+laenge) berühren. Liefert
 * die Anzahl (0 bei Bereich außerhalb des Flashs). */
size_t e1_an_f401_sektoren(uint32_t adr, uint32_t laenge, uint16_t *sektoren, size_t max);

#endif
