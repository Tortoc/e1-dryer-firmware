/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef E1_EINSTELLUNGEN_H
#define E1_EINSTELLUNGEN_H

#include <stdbool.h>

/* Einstellungen im NVS (Namensraum "e1"). Leere Zeichenkette = nicht gesetzt. */
typedef struct {
  char wlan_ssid[33];
  char wlan_pass[65];
  char mqtt_uri[96];   /* z. B. mqtt://192.168.1.10 */
  char mqtt_user[33];
  char mqtt_pass[65];
} e1_einstellungen_t;

void e1_einstellungen_laden(e1_einstellungen_t *e);
bool e1_einstellungen_sichern(const e1_einstellungen_t *e);

#endif
