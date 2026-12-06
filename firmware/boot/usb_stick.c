/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "usb_stick.h"

#include "diskio.h"
#include "ff.h"
#include "host/hcd.h"
#include "plattform.h"
#include "stm32f4xx.h"
#include "stm32f4xx_ll_bus.h"
#include "stm32f4xx_ll_gpio.h"
#include "tusb.h"

#define LESEN_MS 3000u /* je SCSI-Befehl */

static volatile uint8_t geraet;      /* Adresse des Sticks, 0 = keiner */
static volatile bool fertig, erfolg; /* Ergebnis des laufenden Lesebefehls */
static FATFS fs;
static FIL datei;
static bool datei_offen;

/* ---- TinyUSB-Anbindung ----------------------------------------------------- */

uint32_t tusb_time_millis_api(void) { return e1_millis(); }

void OTG_FS_IRQHandler(void);
void OTG_FS_IRQHandler(void) { tusb_int_handler(0, true); }

void tuh_msc_mount_cb(uint8_t dev_addr) { geraet = dev_addr; }

void tuh_msc_umount_cb(uint8_t dev_addr) {
  if (geraet == dev_addr) geraet = 0;
}

void e1_usb_start(void) {
  LL_AHB1_GRP1_EnableClock(LL_AHB1_GRP1_PERIPH_GPIOA);
  const uint32_t pins = LL_GPIO_PIN_11 | LL_GPIO_PIN_12;
  LL_GPIO_SetPinSpeed(GPIOA, LL_GPIO_PIN_11, LL_GPIO_SPEED_FREQ_VERY_HIGH);
  LL_GPIO_SetPinSpeed(GPIOA, LL_GPIO_PIN_12, LL_GPIO_SPEED_FREQ_VERY_HIGH);
  LL_GPIO_SetAFPin_8_15(GPIOA, LL_GPIO_PIN_11, LL_GPIO_AF_10);
  LL_GPIO_SetAFPin_8_15(GPIOA, LL_GPIO_PIN_12, LL_GPIO_AF_10);
  LL_GPIO_SetPinPull(GPIOA, pins, LL_GPIO_PULL_NO);
  LL_GPIO_SetPinMode(GPIOA, LL_GPIO_PIN_11, LL_GPIO_MODE_ALTERNATE);
  LL_GPIO_SetPinMode(GPIOA, LL_GPIO_PIN_12, LL_GPIO_MODE_ALTERNATE);
  LL_AHB2_GRP1_EnableClock(LL_AHB2_GRP1_PERIPH_OTGFS);
  NVIC_SetPriority(OTG_FS_IRQn, 6);
  const tusb_rhport_init_t init = {.role = TUSB_ROLE_HOST, .speed = TUSB_SPEED_AUTO};
  tusb_init(0, &init);
}

void e1_usb_stopp(void) {
  NVIC_DisableIRQ(OTG_FS_IRQn);
  RCC->AHB2RSTR |= RCC_AHB2RSTR_OTGFSRST;
  RCC->AHB2RSTR &= ~RCC_AHB2RSTR_OTGFSRST;
  RCC->AHB2ENR &= ~RCC_AHB2ENR_OTGFSEN;
}

bool e1_usb_stick_da(void) { return geraet != 0; }

void e1_usb_bedienen(void) { tuh_task(); }

bool e1_usb_stick_warten(uint32_t anschluss_ms, uint32_t ms) {
  const uint32_t start = e1_millis();
  while (!geraet || !tuh_msc_ready(geraet)) {
    tuh_task();
    const uint32_t vergangen = e1_millis() - start;
    if (vergangen >= ms) return false;
    if (vergangen >= anschluss_ms && !hcd_port_connect_status(0)) return false;
  }
  return true;
}

/* ---- FatFs-Datenträger ------------------------------------------------------- */

static bool gelesen_cb(uint8_t dev_addr, const tuh_msc_complete_data_t *d) {
  (void)dev_addr;
  erfolg = d->csw->status == MSC_CSW_STATUS_PASSED;
  fertig = true;
  return true;
}

DSTATUS disk_status(BYTE pdrv) { return (pdrv == 0 && geraet) ? 0 : STA_NOINIT; }

DSTATUS disk_initialize(BYTE pdrv) { return disk_status(pdrv); }

DRESULT disk_read(BYTE pdrv, BYTE *buff, LBA_t sector, UINT count) {
  if (pdrv != 0 || !geraet) return RES_NOTRDY;
  if (tuh_msc_get_block_size(geraet, 0) != FF_MAX_SS) return RES_ERROR;
  fertig = false;
  if (!tuh_msc_read10(geraet, 0, buff, (uint32_t)sector, (uint16_t)count, gelesen_cb, 0)) {
    return RES_ERROR;
  }
  const uint32_t start = e1_millis();
  while (!fertig) {
    tuh_task();
    if (!geraet || e1_millis() - start > LESEN_MS) return RES_ERROR;
  }
  return erfolg ? RES_OK : RES_ERROR;
}

DRESULT disk_ioctl(BYTE pdrv, BYTE cmd, void *buff) {
  (void)buff;
  if (pdrv != 0 || !geraet) return RES_NOTRDY;
  return cmd == CTRL_SYNC ? RES_OK : RES_PARERR;
}

/* ---- Datei ------------------------------------------------------------------ */

bool e1_usb_datei_oeffnen(const char *name, uint32_t *groesse) {
  e1_usb_datei_schliessen();
  if (f_mount(&fs, "", 1) != FR_OK) return false;
  if (f_open(&datei, name, FA_READ) != FR_OK) return false;
  datei_offen = true;
  *groesse = (uint32_t)f_size(&datei);
  return true;
}

uint32_t e1_usb_datei_lesen(uint8_t *ziel, uint32_t n) {
  UINT gelesen = 0;
  if (!datei_offen || f_read(&datei, ziel, (UINT)n, &gelesen) != FR_OK) return 0;
  return (uint32_t)gelesen;
}

void e1_usb_datei_schliessen(void) {
  if (datei_offen) (void)f_close(&datei);
  datei_offen = false;
}
