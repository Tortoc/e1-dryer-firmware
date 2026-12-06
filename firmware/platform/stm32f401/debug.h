/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef E1_DEBUG_H
#define E1_DEBUG_H

#include <stdint.h>

/*
 * Debugausgabe über USART1 (PA9 TX / PA10 RX, 115200 8N1, Header TX/RX)
 * und zusätzlich in einen Ringpuffer im RAM (Symbol e1_debug_puffer), den
 * man ohne USB-UART-Adapter per SWD auslesen kann.
 */
#define E1_DEBUG_MAGIC 0x474C3145u /* "E1LG" */
#define E1_DEBUG_PUFFER_GROESSE 2048u

typedef struct {
  uint32_t magic;
  uint32_t geschrieben; /* Gesamtzahl geschriebener Zeichen (läuft über) */
  char daten[E1_DEBUG_PUFFER_GROESSE];
} e1_debug_puffer_t;

extern volatile e1_debug_puffer_t e1_debug_puffer;

void e1_debug_init(uint32_t pclk2_hz);
void e1_debug_zeichen(char c);
void e1_debug_text(const char *s);
void e1_debug_dez(uint32_t wert);
void e1_debug_hex(uint32_t wert, unsigned stellen);

/* Konsole: nur UART (nicht in den RAM-Puffer); Empfang per Interrupt in
 * einen Ringpuffer (E1_DEBUG_RX_GROESSE Zeichen). Gehen Zeichen verloren
 * (Puffer voll, Überlauf, Rahmen- oder Störungsfehler), liefert
 * e1_debug_empfangen vor dem nächsten Zeichen einmal E1_DEBUG_RX_VERLUST. */
#define E1_DEBUG_RX_GROESSE 128u
#define E1_DEBUG_RX_VERLUST (-2)
void e1_debug_uart_text(const char *s);
int e1_debug_empfangen(void); /* Zeichen, -1 oder E1_DEBUG_RX_VERLUST */
extern volatile uint32_t e1_debug_rx_ore, e1_debug_rx_fe, e1_debug_rx_ne, e1_debug_rx_voll;

#endif
