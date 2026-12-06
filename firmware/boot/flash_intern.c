/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "flash_intern.h"

#include "stm32f4xx.h"

/* Unterhalb nie schreiben: im Bootloader dessen eigene Sektoren 0–1. Nur
 * das Installationsprogramm (boot/installer.c) baut mit 0x08000000. */
#ifndef E1_FLASH_GESCHUETZT_BIS
#define E1_FLASH_GESCHUETZT_BIS 0x08008000u
#endif
#define GESCHUETZT_BIS E1_FLASH_GESCHUETZT_BIS
#define FLASH_ENDE 0x08080000u    /* 512 KiB (F401xE) */
#define FEHLER_BITS                                                                      \
  (FLASH_SR_OPERR | FLASH_SR_WRPERR | FLASH_SR_PGAERR | FLASH_SR_PGPERR | FLASH_SR_PGSERR | \
   FLASH_SR_RDERR)

static const uint32_t sektor_anfang[9] = {0x08000000, 0x08004000, 0x08008000,
                                          0x0800C000, 0x08010000, 0x08020000,
                                          0x08040000, 0x08060000, 0x08080000};

static bool warten(void) {
  for (uint32_t n = 0; n < 200000000u && (FLASH->SR & FLASH_SR_BSY); ++n) {
  }
  if (FLASH->SR & (FLASH_SR_BSY | FEHLER_BITS)) {
    FLASH->SR = FEHLER_BITS;
    return false;
  }
  return true;
}

static bool entsperren(void) {
  if (FLASH->CR & FLASH_CR_LOCK) {
    FLASH->KEYR = 0x45670123u;
    FLASH->KEYR = 0xCDEF89ABu;
  }
  FLASH->SR = FEHLER_BITS | FLASH_SR_EOP;
  return !(FLASH->CR & FLASH_CR_LOCK);
}

/* Daten-Cache nach dem Löschen/Schreiben verwerfen (alte Inhalte) */
static void cache_leeren(void) {
  FLASH->ACR &= ~(FLASH_ACR_DCEN | FLASH_ACR_ICEN);
  FLASH->ACR |= FLASH_ACR_DCRST | FLASH_ACR_ICRST;
  FLASH->ACR &= ~(FLASH_ACR_DCRST | FLASH_ACR_ICRST);
  FLASH->ACR |= FLASH_ACR_DCEN | FLASH_ACR_ICEN;
}

bool e1_flash_loeschen(uint32_t adresse, uint32_t laenge) {
  if (!laenge || adresse < GESCHUETZT_BIS || adresse + laenge > FLASH_ENDE ||
      adresse + laenge < adresse) {
    return false;
  }
  if (!entsperren() || !warten()) return false;
  bool ok = true;
  for (uint32_t s = 0; s < 8u && ok; ++s) {
    if (adresse < sektor_anfang[s + 1] && adresse + laenge > sektor_anfang[s]) {
      FLASH->CR = FLASH_CR_PSIZE_1 | FLASH_CR_SER | (s << FLASH_CR_SNB_Pos);
      FLASH->CR |= FLASH_CR_STRT;
      ok = warten();
      FLASH->CR = 0;
    }
  }
  cache_leeren();
  return ok;
}

bool e1_flash_schreiben(uint32_t adresse, const uint8_t *d, uint32_t n) {
  if ((adresse & 3u) || (n & 3u) || adresse < GESCHUETZT_BIS || adresse + n > FLASH_ENDE) {
    return false;
  }
  if (!entsperren() || !warten()) return false;
  FLASH->CR = FLASH_CR_PSIZE_1 | FLASH_CR_PG;
  bool ok = true;
  for (uint32_t i = 0; i < n && ok; i += 4u) {
    const uint32_t w = (uint32_t)d[i] | (uint32_t)d[i + 1] << 8 | (uint32_t)d[i + 2] << 16 |
                       (uint32_t)d[i + 3] << 24;
    *(volatile uint32_t *)(adresse + i) = w;
    ok = warten();
  }
  FLASH->CR = 0;
  cache_leeren();
  return ok;
}

void e1_flash_sperren(void) { FLASH->CR |= FLASH_CR_LOCK; }
