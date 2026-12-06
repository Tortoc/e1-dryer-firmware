/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * Installationsprogramm für den eigenen Bootloader (Phase 3, boot/README.md).
 * Eine Anwendung für 0x08008000 mit eingebettetem e1_bootloader.bin, z. B.
 * per update.GZH über den Chitu-Bootloader installiert:
 *   1. Heizung und Lüfter aus.
 *   2. Ist der eingebettete Bootloader schon installiert → Meldung, warten.
 *   3. Sonst Sektor 0–1 löschen, schreiben, per Kennblock-CRC prüfen und
 *      neu starten. Der neue Bootloader installiert dann E1_FW.BIN vom Stick.
 * Fällt währenddessen der Strom aus (~1 s), hilft nur noch der
 * ROM-Bootloader (BOOT0).
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "boot_anzeige.h"
#include "debug.h"
#include "e1/kennblock.h"
#include "flash_intern.h"
#include "plattform.h"
#include "stm32f4xx.h"

#define BL_ADRESSE 0x08000000u
#define BL_PLATZ 0x8000u

extern const unsigned char e1_bootloader_bild[];
extern const unsigned long e1_bootloader_bild_groesse;

static void luefter_aus(void) {
  RCC->AHB1ENR |= RCC_AHB1ENR_GPIOBEN;
  (void)RCC->AHB1ENR;
  static const unsigned pins[] = {10, 12, 13, 14};
  for (unsigned i = 0; i < 4u; ++i) {
    GPIOB->BSRR = (1u << pins[i]) << 16;
    GPIOB->MODER = (GPIOB->MODER & ~(3u << (2u * pins[i]))) | (1u << (2u * pins[i]));
  }
}

static void warten_ms(uint32_t ms) {
  const uint32_t t = e1_millis();
  while (e1_millis() - t < ms) {
  }
}

__attribute__((noreturn)) static void stehen(uint16_t farbe, const char *z1, const char *z2) {
  ba_zeile(110, 3, farbe, z1);
  ba_zeile(150, 2, BA_WEISS, z2);
  e1_debug_text(z1);
  e1_debug_text(": ");
  e1_debug_text(z2);
  e1_debug_text("\n");
  for (;;) {
    __WFI();
  }
}

int main(void) {
  e1_plattform_init();
  luefter_aus();
  e1_debug_text("\nE1-Bootloader-Installation " E1_VERSION "\n");
  ba_init();
  ba_text_mitte(16, 3, BA_WEISS, "E1 BOOTLOADER");
  ba_text_mitte(48, 2, BA_GRAU, "INSTALLATION " E1_VERSION);

  const uint8_t *neu = (const uint8_t *)e1_bootloader_bild;
  const uint32_t groesse = (uint32_t)e1_bootloader_bild_groesse;
  e1_kennblock_t kb_neu, kb_alt;
  if (groesse > BL_PLATZ ||
      e1_kennblock_pruefen(neu, E1_BILD_BOOTLOADER, BL_ADRESSE, BL_PLATZ, &kb_neu) != E1_KB_OK) {
    stehen(BA_ROT, "EINGEBETTETER BOOTLOADER", "UNGUELTIG - NICHTS GEAENDERT");
  }
  if (e1_kennblock_pruefen((const uint8_t *)BL_ADRESSE, E1_BILD_BOOTLOADER, BL_ADRESSE, BL_PLATZ,
                           &kb_alt) == E1_KB_OK &&
      kb_alt.crc == kb_neu.crc) {
    ba_text_mitte(240, 2, BA_WEISS, "FUER DIE FIRMWARE: E1_FW.BIN");
    ba_text_mitte(264, 2, BA_WEISS, "AUF DEN STICK, NEU STARTEN");
    stehen(BA_GRUEN, "BOOTLOADER AKTUELL", kb_neu.version);
  }

  ba_zeile(110, 3, BA_GELB, "NICHT AUSSCHALTEN!");
  ba_zeile(150, 2, BA_WEISS, "SCHREIBE BOOTLOADER ...");
  ba_fortschritt(0);
  warten_ms(500);
  /* ~1 s ohne Bootloader: nichts dazwischen; bei Fehler bis zu 3 Versuche */
  bool ok = false;
  for (unsigned versuch = 0; versuch < 3u && !ok; ++versuch) {
    __disable_irq();
    ok = e1_flash_loeschen(BL_ADRESSE, groesse);
    for (uint32_t pos = 0; ok && pos < groesse; pos += 1024u) {
      const uint32_t n = groesse - pos < 1024u ? groesse - pos : 1024u;
      ok = e1_flash_schreiben(BL_ADRESSE + pos, neu + pos, n);
    }
    e1_flash_sperren();
    __enable_irq();
    ok = ok && e1_kennblock_pruefen((const uint8_t *)BL_ADRESSE, E1_BILD_BOOTLOADER, BL_ADRESSE,
                                    BL_PLATZ, &kb_alt) == E1_KB_OK;
  }
  ba_fortschritt(100);
  if (!ok) {
    /* Nicht neu starten: ohne Bootloader startet der Chip nicht mehr. */
    stehen(BA_ROT, "FEHLER BEIM SCHREIBEN", "NICHT AUSSCHALTEN - BOOT0 NOETIG");
  }
  ba_zeile(110, 3, BA_GRUEN, "BOOTLOADER INSTALLIERT");
  ba_zeile(150, 2, BA_WEISS, "NEUSTART ...");
  e1_debug_text("Bootloader installiert, Neustart\n");
  warten_ms(2000);
  NVIC_SystemReset();
}
