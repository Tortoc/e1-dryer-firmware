/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "lcd_geraet.h"

#include <stddef.h>

#include "plattform.h"
#include "stm32f4xx.h"
#include "stm32f4xx_ll_bus.h"
#include "stm32f4xx_ll_gpio.h"

#define LCD_BL LL_GPIO_PIN_0
#define LCD_RD LL_GPIO_PIN_1
#define LCD_WR LL_GPIO_PIN_2
#define LCD_RS LL_GPIO_PIN_4

static e1_lcd_typ_t lcd_typ;
static uint16_t lcd_id;

/* Zusätzliche Wartezyklen je Schreibpuls. PC13–PC15 sind beim F401 nur für
 * langsame Ausgänge spezifiziert (≤ 2 MHz); das Original nutzt sie trotzdem
 * für den Datenbus. Bei falschen Farben (vor allem Rot) mit
 * -DE1_LCD_WARTEZYKLEN=8 o. ä. bauen. */
#ifndef E1_LCD_WARTEZYKLEN
#define E1_LCD_WARTEZYKLEN 2
#endif

static inline void lcd_wort(uint16_t w) {
  GPIOC->ODR = w;
  for (unsigned i = 0; i < E1_LCD_WARTEZYKLEN; ++i) __NOP();
  GPIOA->BSRR = LCD_WR << 16;
  for (unsigned i = 0; i < E1_LCD_WARTEZYKLEN; ++i) __NOP();
  GPIOA->BSRR = LCD_WR;
}

static void l_befehl(void *c, uint8_t b) {
  (void)c;
  GPIOA->BSRR = LCD_RS << 16;
  lcd_wort(b);
  GPIOA->BSRR = LCD_RS;
}

static void l_daten(void *c, uint16_t d) {
  (void)c;
  lcd_wort(d);
}

static uint16_t l_lesen(void *c) {
  (void)c;
  GPIOC->MODER = 0x00000000u; /* Eingang */
  GPIOA->BSRR = LCD_RD << 16;
  e1_warten_us(1);
  const uint16_t w = (uint16_t)GPIOC->IDR;
  GPIOA->BSRR = LCD_RD;
  GPIOC->MODER = 0x55555555u; /* Ausgang */
  return w;
}

static void l_warten(void *c, uint32_t ms) {
  (void)c;
  const uint32_t start = e1_millis();
  while (e1_millis() - start < ms) {
  }
}

static const e1_lcd_bus_t lcd_bus = {l_befehl, l_daten, l_lesen, l_warten, NULL};

static void steuerpin(uint32_t pin, uint32_t tempo, bool hoch) {
  if (hoch) {
    LL_GPIO_SetOutputPin(GPIOA, pin);
  } else {
    LL_GPIO_ResetOutputPin(GPIOA, pin);
  }
  LL_GPIO_SetPinOutputType(GPIOA, pin, LL_GPIO_OUTPUT_PUSHPULL);
  LL_GPIO_SetPinPull(GPIOA, pin, LL_GPIO_PULL_NO);
  LL_GPIO_SetPinSpeed(GPIOA, pin, tempo);
  LL_GPIO_SetPinMode(GPIOA, pin, LL_GPIO_MODE_OUTPUT);
}

void e1_lcd_geraet_init(void) {
  LL_AHB1_GRP1_EnableClock(LL_AHB1_GRP1_PERIPH_GPIOA);
  LL_AHB1_GRP1_EnableClock(LL_AHB1_GRP1_PERIPH_GPIOC);
  GPIOC->ODR = 0;
  GPIOC->MODER = 0x55555555u;
  GPIOC->OSPEEDR = 0xAAAAAAAAu;
  GPIOC->OTYPER = 0;
  GPIOC->PUPDR = 0;
  steuerpin(LCD_BL, LL_GPIO_SPEED_FREQ_LOW, false);
  steuerpin(LCD_RD, LL_GPIO_SPEED_FREQ_HIGH, true);
  steuerpin(LCD_WR, LL_GPIO_SPEED_FREQ_HIGH, true);
  steuerpin(LCD_RS, LL_GPIO_SPEED_FREQ_HIGH, true);
  l_warten(NULL, 20);
  lcd_typ = e1_lcd_erkennen(&lcd_bus, &lcd_id);
  e1_lcd_init(&lcd_bus, lcd_typ);
}

e1_lcd_typ_t e1_lcd_geraet_typ(void) { return lcd_typ; }
uint16_t e1_lcd_geraet_id(void) { return lcd_id; }
const e1_lcd_bus_t *e1_lcd_geraet_bus(void) { return &lcd_bus; }

void e1_lcd_geraet_pixel(const uint16_t *p, uint32_t n) {
  for (uint32_t i = 0; i < n; ++i) lcd_wort(p[i]);
}

void e1_lcd_geraet_fuellen(uint16_t farbe, uint32_t n) {
  for (uint32_t i = 0; i < n; ++i) lcd_wort(farbe);
}

void e1_lcd_geraet_licht(bool an) {
  if (an) {
    LL_GPIO_SetOutputPin(GPIOA, LCD_BL);
  } else {
    LL_GPIO_ResetOutputPin(GPIOA, LCD_BL);
  }
}
