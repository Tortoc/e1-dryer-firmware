/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * Eigener Bootloader des E1 (Sektor 0–1, 0x08000000–0x08007FFF), ersetzt den
 * Chitu-Bootloader. Ablauf (boot/README.md):
 *   1. Heizung und Lüfter sofort aus (e1_plattform_init, dann PB10–PB14).
 *   2. Update per USB-Stick (E1_FW.BIN): Datei erst vollständig prüfen,
 *      dann löschen, schreiben und per Kennblock-CRC im Flash bestätigen.
 *   3. Anwendung ab 0x08008000 per Kennblock (Kennung, Länge, CRC-32)
 *      prüfen und starten; sonst Meldung auf dem Display und warten.
 * Der ROM-Bootloader von ST (BOOT0) bleibt davon unberührt immer erreichbar.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "boot_anzeige.h"
#include "debug.h"
#include "e1/kennblock.h"
#include "flash_intern.h"
#include "lcd_geraet.h"
#include "plattform.h"
#include "stm32f4xx.h"
#include "usb_stick.h"

#define APP_ADRESSE 0x08008000u
#define FLASH_BASIS 0x08000000u
#define DATEI "E1_FW.BIN"
/* Stick: ohne angeschlossenes Gerät nach 400 ms weiter, sonst bis 4 s
 * auf das Einbinden warten (langsame Sticks). */
#define ANSCHLUSS_MS 400u
#define STICK_MS 4000u
#define BLOCK 4096u

static uint8_t block[BLOCK] __attribute__((aligned(4)));
static bool anzeige_an;

/* Lüfter (PB12/PB14), Kühlkörper-Lüfter (PB13), PB10: definiert aus. */
static void luefter_aus(void) {
  RCC->AHB1ENR |= RCC_AHB1ENR_GPIOBEN;
  (void)RCC->AHB1ENR;
  const uint32_t pins = (1u << 10) | (1u << 12) | (1u << 13) | (1u << 14);
  GPIOB->BSRR = pins << 16;
  for (unsigned p = 10; p <= 14u; ++p) {
    if (!(pins & (1u << p))) continue;
    GPIOB->MODER = (GPIOB->MODER & ~(3u << (2u * p))) | (1u << (2u * p));
  }
}

/* Platz für die Anwendung bis Flash-Ende (bei unbekanntem Chip 256 KiB). */
static uint32_t app_platz(void) {
  uint32_t kib = e1_chip_flash_kib();
  if (kib == 0u || kib > 1024u) kib = 256u;
  return kib * 1024u - (APP_ADRESSE - FLASH_BASIS);
}

/* Übergabe wie ein Reset: Interrupts aus, SysTick/NVIC zurück, VTOR und
 * Stack der Anwendung. Die Anwendung räumt den Rest selbst auf
 * (nach_bootloader_aufraeumen in plattform.c). */
__attribute__((noreturn)) static void springen(uint32_t adresse) {
  const uint32_t *v = (const uint32_t *)adresse;
  __disable_irq();
  SysTick->CTRL = 0;
  SCB->ICSR = SCB_ICSR_PENDSTCLR_Msk;
  for (unsigned i = 0; i < sizeof NVIC->ICER / sizeof NVIC->ICER[0]; ++i) {
    NVIC->ICER[i] = 0xFFFFFFFFu;
    NVIC->ICPR[i] = 0xFFFFFFFFu;
  }
  SCB->VTOR = adresse;
  __DSB();
  __ISB();
  __set_MSP(v[0]);
  ((void (*)(void))v[1])();
  for (;;) {
  }
}

static void kopf(void) {
  ba_text_mitte(16, 3, BA_WEISS, "E1 BOOTLOADER");
  ba_text_mitte(48, 2, BA_GRAU, E1_VERSION);
}

static void anzeige(void) {
  if (anzeige_an) return;
  ba_init();
  kopf();
  anzeige_an = true;
}

static void meldung(uint16_t farbe, const char *zeile1, const char *zeile2) {
  anzeige();
  ba_zeile(110, 3, farbe, zeile1);
  ba_zeile(150, 2, BA_WEISS, zeile2 ? zeile2 : "");
  e1_debug_text(zeile1);
  e1_debug_text(zeile2 ? ": " : "\n");
  if (zeile2) {
    e1_debug_text(zeile2);
    e1_debug_text("\n");
  }
}

static bool app_pruefen(e1_kennblock_t *kb) {
  return e1_kennblock_pruefen((const uint8_t *)APP_ADRESSE, E1_BILD_ANWENDUNG, APP_ADRESSE,
                              app_platz(), kb) == E1_KB_OK;
}

/* Datei vollständig lesen und prüfen (noch nichts schreiben). */
static e1_kb_ergebnis_t datei_pruefen(uint32_t groesse, e1_kennblock_t *kb) {
  e1_bildpruef_t p;
  e1_bildpruef_start(&p, groesse);
  for (;;) {
    const uint32_t n = e1_usb_datei_lesen(block, BLOCK);
    if (!n) break;
    e1_bildpruef_daten(&p, block, n);
    ba_fortschritt(groesse ? (unsigned)((uint64_t)p.pos * 30u / groesse) : 0u);
  }
  return e1_bildpruef_ende(&p, E1_BILD_ANWENDUNG, APP_ADRESSE, app_platz(), kb);
}

/* Geprüfte Datei schreiben (zweiter Lesedurchgang), dann Flash prüfen.
 * Vor dem Löschen muss die erneut geöffnete Datei dieselbe Größe und im
 * ersten Block denselben Kennblock (Länge, CRC) haben wie die geprüfte;
 * sonst bleibt die alte Anwendung unangetastet (Review-Befund 7). Wird die
 * Datei erst während des Schreibens verändert, verhindert die CRC-Prüfung
 * den Start, die alte Anwendung ist dann aber verloren. */
static bool datei_schreiben(uint32_t geprueft, const e1_kennblock_t *neu) {
  uint32_t groesse = 0;
  if (!e1_usb_datei_oeffnen(DATEI, &groesse) || groesse != geprueft) return false;
  uint32_t n = e1_usb_datei_lesen(block, BLOCK);
  e1_kennblock_t kb;
  if (n < E1_KENNBLOCK_OFFSET + E1_KENNBLOCK_GROESSE || (n & 3u) || n > groesse ||
      e1_kennblock_lesen(block + E1_KENNBLOCK_OFFSET, E1_BILD_ANWENDUNG, APP_ADRESSE,
                         app_platz(), &kb) != E1_KB_OK ||
      kb.laenge != neu->laenge || kb.crc != neu->crc) {
    return false;
  }
  ba_zeile(110, 3, BA_GELB, "LOESCHE ...");
  if (!e1_flash_loeschen(APP_ADRESSE, groesse)) return false;
  ba_zeile(110, 3, BA_GELB, "SCHREIBE ...");
  uint32_t pos = 0;
  for (;;) {
    if (!e1_flash_schreiben(APP_ADRESSE + pos, block, n)) return false;
    pos += n;
    ba_fortschritt(30u + (unsigned)((uint64_t)pos * 70u / groesse));
    if (pos >= groesse) break;
    n = e1_usb_datei_lesen(block, BLOCK);
    if (!n || (n & 3u) || pos + n > groesse) return false;
  }
  e1_flash_sperren();
  e1_usb_datei_schliessen();
  return app_pruefen(&kb) && kb.crc == neu->crc && kb.laenge == neu->laenge;
}

/* Stick mit E1_FW.BIN? Dann prüfen und (falls neu) installieren.
 * true = es wurde etwas installiert. */
static bool stick_update(bool still) {
  if (!e1_usb_stick_warten(ANSCHLUSS_MS, STICK_MS)) return false;
  uint32_t groesse = 0;
  if (!e1_usb_datei_oeffnen(DATEI, &groesse)) {
    if (!still) meldung(BA_GELB, "KEIN " DATEI " AUF DEM STICK", NULL);
    return false;
  }
  meldung(BA_WEISS, "PRUEFE " DATEI, NULL);
  ba_fortschritt(0);
  e1_kennblock_t neu;
  const e1_kb_ergebnis_t e = datei_pruefen(groesse, &neu);
  e1_usb_datei_schliessen();
  if (e != E1_KB_OK) {
    meldung(BA_ROT, "DATEI UNGUELTIG", e1_kb_text(e));
    return false;
  }
  e1_kennblock_t alt;
  if (app_pruefen(&alt) && alt.crc == neu.crc && alt.laenge == neu.laenge) {
    meldung(BA_GRUEN, "FIRMWARE AKTUELL", neu.version);
    return false;
  }
  meldung(BA_WEISS, "INSTALLIERE", neu.version);
  if (!datei_schreiben(groesse, &neu)) {
    e1_flash_sperren();
    e1_usb_datei_schliessen();
    meldung(BA_ROT, "UPDATE FEHLGESCHLAGEN", "STICK PRUEFEN, NEU STARTEN");
    return false;
  }
  ba_fortschritt(100);
  meldung(BA_GRUEN, "UPDATE FERTIG", neu.version);
  return true;
}

int main(void) {
  e1_plattform_init();
  luefter_aus();
  e1_debug_text("\nE1-Bootloader " E1_VERSION "\n");

  e1_usb_start();
  const bool installiert = stick_update(true);

  e1_kennblock_t kb;
  const e1_kb_ergebnis_t e = e1_kennblock_pruefen((const uint8_t *)APP_ADRESSE,
                                                  E1_BILD_ANWENDUNG, APP_ADRESSE, app_platz(), &kb);
  e1_debug_text("Anwendung: ");
  e1_debug_text(e1_kb_text(e));
  if (e == E1_KB_OK) {
    e1_debug_text(", Version ");
    e1_debug_text(kb.version);
    e1_debug_text(" -> Start\n");
    if (installiert) {
      const uint32_t t = e1_millis();
      while (e1_millis() - t < 1500u) {
      }
    }
    e1_usb_stopp();
    if (anzeige_an) e1_lcd_geraet_licht(false);
    springen(APP_ADRESSE);
  }
  e1_debug_text("\nKeine gueltige Anwendung, warte auf Stick.\n");

  anzeige();
  ba_zeile(110, 3, BA_ROT, "KEINE FIRMWARE");
  ba_zeile(150, 2, BA_WEISS, e1_kb_text(e));
  ba_text_mitte(260, 2, BA_WEISS, "USB-STICK MIT " DATEI " EINSTECKEN");
  for (;;) {
    if (stick_update(false)) NVIC_SystemReset(); /* neu prüfen und starten */
    /* Stick abziehen abwarten, bevor erneut gesucht wird */
    while (e1_usb_stick_da()) e1_usb_bedienen();
  }
}
