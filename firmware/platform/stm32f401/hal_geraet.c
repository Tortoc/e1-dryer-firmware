/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * Geräte-HAL des E1 (STM32F401). Pinbelegung aus hardware/PINBELEGUNG.md,
 * aus der Originalfirmware abgeleitet und noch NICHT am Gerät gemessen.
 *
 *  Display 8080/16 Bit: Daten PC0–PC15, RD PA1, WR PA2, RS PA4,
 *                       Hintergrundlicht PA0 (Original: 0 beim Init, dann 1)
 *  Touch XPT2046:       CS fest GND (am Gerät; PH1 = OSC_OUT), CLK PB2,
 *                       MOSI PA3, MISO PA6
 *  Sensor Box 1:        SCL PA5, SDA PA15 (Open-Drain)
 *  Sensor Box 2:        SCL PA7, SDA PA8 (Open-Drain)
 *  Heizung:             PB8 (Box 1), PB9 (Box 2), 1 = an
 *  Lüfter:              PB12 (Box 1), PB14 (Box 2), Software-PWM 100 Hz
 *  Kühlkörper-Lüfter:   PB13 (am Gerät bestätigt, Steuerung in e1_app.c)
 *  PB10:                fest 0 (Lüfter-Steckplatz unbestückt)
 *  SPI-Flash:           SPI3 PB3/PB4/PB5 (AF6), CS PB6
 *  Box-Schalter:        PA14 (Box 1), PA13 (Box 2) – zugleich SWD! Mit
 *                       E1_BOX_SCHALTER, ab E1_SWD_FENSTER_MS nach dem Start;
 *                       sonst gelten Boxen als vorhanden.
 */
#include "hal_geraet.h"

#include "debug.h"
#include "e1/heiztakt.h"
#include "e1/i2c_soft.h"
#include "e1/kennblock.h"
#include "e1/xpt2046.h"
#include "lcd_geraet.h"
#include "e1_hal.h"
#include "lvgl.h"
#include "plattform.h"
#include "stm32f4xx.h"
#include "stm32f4xx_ll_bus.h"
#include "stm32f4xx_ll_iwdg.h"
#include "stm32f4xx_ll_spi.h"

#define BIT(n) (1u << (n))

/* ---- GPIO-Hilfen ------------------------------------------------------------ */

static void pin_modus(GPIO_TypeDef *g, unsigned pin, uint32_t modus, bool open_drain,
                      uint32_t pull, uint32_t tempo) {
  g->MODER = (g->MODER & ~(3u << (2u * pin))) | (modus << (2u * pin));
  g->OTYPER = (g->OTYPER & ~BIT(pin)) | (open_drain ? BIT(pin) : 0u);
  g->PUPDR = (g->PUPDR & ~(3u << (2u * pin))) | (pull << (2u * pin));
  g->OSPEEDR = (g->OSPEEDR & ~(3u << (2u * pin))) | (tempo << (2u * pin));
}
#define EIN 0u
#define AUS 1u
#define AF 2u
#define KEIN_PULL 0u
#define PULL_UP 1u
#define LANGSAM 0u
#define SCHNELL 2u

static void setzen(GPIO_TypeDef *g, unsigned pin, bool hoch) {
  g->BSRR = hoch ? BIT(pin) : BIT(pin) << 16;
}

static void pin_af(GPIO_TypeDef *g, unsigned pin, uint32_t af) {
  volatile uint32_t *r = &g->AFR[pin / 8u];
  *r = (*r & ~(0xFu << (4u * (pin % 8u)))) | (af << (4u * (pin % 8u)));
}

/* ---- Ausgänge (TIM4, 10 kHz) ------------------------------------------------- */

static volatile uint16_t heiz_soll[2];
/* Restfrist in Schwingungspaketen (10 ms); 0 = kein frischer Wert → aus.
 * Bewusst unabhängig vom SysTick gezählt. */
#define HEIZ_FRIST_PAKETE 100u
static volatile uint8_t heiz_frist[2];
static volatile uint8_t luefter_soll[2];
static e1_heiztakt_t heiztakt[2];
static volatile uint32_t isr_zaehler; /* auch Lebenszeichen für den Watchdog */

void TIM4_IRQHandler(void);
void TIM4_IRQHandler(void) {
  TIM4->SR = ~TIM_SR_UIF;
  const uint32_t phase = isr_zaehler % 100u;
  ++isr_zaehler;
  setzen(GPIOB, 12, phase < luefter_soll[0]);
  setzen(GPIOB, 14, phase < luefter_soll[1]);
  if (phase == 0u) { /* alle 10 ms: Schwingungspaket für die Triacs */
    for (unsigned k = 0; k < 2u; ++k) {
      uint16_t p = heiz_soll[k];
      const uint8_t frist = heiz_frist[k];
      if (frist == 0u) {
        p = 0; /* kein frischer Wert seit 1 s: aus */
      } else {
        heiz_frist[k] = (uint8_t)(frist - 1u);
      }
      setzen(GPIOB, k == 0u ? 8u : 9u, e1_heiztakt_schritt(&heiztakt[k], p));
    }
  }
}

static void ausgaenge_init(void) {
  /* PB8/PB9 sind seit e1_plattform_init Ausgang und 0 */
  for (unsigned pin = 10; pin <= 14u; ++pin) {
    if (pin == 11u) continue;
    setzen(GPIOB, pin, false);
    pin_modus(GPIOB, pin, AUS, false, KEIN_PULL, LANGSAM);
  }
  LL_APB1_GRP1_EnableClock(LL_APB1_GRP1_PERIPH_TIM4);
  TIM4->PSC = SystemCoreClock / 1000000u - 1u; /* APB1-Timertakt = SYSCLK */
  TIM4->ARR = 99u;                             /* 1 MHz / 100 = 10 kHz */
  TIM4->DIER = TIM_DIER_UIE;
  TIM4->EGR = TIM_EGR_UG;
  TIM4->SR = 0;
  NVIC_SetPriority(TIM4_IRQn, 5);
  NVIC_EnableIRQ(TIM4_IRQn);
  TIM4->CR1 = TIM_CR1_CEN;
}

void e1_hal_heizung(unsigned k, uint16_t promille) {
  if (k >= 2u) return;
  heiz_soll[k] = promille;
  heiz_frist[k] = HEIZ_FRIST_PAKETE; /* nach dem Wert (ISR unterbricht nur uns) */
}

void e1_hal_luefter(unsigned k, uint8_t prozent) {
  if (k < 2u) luefter_soll[k] = prozent > 100u ? 100u : prozent;
}

/* ---- Sensoren (Software-I²C) ------------------------------------------------- */

typedef struct {
  unsigned scl, sda;
} sensor_pins_t;
static const sensor_pins_t sensor_pins[2] = {{5, 15}, {7, 8}};
static bool sensor_konfiguriert[2];

static void s_scl(void *c, bool h) { setzen(GPIOA, ((const sensor_pins_t *)c)->scl, h); }
static void s_sda(void *c, bool h) { setzen(GPIOA, ((const sensor_pins_t *)c)->sda, h); }
static bool s_sda_lesen(void *c) { return (GPIOA->IDR & BIT(((const sensor_pins_t *)c)->sda)) != 0u; }
static void s_warten(void *c) {
  (void)c;
  e1_warten_us(5);
}

static e1_i2c_t sensor_bus(unsigned k) {
  e1_i2c_t b = {s_scl, s_sda, s_sda_lesen, s_warten, (void *)&sensor_pins[k]};
  return b;
}

static void sensoren_init(void) {
  for (unsigned k = 0; k < 2u; ++k) {
    setzen(GPIOA, sensor_pins[k].scl, true);
    setzen(GPIOA, sensor_pins[k].sda, true);
    pin_modus(GPIOA, sensor_pins[k].scl, AUS, false, PULL_UP, LANGSAM);
    pin_modus(GPIOA, sensor_pins[k].sda, AUS, true, KEIN_PULL, LANGSAM);
    sensor_konfiguriert[k] = false;
  }
}

bool e1_hal_sensor_ausloesen(unsigned k) {
  if (k >= 2u) return false;
  const e1_i2c_t b = sensor_bus(k);
  if (!sensor_konfiguriert[k]) {
    e1_i2c_freigeben(&b);
    sensor_konfiguriert[k] = e1_hdc_konfigurieren(&b);
    if (!sensor_konfiguriert[k]) return false;
  }
  if (!e1_hdc_ausloesen(&b)) {
    sensor_konfiguriert[k] = false;
    return false;
  }
  return true;
}

bool e1_hal_sensor_abholen(unsigned k, uint8_t roh[4]) {
  if (k >= 2u || !sensor_konfiguriert[k]) return false;
  const e1_i2c_t b = sensor_bus(k);
  if (!e1_hdc_abholen(&b, roh)) {
    sensor_konfiguriert[k] = false; /* beim nächsten Auslösen neu einrichten */
    return false;
  }
  return true;
}

/* ---- Box-Schalter ------------------------------------------------------------- */

/* SWD-Fenster: Die Box-Schalter werden erst E1_SWD_FENSTER_MS nach dem Start
 * gelesen; bis dahin bleibt SWD frei (zum Flashen: Gerät neu starten) und die
 * Boxen gelten als vorhanden. 0 = sofort (wie Original, Standard seit 0.17.6). */
#ifndef E1_SWD_FENSTER_MS
#define E1_SWD_FENSTER_MS 0u
#endif
#ifdef E1_BOX_SCHALTER
static bool box_aktiv;

static void box_aktivieren(void) {
  /* Achtung: ab hier kein SWD mehr (PA13/PA14 werden Eingänge). */
  pin_modus(GPIOA, 14, EIN, false, PULL_UP, LANGSAM);
  pin_modus(GPIOA, 13, EIN, false, PULL_UP, LANGSAM);
  box_aktiv = true;
  e1_debug_text("Box-Schalter aktiv (SWD abgeschaltet)\n");
  e1_warten_us(20); /* Pull-ups einschwingen lassen */
}
#endif

static void box_init(void) {
#ifdef E1_BOX_SCHALTER
  if (E1_SWD_FENSTER_MS == 0u) {
    box_aktivieren();
  } else {
    char t[64];
    lv_snprintf(t, sizeof t, "Box-Schalter ab %u s, bis dahin SWD frei\n",
                (unsigned)(E1_SWD_FENSTER_MS / 1000u));
    e1_debug_text(t);
  }
#else
  e1_debug_text("Box-Schalter nicht gelesen (Entwicklungsbuild, SWD bleibt)\n");
#endif
}

bool e1_hal_box(unsigned k) {
#ifdef E1_BOX_SCHALTER
  if (!box_aktiv) {
#if E1_SWD_FENSTER_MS > 0
    if (e1_millis() < E1_SWD_FENSTER_MS) return true;
#endif
    box_aktivieren();
  }
  /* gesetztes Bit = Box fehlt (Original 0x0802a6a0) */
  const unsigned pin = k == 0u ? 14u : 13u;
  return (GPIOA->IDR & BIT(pin)) == 0u;
#else
  (void)k;
  return true;
#endif
}

/* ---- SPI-Flash (W25Q32) ------------------------------------------------------- */

#define FLASH_EINST_ANFANG 0x3FE000u
#define FLASH_EINST_ENDE 0x400000u
static bool flash_da;
static uint32_t flash_jedec;
static uint8_t flash_status; /* Statusregister 1: Bit 2..6 = Schreibschutz (BP/TB/SEC) */

static void f_cs(bool hoch) { setzen(GPIOB, 6, hoch); }

static uint8_t f_tausch(uint8_t w) {
  for (uint32_t n = 0; n < 100000u && !LL_SPI_IsActiveFlag_TXE(SPI3); ++n) {
  }
  LL_SPI_TransmitData8(SPI3, w);
  for (uint32_t n = 0; n < 100000u && !LL_SPI_IsActiveFlag_RXNE(SPI3); ++n) {
  }
  return LL_SPI_ReceiveData8(SPI3);
}

static void f_adresse(uint8_t befehl, uint32_t adr) {
  (void)f_tausch(befehl);
  (void)f_tausch((uint8_t)(adr >> 16));
  (void)f_tausch((uint8_t)(adr >> 8));
  (void)f_tausch((uint8_t)adr);
}

static bool f_warten_frei(uint32_t max_ms) {
  const uint32_t start = e1_millis();
  do {
    f_cs(false);
    (void)f_tausch(0x05);
    const uint8_t status = f_tausch(0xFF);
    f_cs(true);
    if ((status & 1u) == 0u) return true;
  } while (e1_millis() - start < max_ms);
  return false;
}

static void f_schreibfreigabe(void) {
  f_cs(false);
  (void)f_tausch(0x06);
  f_cs(true);
}

static void flash_init(void) {
  f_cs(true);
  pin_modus(GPIOB, 6, AUS, false, PULL_UP, SCHNELL);
  for (unsigned pin = 3; pin <= 5u; ++pin) {
    pin_af(GPIOB, pin, 6);
    pin_modus(GPIOB, pin, AF, false, KEIN_PULL, SCHNELL);
  }
  LL_APB1_GRP1_EnableClock(LL_APB1_GRP1_PERIPH_SPI3);
  LL_SPI_Disable(SPI3);
  LL_SPI_SetMode(SPI3, LL_SPI_MODE_MASTER);
  LL_SPI_SetBaudRatePrescaler(SPI3, LL_SPI_BAUDRATEPRESCALER_DIV4);
  LL_SPI_SetClockPolarity(SPI3, LL_SPI_POLARITY_LOW);
  LL_SPI_SetClockPhase(SPI3, LL_SPI_PHASE_1EDGE);
  LL_SPI_SetTransferBitOrder(SPI3, LL_SPI_MSB_FIRST);
  LL_SPI_SetDataWidth(SPI3, LL_SPI_DATAWIDTH_8BIT);
  LL_SPI_SetNSSMode(SPI3, LL_SPI_NSS_SOFT);
  LL_SPI_SetTransferDirection(SPI3, LL_SPI_FULL_DUPLEX);
  LL_SPI_Enable(SPI3);

  f_cs(false);
  (void)f_tausch(0x9F);
  const uint32_t id = ((uint32_t)f_tausch(0xFF) << 16) | ((uint32_t)f_tausch(0xFF) << 8) |
                      f_tausch(0xFF);
  f_cs(true);
  flash_jedec = id;
  f_cs(false);
  (void)f_tausch(0x05);
  flash_status = f_tausch(0xFF);
  f_cs(true);
  /* Hersteller gültig und mindestens 4 MiB (Kapazitätsbyte >= 0x16) */
  flash_da = (id >> 16) != 0x00u && (id >> 16) != 0xFFu && (id & 0xFFu) >= 0x16u;
  e1_debug_text("SPI-Flash JEDEC 0x");
  e1_debug_hex(id, 6);
  e1_debug_text(flash_da ? " ok" : " FEHLT – Einstellungen werden nicht gespeichert");
  e1_debug_text(", Status 0x");
  e1_debug_hex(flash_status, 2);
  e1_debug_text((flash_status & 0x7Cu) ? " (Schreibschutz gesetzt!)\n" : "\n");
}

static bool einst_bereich(uint32_t adr, uint32_t n) {
  return adr >= FLASH_EINST_ANFANG && adr + n <= FLASH_EINST_ENDE && adr + n >= adr;
}

bool e1_hal_flash_lesen(uint32_t adr, uint8_t *ziel, uint32_t n) {
  if (!flash_da || adr + n > FLASH_EINST_ENDE) return false;
  f_cs(false);
  f_adresse(0x03, adr);
  for (uint32_t i = 0; i < n; ++i) ziel[i] = f_tausch(0xFF);
  f_cs(true);
  return true;
}

/* Schreiben und Löschen nur im Einstellungsbereich: Chitu-Daten bleiben unberührt. */
static bool flash_schreiben(uint32_t adr, const uint8_t *quelle, uint32_t n) {
  while (n > 0u) {
    uint32_t teil = 256u - (adr & 0xFFu);
    if (teil > n) teil = n;
    f_schreibfreigabe();
    f_cs(false);
    f_adresse(0x02, adr);
    for (uint32_t i = 0; i < teil; ++i) (void)f_tausch(quelle[i]);
    f_cs(true);
    if (!f_warten_frei(20)) return false;
    adr += teil;
    quelle += teil;
    n -= teil;
  }
  return true;
}

bool e1_hal_flash_schreiben(uint32_t adr, const uint8_t *quelle, uint32_t n) {
  return flash_da && einst_bereich(adr, n) && flash_schreiben(adr, quelle, n);
}

static bool sprach_bereich(uint32_t adr, uint32_t n) {
  return adr >= 0x3F2000u && adr <= FLASH_EINST_ANFANG && n <= FLASH_EINST_ANFANG - adr;
}
bool e1_hal_sprachflash_lesen(uint32_t adr, uint8_t *ziel, uint32_t n) {
  return sprach_bereich(adr, n) && e1_hal_flash_lesen(adr, ziel, n);
}
bool e1_hal_sprachflash_schreiben(uint32_t adr, const uint8_t *quelle, uint32_t n) {
  return flash_da && sprach_bereich(adr, n) && flash_schreiben(adr, quelle, n);
}
bool e1_hal_sprachflash_loeschen(uint32_t adr) {
  if (!flash_da || (adr & 0xfffu) || !sprach_bereich(adr, 4096u)) return false;
  f_schreibfreigabe();
  f_cs(false);
  f_adresse(0x20, adr);
  f_cs(true);
  return f_warten_frei(600);
}

bool e1_hal_flash_loeschen(uint32_t sektor_adr) {
  if (!flash_da || !einst_bereich(sektor_adr, 4096) || (sektor_adr & 0xFFFu) != 0u) return false;
  f_schreibfreigabe();
  f_cs(false);
  f_adresse(0x20, sektor_adr);
  f_cs(true);
  return f_warten_frei(600);
}

bool e1_hal_flash_vorhanden(void) { return flash_da; }

/* ---- Display (lcd_geraet.c) ---------------------------------------------------- */

static void lcd_init(void) {
  e1_lcd_geraet_init();
  e1_debug_text("Display ID 0x");
  e1_debug_hex(e1_lcd_geraet_id(), 4);
  e1_debug_text(" -> ");
  e1_debug_text(e1_lcd_name(e1_lcd_geraet_typ()));
  e1_debug_text(e1_lcd_geraet_typ() == E1_LCD_UNBEKANNT ? " (gleiche Startsequenz)\n" : "\n");
}

e1_lcd_typ_t e1_hal_lcd_typ(void) { return e1_lcd_geraet_typ(); }

static void lcd_ausgeben(lv_display_t *d, const lv_area_t *a, uint8_t *pixel) {
  e1_lcd_fenster(e1_lcd_geraet_bus(), (uint16_t)a->x1, (uint16_t)a->y1, (uint16_t)a->x2,
                 (uint16_t)a->y2);
  const uint32_t n = (uint32_t)(a->x2 - a->x1 + 1) * (uint32_t)(a->y2 - a->y1 + 1);
  e1_lcd_geraet_pixel((const uint16_t *)(const void *)pixel, n);
  lv_display_flush_ready(d);
}

/* ---- Touch (XPT2046) ------------------------------------------------------------ */

static bool touch_da;
static e1_touch_kal_t touch_kal;

static bool touch_cs_ph1;
static void t_cs(void *c, bool h) {
  (void)c;
  if (touch_cs_ph1) setzen(GPIOH, 1, h);
}
static void t_clk(void *c, bool h) {
  (void)c;
  setzen(GPIOB, 2, h);
}
static void t_mosi(void *c, bool h) {
  (void)c;
  setzen(GPIOA, 3, h);
}
static bool t_miso(void *c) {
  (void)c;
  return (GPIOA->IDR & BIT(6)) != 0u;
}
static void t_warten(void *c) {
  (void)c;
  e1_warten_us(1);
}
static const e1_xpt_bus_t touch_bus = {t_cs, t_clk, t_mosi, t_miso, t_warten, NULL};

/*
 * Am Gerät (2026-11-17): Y1 ist ein Quarz, PH1 also OSC_OUT und kein GPIO;
 * der XPT2046-CS liegt offenbar fest auf GND (Temperaturkanal antwortet ohne
 * CS-Steuerung). PH1 wird nur bei HSE-Bypass/HSI als CS genutzt.
 */
static void touch_init(void) {
  e1_touch_kal_standard(&touch_kal);
  touch_cs_ph1 = e1_taktquelle() != E1_TAKT_HSE_QUARZ;
  if (touch_cs_ph1) {
    LL_AHB1_GRP1_EnableClock(LL_AHB1_GRP1_PERIPH_GPIOH);
    setzen(GPIOH, 1, true);
    pin_modus(GPIOH, 1, AUS, false, PULL_UP, LANGSAM);
  }
  setzen(GPIOB, 2, false);
  pin_modus(GPIOB, 2, AUS, false, PULL_UP, LANGSAM);
  setzen(GPIOA, 3, false);
  pin_modus(GPIOA, 3, AUS, false, PULL_UP, LANGSAM);
  pin_modus(GPIOA, 6, EIN, false, PULL_UP, LANGSAM);
  /* Anwesenheit: Temperaturkanal TEMP0 (0x84) liefert bei vorhandenem Chip
   * einen Wert zwischen den Extremen, ohne Chip 0 oder 0xFFF. */
  t_cs(NULL, false);
  const uint16_t temp0 = e1_xpt_messen(&touch_bus, 0x84);
  t_cs(NULL, true);
  touch_da = temp0 > 0u && temp0 < 0x0FFFu;
  char t[80];
  lv_snprintf(t, sizeof t, "Touch XPT2046 (CS %s): TEMP0 %u -> %s\n",
              touch_cs_ph1 ? "PH1" : "fest", temp0, touch_da ? "da" : "fehlt");
  e1_debug_text(t);
}

bool e1_hal_touch_vorhanden(void) { return touch_da; }

void e1_hal_touch_kalibrierung(const e1_touch_kal_t *k) { touch_kal = *k; }

bool e1_hal_touch_roh(uint16_t *x, uint16_t *y) {
  return touch_da && e1_xpt_lesen(&touch_bus, x, y);
}

bool e1_hal_touch_kalibrierung_noetig(void) { return touch_da; }

static void touch_lesen(lv_indev_t *eingabe, lv_indev_data_t *daten) {
  (void)eingabe;
  static lv_point_t letzter;
  uint16_t rx, ry;
  if (e1_hal_touch_roh(&rx, &ry)) {
    e1_punkt_t p = e1_touch_kal_anwenden(&touch_kal, (e1_punkt_t){rx, ry});
    if (p.x < 0) p.x = 0;
    if (p.y < 0) p.y = 0;
    if (p.x > (int32_t)E1_LCD_BREITE - 1) p.x = (int32_t)E1_LCD_BREITE - 1;
    if (p.y > (int32_t)E1_LCD_HOEHE - 1) p.y = (int32_t)E1_LCD_HOEHE - 1;
    letzter.x = p.x;
    letzter.y = p.y;
    daten->state = LV_INDEV_STATE_PRESSED;
  } else {
    daten->state = LV_INDEV_STATE_RELEASED;
  }
  daten->point = letzter;
}

/* ---- Watchdog ------------------------------------------------------------------- */

static bool watchdog_an;

void e1_hal_watchdog_starten(void) {
  DBGMCU->APB1FZ |= DBGMCU_APB1_FZ_DBG_IWDG_STOP; /* steht beim Debuggen */
  LL_IWDG_Enable(IWDG);
  LL_IWDG_EnableWriteAccess(IWDG);
  /* LSI 32 kHz nominal (F401: 17..47 kHz) -> 1 ms Takt; 2000 = 2 s nominal,
   * mindestens 1,36 s. Längste Blockade: Sektor löschen <= 0,6 s + Zeichnen. */
  LL_IWDG_SetPrescaler(IWDG, LL_IWDG_PRESCALER_32);
  LL_IWDG_SetReloadCounter(IWDG, 2000);
  for (uint32_t n = 0; n < 1000000u && !LL_IWDG_IsReady(IWDG); ++n) {
  }
  LL_IWDG_ReloadCounter(IWDG);
  watchdog_an = true;
}

/* Nur füttern, wenn auch der Heizungs-Interrupt (TIM4) läuft: Steht er,
 * bliebe PB8/PB9 auf dem letzten Pegel, auch wenn der Regler 0 ausgibt. */
void e1_hal_watchdog(void) {
  static uint32_t zuletzt;
  const uint32_t z = isr_zaehler;
  if (watchdog_an && z != zuletzt) LL_IWDG_ReloadCounter(IWDG);
  zuletzt = z;
}

/* ---- Diagnose ---------------------------------------------------------------------- */

static bool sonder[2];

void e1_hal_sonderausgang(unsigned nr, bool an) {
  if (nr >= 2u) return;
  sonder[nr] = an;
  setzen(GPIOB, nr == 0u ? 10u : 13u, an);
}

void e1_hal_diagnose(char *puffer, unsigned groesse) {
  lv_snprintf(puffer, groesse,
              "%s, IDCODE %08x, Flash %u KiB\n"
              "Display %s (ID %04x), SPI-Flash %06x %s, SR %02x\n"
              "Touch %s, Box-Schalter %s, PB10 %s, PB13 %s\n",
              e1_taktquelle_name(e1_taktquelle()), (unsigned)e1_chip_idcode(),
              (unsigned)e1_chip_flash_kib(), e1_lcd_name(e1_lcd_geraet_typ()), e1_lcd_geraet_id(),
              (unsigned)flash_jedec, flash_da ? "ok" : "fehlt", flash_status,
              touch_da ? "XPT2046" : "fehlt",
#ifdef E1_BOX_SCHALTER
              box_aktiv ? "aktiv" : "ab Fenster-Ende",
#else
              "aus (SWD)",
#endif
              sonder[0] ? "an" : "aus", sonder[1] ? "an" : "aus");
}

/* ---- Konsole (USART1, debug.c) ---------------------------------------------------- */

int e1_hal_konsole_lesen(void) {
  const int c = e1_debug_empfangen();
  if (c != E1_DEBUG_RX_VERLUST) return c;
  /* Fehlerart mitschreiben (Diagnose, 2026-12-06); der ESP ignoriert die Zeile */
  char t[96];
  lv_snprintf(t, sizeof t, "\n# RX ORE=%lu FE=%lu NE=%lu voll=%lu\n",
              (unsigned long)e1_debug_rx_ore, (unsigned long)e1_debug_rx_fe,
              (unsigned long)e1_debug_rx_ne, (unsigned long)e1_debug_rx_voll);
  e1_debug_uart_text(t);
  return E1_HAL_KONSOLE_FEHLER;
}

void e1_hal_konsole_schreiben(const char *text) { e1_debug_uart_text(text); }

/* ---- Neustart ---------------------------------------------------------------------- */

bool e1_hal_eigener_bootloader(void) {
  e1_kennblock_t kb;
  return e1_kennblock_lesen((const uint8_t *)(FLASH_BASE + E1_KENNBLOCK_OFFSET),
                            E1_BILD_BOOTLOADER, FLASH_BASE, 0x8000u, &kb) == E1_KB_OK;
}

/* Kennblock dieses Abbilds (kennblock_bild.c); adresse = Startadresse. */
extern const e1_kennblock_t e1_kennblock;

e1_kb_ergebnis_t e1_hal_bild_pruefen(e1_kennblock_t *kb) {
  const uint32_t start = e1_kennblock.adresse;
  return e1_kennblock_pruefen((const uint8_t *)start, E1_BILD_ANWENDUNG, start,
                              FLASH_BASE + 0x80000u - start, kb);
}

void e1_hal_neustart(void) {
  __disable_irq();
  e1_heizung_sicher_aus();
  GPIOB->BSRR = (BIT(12) | BIT(14)) << 16; /* Lüfter aus */
  NVIC_SystemReset();
}

/* ---- Zeit ------------------------------------------------------------------------ */

uint32_t e1_hal_millis(void) { return e1_millis(); }

/* ---- Gesamt ------------------------------------------------------------------------ */

void e1_hal_geraet_init(void) {
  LL_AHB1_GRP1_EnableClock(LL_AHB1_GRP1_PERIPH_GPIOA);
  LL_AHB1_GRP1_EnableClock(LL_AHB1_GRP1_PERIPH_GPIOB);
  LL_AHB1_GRP1_EnableClock(LL_AHB1_GRP1_PERIPH_GPIOC);
  if (RCC->CSR & RCC_CSR_IWDGRSTF) e1_debug_text("Letzter Neustart durch Watchdog!\n");
  RCC->CSR |= RCC_CSR_RMVF;

  ausgaenge_init();
  sensoren_init();
  flash_init();
  lcd_init();
  touch_init();
  box_init();
}

void e1_hal_anzeige_init(void) {
  static uint8_t puffer[E1_LCD_BREITE * 10u * 2u];
  lv_display_t *d = lv_display_create(E1_LCD_BREITE, E1_LCD_HOEHE);
  lv_display_set_color_format(d, LV_COLOR_FORMAT_RGB565);
  lv_display_set_buffers(d, puffer, NULL, sizeof puffer, LV_DISPLAY_RENDER_MODE_PARTIAL);
  lv_display_set_flush_cb(d, lcd_ausgeben);
  lv_indev_t *eingabe = lv_indev_create();
  lv_indev_set_type(eingabe, LV_INDEV_TYPE_POINTER);
  lv_indev_set_read_cb(eingabe, touch_lesen);
}

void e1_hal_hintergrundlicht(bool an) { e1_lcd_geraet_licht(an); }
