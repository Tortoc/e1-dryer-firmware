/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * Erste Gerätefirmware ("Lebenszeichen"): schaltet die Heizungsausgänge fest
 * aus, startet den Takt und meldet Chip- und Taktdaten über UART und den
 * RAM-Logpuffer. Steuert noch keine Heizung, keinen Lüfter, kein Display.
 */
#include <stdint.h>

#include "debug.h"
#include "plattform.h"
#include "stm32f4xx.h"

int main(void) {
  e1_plattform_init();

  e1_debug_text("\nE1-Firmware " E1_VERSION " (Lebenszeichen)\n");
  e1_debug_text("Takt: ");
  e1_debug_text(e1_taktquelle_name(e1_taktquelle()));
  e1_debug_text(", SYSCLK ");
  e1_debug_dez(SystemCoreClock);
  e1_debug_text(" Hz\nIDCODE 0x");
  e1_debug_hex(e1_chip_idcode(), 8);
  e1_debug_text(", Flash ");
  e1_debug_dez(e1_chip_flash_kib());
  e1_debug_text(" KiB\nUID ");
  uint32_t uid[3];
  e1_chip_uid(uid);
  for (unsigned i = 0; i < 3u; ++i) e1_debug_hex(uid[i], 8);
  e1_debug_text("\nHeizung PB8/PB9: fest aus\n");

  uint32_t naechste = e1_millis() + 1000u;
  for (;;) {
    if ((int32_t)(e1_millis() - naechste) >= 0) {
      naechste += 1000u;
      e1_debug_text("lebt ");
      e1_debug_dez(e1_millis() / 1000u);
      e1_debug_text(" s\n");
    }
    __WFI();
  }
}
