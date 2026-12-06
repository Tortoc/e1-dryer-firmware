/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "e1_einstellungen.h"

#include <string.h>

#include "nvs.h"

#define NS "e1"

static void lesen(nvs_handle_t h, const char *k, char *ziel, size_t n) {
  size_t l = n;
  if (nvs_get_str(h, k, ziel, &l) != ESP_OK) ziel[0] = 0;
}

void e1_einstellungen_laden(e1_einstellungen_t *e) {
  memset(e, 0, sizeof *e);
  nvs_handle_t h;
  if (nvs_open(NS, NVS_READONLY, &h) != ESP_OK) return;
  lesen(h, "ssid", e->wlan_ssid, sizeof e->wlan_ssid);
  lesen(h, "pass", e->wlan_pass, sizeof e->wlan_pass);
  lesen(h, "mqtt_uri", e->mqtt_uri, sizeof e->mqtt_uri);
  lesen(h, "mqtt_user", e->mqtt_user, sizeof e->mqtt_user);
  lesen(h, "mqtt_pass", e->mqtt_pass, sizeof e->mqtt_pass);
  nvs_close(h);
}

bool e1_einstellungen_sichern(const e1_einstellungen_t *e) {
  nvs_handle_t h;
  if (nvs_open(NS, NVS_READWRITE, &h) != ESP_OK) return false;
  bool ok = nvs_set_str(h, "ssid", e->wlan_ssid) == ESP_OK &&
            nvs_set_str(h, "pass", e->wlan_pass) == ESP_OK &&
            nvs_set_str(h, "mqtt_uri", e->mqtt_uri) == ESP_OK &&
            nvs_set_str(h, "mqtt_user", e->mqtt_user) == ESP_OK &&
            nvs_set_str(h, "mqtt_pass", e->mqtt_pass) == ESP_OK;
  ok = ok && nvs_commit(h) == ESP_OK;
  nvs_close(h);
  return ok;
}
