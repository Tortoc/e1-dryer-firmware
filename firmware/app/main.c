/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * Gerätefirmware E1: Plattform (Takt, Heizung aus, Debug), Geräte-HAL
 * (Display, Touch, Sensoren, Ausgänge, SPI-Flash), LVGL, Anwendung,
 * Watchdog. Für den allerersten Test gibt es e1_lebenszeichen.
 */
#include <stdint.h>

#include "debug.h"
#include "e1_app.h"
#include "e1_hal.h"
#include "hal_geraet.h"
#include "lvgl.h"
#include "plattform.h"
#include "stm32f4xx.h"

static e1_app_t app;

int main(void) {
  e1_plattform_init();
  e1_debug_text("\nE1-Firmware " E1_VERSION "\nTakt: ");
  e1_debug_text(e1_taktquelle_name(e1_taktquelle()));
  e1_debug_text(", IDCODE 0x");
  e1_debug_hex(e1_chip_idcode(), 8);
  e1_debug_text(", Flash ");
  e1_debug_dez(e1_chip_flash_kib());
  e1_debug_text(" KiB\n");

  e1_hal_geraet_init();
  lv_init();
  lv_tick_set_cb(e1_millis);
  e1_hal_anzeige_init();
  e1_app_init(&app, E1_VERSION);
  e1_debug_text(app.einst_geladen ? "Einstellungen geladen\n" : "Standardeinstellungen\n");
  e1_ui_startbild_zeigen(&app.ui, 2000);
  lv_refr_now(NULL);              /* erst zeichnen ... */
  e1_hal_hintergrundlicht(true);  /* ... dann Licht an (kein Datenmüll) */
  e1_hal_watchdog_starten();
  e1_hal_konsole_schreiben("Konsole bereit, \"hilfe\" zeigt alle Befehle\n> ");

  for (;;) {
    e1_app_schritt(&app);
    lv_timer_handler();
  }
}
