/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "debug.h"

#include <stdbool.h>

#include "stm32f4xx.h"
#include "stm32f4xx_ll_bus.h"
#include "stm32f4xx_ll_gpio.h"
#include "stm32f4xx_ll_usart.h"

volatile e1_debug_puffer_t e1_debug_puffer;
static bool uart_bereit = false;

/* Empfang: Schreiber = ISR, Leser = Hauptschleife. Bit 8 eines Eintrags
 * markiert, dass vor diesem Zeichen Zeichen verloren gingen. */
#define RX_FEHLER 0x100u
static volatile uint16_t rx_puffer[E1_DEBUG_RX_GROESSE];
static volatile uint32_t rx_schreib, rx_lies;
static bool rx_verlust; /* nur in der ISR */
/* Diagnose: Fehlerarten zählen (nur ISR schreibt); NE ist kein Verlust */
volatile uint32_t e1_debug_rx_ore, e1_debug_rx_fe, e1_debug_rx_ne, e1_debug_rx_voll;

void USART1_IRQHandler(void);
void USART1_IRQHandler(void) {
  /* SR vor DR lesen: DR lesen löscht RXNE und die Fehlerbits ORE/FE/NE. */
  const uint32_t sr = USART1->SR;
  if (!(sr & (USART_SR_RXNE | USART_SR_ORE | USART_SR_FE | USART_SR_NE))) return;
  const uint8_t c = LL_USART_ReceiveData8(USART1);
  if (sr & USART_SR_FE) ++e1_debug_rx_fe;
  if (sr & USART_SR_NE) ++e1_debug_rx_ne;
  if (sr & USART_SR_ORE) ++e1_debug_rx_ore;
  /* NE (drei Abtastungen uneinig) verwirft das Zeichen nicht: Der Wert ist die
   * Mehrheitsentscheidung und am Gerät korrekt. Mit dem WLAN-Modul meldete
   * die Leitung bei etwa jedem dritten Zeichen NE (2026-12-06), FE/ORE nie. */
  if (sr & USART_SR_FE) {
    rx_verlust = true; /* Zeichen selbst unbrauchbar */
  } else if (sr & USART_SR_RXNE) {
    const uint32_t s = rx_schreib;
    if (s - rx_lies >= E1_DEBUG_RX_GROESSE) {
      ++e1_debug_rx_voll;
      rx_verlust = true; /* Puffer voll */
    } else {
      rx_puffer[s % E1_DEBUG_RX_GROESSE] = (uint16_t)(c | (rx_verlust ? RX_FEHLER : 0u));
      rx_verlust = false;
      rx_schreib = s + 1u;
    }
  }
  /* Überlauf: c ist gültig, die Zeichen danach sind verloren. */
  if (sr & USART_SR_ORE) rx_verlust = true;
}

int e1_debug_empfangen(void) {
  const uint32_t l = rx_lies;
  if (l == rx_schreib) return -1;
  const uint32_t i = l % E1_DEBUG_RX_GROESSE;
  const uint16_t w = rx_puffer[i];
  if (w & RX_FEHLER) {
    /* Der Eintrag ist noch nicht gelesen, die ISR fasst ihn nicht an. */
    rx_puffer[i] = (uint16_t)(w & 0xFFu);
    return E1_DEBUG_RX_VERLUST;
  }
  rx_lies = l + 1u;
  return w & 0xFF;
}

void e1_debug_init(uint32_t pclk2_hz) {
  e1_debug_puffer.magic = E1_DEBUG_MAGIC;
  e1_debug_puffer.geschrieben = 0;
  /* Takt im Sleep (WFI) weiterlaufen lassen: Sonst liest der ST-Link den
   * Logpuffer im laufenden Betrieb als Nullen (am Gerät beobachtet). */
  DBGMCU->CR |= DBGMCU_CR_DBG_SLEEP;

  LL_AHB1_GRP1_EnableClock(LL_AHB1_GRP1_PERIPH_GPIOA);
  LL_APB2_GRP1_EnableClock(LL_APB2_GRP1_PERIPH_USART1);

  LL_GPIO_SetAFPin_8_15(GPIOA, LL_GPIO_PIN_9, LL_GPIO_AF_7);
  LL_GPIO_SetAFPin_8_15(GPIOA, LL_GPIO_PIN_10, LL_GPIO_AF_7);
  LL_GPIO_SetPinOutputType(GPIOA, LL_GPIO_PIN_9, LL_GPIO_OUTPUT_PUSHPULL);
  LL_GPIO_SetPinSpeed(GPIOA, LL_GPIO_PIN_9, LL_GPIO_SPEED_FREQ_LOW);
  LL_GPIO_SetPinPull(GPIOA, LL_GPIO_PIN_9, LL_GPIO_PULL_NO);
  LL_GPIO_SetPinPull(GPIOA, LL_GPIO_PIN_10, LL_GPIO_PULL_UP);
  LL_GPIO_SetPinMode(GPIOA, LL_GPIO_PIN_9, LL_GPIO_MODE_ALTERNATE);
  LL_GPIO_SetPinMode(GPIOA, LL_GPIO_PIN_10, LL_GPIO_MODE_ALTERNATE);

  LL_USART_Disable(USART1);
  LL_USART_SetDataWidth(USART1, LL_USART_DATAWIDTH_8B);
  LL_USART_SetParity(USART1, LL_USART_PARITY_NONE);
  LL_USART_SetStopBitsLength(USART1, LL_USART_STOPBITS_1);
  LL_USART_SetOverSampling(USART1, LL_USART_OVERSAMPLING_16);
  LL_USART_SetBaudRate(USART1, pclk2_hz, LL_USART_OVERSAMPLING_16, 115200u);
  LL_USART_SetTransferDirection(USART1, LL_USART_DIRECTION_TX_RX);
  LL_USART_EnableIT_RXNE(USART1);
  LL_USART_Enable(USART1);
  NVIC_SetPriority(USART1_IRQn, 7); /* unter TIM4 (Heiztakt, 5) */
  NVIC_EnableIRQ(USART1_IRQn);
  uart_bereit = true;
}

static void uart_senden(char c) {
  if (!uart_bereit) return;
  /* Begrenztes Warten, damit ein defekter UART nichts blockiert. */
  for (uint32_t n = 0; n < 100000u && !LL_USART_IsActiveFlag_TXE(USART1); ++n) {
  }
  LL_USART_TransmitData8(USART1, (uint8_t)c);
}

void e1_debug_zeichen(char c) {
  const uint32_t i = e1_debug_puffer.geschrieben;
  e1_debug_puffer.daten[i % E1_DEBUG_PUFFER_GROESSE] = c;
  e1_debug_puffer.geschrieben = i + 1u;
  uart_senden(c);
}

void e1_debug_uart_text(const char *s) {
  while (*s) {
    if (*s == '\n') uart_senden('\r');
    uart_senden(*s++);
  }
}

void e1_debug_text(const char *s) {
  while (*s) {
    if (*s == '\n') e1_debug_zeichen('\r');
    e1_debug_zeichen(*s++);
  }
}

void e1_debug_dez(uint32_t wert) {
  char puffer[10];
  unsigned n = 0;
  do {
    puffer[n++] = (char)('0' + wert % 10u);
    wert /= 10u;
  } while (wert && n < sizeof puffer);
  while (n) e1_debug_zeichen(puffer[--n]);
}

void e1_debug_hex(uint32_t wert, unsigned stellen) {
  static const char ziffern[] = "0123456789abcdef";
  if (stellen > 8u) stellen = 8u;
  while (stellen--) e1_debug_zeichen(ziffern[(wert >> (4u * stellen)) & 0xFu]);
}
