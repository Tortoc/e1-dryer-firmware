/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "plattform.h"

#include "debug.h"
#include "stm32f4xx.h"
#include "stm32f4xx_ll_bus.h"
#include "stm32f4xx_ll_gpio.h"
#include "stm32f4xx_ll_pwr.h"
#include "stm32f4xx_ll_rcc.h"
#include "stm32f4xx_ll_system.h"

#define BEREIT_TIMEOUT 500000u /* Schleifendurchläufe, bei 16 MHz > 30 ms */

static volatile uint32_t millis_zaehler = 0;
static e1_taktquelle_t taktquelle = E1_TAKT_HSI_ROH;

void e1_heizung_sicher_aus(void) {
  /* Erst Pegel auf 0, dann Ausgang einschalten: kein kurzer High-Puls. */
  RCC->AHB1ENR |= RCC_AHB1ENR_GPIOBEN;
  (void)RCC->AHB1ENR;
  LL_GPIO_ResetOutputPin(GPIOB, LL_GPIO_PIN_8 | LL_GPIO_PIN_9);
  LL_GPIO_SetPinOutputType(GPIOB, LL_GPIO_PIN_8 | LL_GPIO_PIN_9, LL_GPIO_OUTPUT_PUSHPULL);
  LL_GPIO_SetPinPull(GPIOB, LL_GPIO_PIN_8, LL_GPIO_PULL_NO);
  LL_GPIO_SetPinPull(GPIOB, LL_GPIO_PIN_9, LL_GPIO_PULL_NO);
  LL_GPIO_SetPinMode(GPIOB, LL_GPIO_PIN_8, LL_GPIO_MODE_OUTPUT);
  LL_GPIO_SetPinMode(GPIOB, LL_GPIO_PIN_9, LL_GPIO_MODE_OUTPUT);
}

/*
 * PA13/PA14 zurück auf SWD (AF0, Reset-Zustand: PA13 Pull-up und sehr schnell,
 * PA14 Pull-down). Der Original-Bootloader schaltet beide über seine
 * GPIO-Tabelle (0x08000b7c, am Gerät gelesen) als Box-Eingänge; ohne diese
 * Rücknahme bliebe der ST-Link ausgesperrt. box_init() übernimmt die Pins nur
 * mit E1_BOX_SCHALTER wieder.
 */
static void swd_freigeben(void) {
  RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
  (void)RCC->AHB1ENR;
  LL_GPIO_SetAFPin_8_15(GPIOA, LL_GPIO_PIN_13, LL_GPIO_AF_0);
  LL_GPIO_SetAFPin_8_15(GPIOA, LL_GPIO_PIN_14, LL_GPIO_AF_0);
  LL_GPIO_SetPinSpeed(GPIOA, LL_GPIO_PIN_13, LL_GPIO_SPEED_FREQ_VERY_HIGH);
  LL_GPIO_SetPinPull(GPIOA, LL_GPIO_PIN_13, LL_GPIO_PULL_UP);
  LL_GPIO_SetPinPull(GPIOA, LL_GPIO_PIN_14, LL_GPIO_PULL_DOWN);
  LL_GPIO_SetPinMode(GPIOA, LL_GPIO_PIN_13, LL_GPIO_MODE_ALTERNATE);
  LL_GPIO_SetPinMode(GPIOA, LL_GPIO_PIN_14, LL_GPIO_MODE_ALTERNATE);
}

/*
 * Zustand eines vorgeschalteten Bootloaders aufräumen. Der Referenz-
 * Bootloader springt mit gesperrten Interrupts (CPSID i) und laufendem
 * USB-Host hierher; ohne Aufräumen liefen SysTick und TIM4 nie.
 */
static void nach_bootloader_aufraeumen(void) {
  __disable_irq();
  SysTick->CTRL = 0;
  SCB->ICSR = SCB_ICSR_PENDSTCLR_Msk;
  for (unsigned i = 0; i < sizeof NVIC->ICER / sizeof NVIC->ICER[0]; ++i) {
    NVIC->ICER[i] = 0xFFFFFFFFu;
    NVIC->ICPR[i] = 0xFFFFFFFFu;
  }
  RCC->AHB2RSTR |= RCC_AHB2RSTR_OTGFSRST; /* USB-OTG zurücksetzen und aus */
  RCC->AHB2RSTR &= ~RCC_AHB2RSTR_OTGFSRST;
  RCC->AHB2ENR &= ~RCC_AHB2ENR_OTGFSEN;
  swd_freigeben();
}

/* Systemtakt auf HSI, PLL aus: Erst danach dürfen PLL und HSE umkonfiguriert
 * werden (ein Bootloader kann die PLL als Systemtakt hinterlassen). */
static void auf_hsi(void) {
  LL_RCC_HSI_Enable();
  for (uint32_t n = 0; n < BEREIT_TIMEOUT && !LL_RCC_HSI_IsReady(); ++n) {
  }
  LL_RCC_SetSysClkSource(LL_RCC_SYS_CLKSOURCE_HSI);
  for (uint32_t n = 0; n < BEREIT_TIMEOUT; ++n) {
    if (LL_RCC_GetSysClkSource() == LL_RCC_SYS_CLKSOURCE_STATUS_HSI) break;
  }
  LL_RCC_PLL_Disable();
  for (uint32_t n = 0; n < BEREIT_TIMEOUT && LL_RCC_PLL_IsReady(); ++n) {
  }
}

static bool hse_starten(bool bypass) {
  LL_RCC_HSE_Disable();
  for (uint32_t n = 0; n < BEREIT_TIMEOUT && LL_RCC_HSE_IsReady(); ++n) {
  }
  if (bypass) {
    LL_RCC_HSE_EnableBypass();
  } else {
    LL_RCC_HSE_DisableBypass();
  }
  LL_RCC_HSE_Enable();
  for (uint32_t n = 0; n < BEREIT_TIMEOUT; ++n) {
    if (LL_RCC_HSE_IsReady()) return true;
  }
  LL_RCC_HSE_Disable();
  return false;
}

/* 84 MHz SYSCLK, 48 MHz USB, APB1 42 MHz, APB2 84 MHz (wie Original). */
static void takt_init(void) {
  LL_APB1_GRP1_EnableClock(LL_APB1_GRP1_PERIPH_PWR);
  LL_PWR_SetRegulVoltageScaling(LL_PWR_REGU_VOLTAGE_SCALE2);
  LL_FLASH_SetLatency(LL_FLASH_LATENCY_2);
  LL_FLASH_EnablePrefetch();
  LL_FLASH_EnableInstCache();
  LL_FLASH_EnableDataCache();
  auf_hsi();

  uint32_t quelle;
  uint32_t pllm;
  /* Quarzmodus zuerst: Am Gerät (2026-11-17) läuft der HSE so sauber.
   * Bypass zuerst (wie das Original) machte das Gerät unerreichbar und das
   * Display blieb dunkel – vermutlich ist Y1 ein Quarz und der Bypass
   * meldete HSERDY auf Rauschen. */
  if (hse_starten(false)) {
    taktquelle = E1_TAKT_HSE_QUARZ;
  } else if (hse_starten(true)) {
    taktquelle = E1_TAKT_HSE_BYPASS;
  } else {
    taktquelle = E1_TAKT_HSI_PLL;
  }
  if (taktquelle == E1_TAKT_HSI_PLL) {
    quelle = LL_RCC_PLLSOURCE_HSI;
    pllm = LL_RCC_PLLM_DIV_16;
  } else {
    quelle = LL_RCC_PLLSOURCE_HSE;
    pllm = LL_RCC_PLLM_DIV_25;
  }

  LL_RCC_PLL_Disable();
  LL_RCC_PLL_ConfigDomain_SYS(quelle, pllm, 336u, LL_RCC_PLLP_DIV_4);
  LL_RCC_PLL_ConfigDomain_48M(quelle, pllm, 336u, LL_RCC_PLLQ_DIV_7);
  LL_RCC_PLL_Enable();
  bool pll_ok = false;
  for (uint32_t n = 0; n < BEREIT_TIMEOUT; ++n) {
    if (LL_RCC_PLL_IsReady()) {
      pll_ok = true;
      break;
    }
  }
  if (!pll_ok) {
    taktquelle = E1_TAKT_HSI_ROH;
    SystemCoreClockUpdate();
    return;
  }

  LL_RCC_SetAHBPrescaler(LL_RCC_SYSCLK_DIV_1);
  LL_RCC_SetAPB1Prescaler(LL_RCC_APB1_DIV_2);
  LL_RCC_SetAPB2Prescaler(LL_RCC_APB2_DIV_1);
  LL_RCC_SetSysClkSource(LL_RCC_SYS_CLKSOURCE_PLL);
  for (uint32_t n = 0; n < BEREIT_TIMEOUT; ++n) {
    if (LL_RCC_GetSysClkSource() == LL_RCC_SYS_CLKSOURCE_STATUS_PLL) break;
  }
  SystemCoreClockUpdate();
}

void e1_warten_us(uint32_t us) {
  const uint32_t start = DWT->CYCCNT;
  const uint32_t zyklen = us * (SystemCoreClock / 1000000u);
  /* Obergrenze, falls der Zykluszähler steht (DWT aus, Emulator): eine
   * Schleife braucht mindestens 4 Takte. */
  for (uint32_t n = zyklen / 4u + 1u; n && DWT->CYCCNT - start < zyklen; --n) {
  }
}

void e1_plattform_init(void) {
  e1_heizung_sicher_aus();
  nach_bootloader_aufraeumen();
  takt_init();
  DCB->DEMCR |= DCB_DEMCR_TRCENA_Msk;
  DWT->CYCCNT = 0;
  DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
  SysTick_Config(SystemCoreClock / 1000u);
  e1_debug_init(SystemCoreClock); /* APB2 ungeteilt */
  __enable_irq(); /* nach einem Bootloader nötig (dort CPSID i) */
}

e1_taktquelle_t e1_taktquelle(void) { return taktquelle; }

const char *e1_taktquelle_name(e1_taktquelle_t q) {
  switch (q) {
    case E1_TAKT_HSE_QUARZ: return "HSE-Quarz 25 MHz";
    case E1_TAKT_HSE_BYPASS: return "HSE-Bypass 25 MHz";
    case E1_TAKT_HSI_PLL: return "HSI 16 MHz (HSE fehlt!)";
    case E1_TAKT_HSI_ROH: return "HSI ohne PLL (PLL-Fehler!)";
    default: return "?";
  }
}

uint32_t e1_millis(void) { return millis_zaehler; }

uint32_t e1_chip_idcode(void) { return DBGMCU->IDCODE; }

/* Systembereich (Flashgröße, UID) nur bei bekannten STM32F4 lesen: Bei
 * Nachbauten oder im Emulator kann der Zugriff einen BusFault auslösen. */
static bool stm32f4_bekannt(void) {
  switch (e1_chip_idcode() & 0xFFFu) {
    case 0x413u: /* F405/407 */
    case 0x423u: /* F401xB/C */
    case 0x431u: /* F411 */
    case 0x433u: /* F401xD/E */
    case 0x441u: /* F412 */
    case 0x458u: /* F410 */
    case 0x463u: /* F413 */
      return true;
    default:
      return false;
  }
}

uint32_t e1_chip_flash_kib(void) {
  if (!stm32f4_bekannt()) return 0;
  return *(const volatile uint16_t *)FLASHSIZE_BASE;
}

void e1_chip_uid(uint32_t uid[3]) {
  if (!stm32f4_bekannt()) {
    uid[0] = uid[1] = uid[2] = 0;
    return;
  }
  const volatile uint32_t *p = (const volatile uint32_t *)UID_BASE;
  uid[0] = p[0];
  uid[1] = p[1];
  uid[2] = p[2];
}

/* ---- Interrupts ------------------------------------------------------- */

void SysTick_Handler(void);
void SysTick_Handler(void) { millis_zaehler = millis_zaehler + 1u; }

/* Jeder Absturz: Heizung aus und stehenbleiben (Watchdog folgt später). */
static void absturz(void) {
  __disable_irq();
  e1_heizung_sicher_aus();
  for (;;) {
  }
}

void NMI_Handler(void);
void HardFault_Handler(void);
void MemManage_Handler(void);
void BusFault_Handler(void);
void UsageFault_Handler(void);
void NMI_Handler(void) { absturz(); }
void HardFault_Handler(void) { absturz(); }
void MemManage_Handler(void) { absturz(); }
void BusFault_Handler(void) { absturz(); }
void UsageFault_Handler(void) { absturz(); }
