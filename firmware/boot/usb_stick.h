/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef E1_USB_STICK_H
#define E1_USB_STICK_H

/* USB-Stick am USB-C-Anschluss (OTG-FS-Host, TinyUSB) mit FatFs. */
#include <stdbool.h>
#include <stdint.h>

/* Host starten (Port mit Strom versorgen). */
void e1_usb_start(void);
/* Bis zu ms auf einen eingebundenen Stick warten. Ohne angeschlossenes
 * Gerät nach anschluss_ms aufgeben. true = Stick bereit. */
bool e1_usb_stick_warten(uint32_t anschluss_ms, uint32_t ms);
/* Dateisystem einbinden; Datei öffnen (8.3-Name), Größe liefern. */
bool e1_usb_datei_oeffnen(const char *name, uint32_t *groesse);
/* Nächste n Byte der geöffneten Datei lesen (Rückgabe: gelesen). */
uint32_t e1_usb_datei_lesen(uint8_t *ziel, uint32_t n);
void e1_usb_datei_schliessen(void);
/* Stick noch eingebunden? (USB-Ereignisse vorher mit e1_usb_bedienen) */
bool e1_usb_stick_da(void);
void e1_usb_bedienen(void);
/* USB-Controller abschalten (vor dem Start der Anwendung). */
void e1_usb_stopp(void);

#endif
