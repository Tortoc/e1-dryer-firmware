/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "e1_web.h"

#include <stdlib.h>
#include <string.h>

#include "cJSON.h"
#include "e1_einstellungen.h"
#include "e1_json.h"
#include "e1_link.h"
#include "e1_mqtt.h"
#include "e1_protokoll.h"
#include "e1_stm32.h"
#include "e1_wlan.h"
#include "esp_app_desc.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "e1_web";

extern const char index_html_start[] asm("_binary_index_html_start");
extern const char index_html_end[] asm("_binary_index_html_end");
extern const uint8_t schrift_start[] asm("_binary_montserrat_woff2_start");
extern const uint8_t schrift_end[] asm("_binary_montserrat_woff2_end");

static esp_err_t json_senden(httpd_req_t *r, cJSON *w) {
  char *t = cJSON_PrintUnformatted(w);
  cJSON_Delete(w);
  httpd_resp_set_type(r, "application/json");
  httpd_resp_set_hdr(r, "Cache-Control", "no-store");
  const esp_err_t e = httpd_resp_sendstr(r, t ? t : "{}");
  free(t);
  return e;
}

/* Liest den Rumpf (höchstens n-1 Byte) und hängt 0 an. */
static bool rumpf_lesen(httpd_req_t *r, char *puf, size_t n) {
  if (r->content_len >= n) return false;
  size_t gelesen = 0;
  while (gelesen < r->content_len) {
    const int l = httpd_req_recv(r, puf + gelesen, r->content_len - gelesen);
    if (l <= 0) return false;
    gelesen += (size_t)l;
  }
  puf[gelesen] = 0;
  return true;
}

static void neustart_task(void *arg) {
  (void)arg;
  vTaskDelay(pdMS_TO_TICKS(1000));
  esp_restart();
}

static esp_err_t seite(httpd_req_t *r) {
  httpd_resp_set_type(r, "text/html; charset=utf-8");
  return httpd_resp_send(r, index_html_start, index_html_end - index_html_start);
}

static esp_err_t schrift(httpd_req_t *r) {
  httpd_resp_set_type(r, "font/woff2");
  httpd_resp_set_hdr(r, "Cache-Control", "max-age=31536000");
  return httpd_resp_send(r, (const char *)schrift_start, schrift_end - schrift_start);
}

static esp_err_t status(httpd_req_t *r) {
  char *s = e1_json_status();
  cJSON *w = s ? cJSON_Parse(s) : cJSON_CreateObject();
  free(s);
  e1_wlan_status_json(cJSON_AddObjectToObject(w, "wlan"));
  e1_stm32_status_json(cJSON_AddObjectToObject(w, "e1_update"));
  cJSON_AddBoolToObject(w, "mqtt", e1_mqtt_verbunden());
  cJSON_AddStringToObject(w, "version", esp_app_get_description()->version);
  e1_link_status_t l;
  e1_link_status(&l);
  const e1_geraet_t *g = &l.geraet;
  cJSON_AddStringToObject(w, "sprache", l.verbunden ? g->sprache : "");
  /* Einstellungen der Seite System und Vorgaben je Box; null bei älterer
   * Firmware oder ohne Verbindung */
  if (l.verbunden && g->einst) {
    cJSON *e = cJSON_AddObjectToObject(w, "geraet");
    cJSON_AddBoolToObject(e, "silent", g->silent);
    cJSON_AddBoolToObject(e, "box_erkennung", g->box_erkennung);
    cJSON_AddNumberToObject(e, "display_aus", g->display_aus_min);
    cJSON_AddBoolToObject(e, "fahrenheit", g->fahrenheit);
    if (g->temp_schritt) cJSON_AddNumberToObject(e, "temp_schritt", g->temp_schritt);
    if (g->zeit_schritt) cJSON_AddNumberToObject(e, "zeit_schritt", g->zeit_schritt);
    if (g->vorgabe) {
      cJSON *v = cJSON_AddArrayToObject(e, "vorgabe");
      for (unsigned i = 0; i < E1_BOXEN; ++i) {
        cJSON *b = cJSON_CreateObject();
        cJSON_AddNumberToObject(b, "soll", g->vorgabe_soll_c100[i] / 100.0);
        cJSON_AddNumberToObject(b, "dauer", g->vorgabe_min[i]);
        cJSON_AddItemToArray(v, b);
      }
    }
  } else {
    cJSON_AddNullToObject(w, "geraet");
  }
  return json_senden(r, w);
}

/* Wählbare Display-Sprachen des Trockners (Kürzel). */
static esp_err_t sprachen_lesen(httpd_req_t *r) {
  char a[96];
  cJSON *w = cJSON_CreateObject();
  cJSON *liste = cJSON_AddArrayToObject(w, "sprachen");
  if (e1_link_anfrage("sprachen", "Sprachen:", a, sizeof a)) {
    char k[E1_SPRACHEN_MAX][3];
    const size_t n = e1_protokoll_sprachen(a, k, E1_SPRACHEN_MAX);
    for (size_t i = 0; i < n; ++i) cJSON_AddItemToArray(liste, cJSON_CreateString(k[i]));
  }
  return json_senden(r, w);
}

/* {"sprache": "fr"}: Display-Sprache des Trockners wählen. */
static esp_err_t sprache_setzen(httpd_req_t *r) {
  char puf[64], zeile[24], grund[64] = "ungültige Anfrage";
  cJSON *ein = rumpf_lesen(r, puf, sizeof puf) ? cJSON_Parse(puf) : NULL;
  const cJSON *k = cJSON_GetObjectItem(ein, "sprache");
  bool ok = false;
  if (cJSON_IsString(k) && e1_protokoll_sprache_befehl(zeile, sizeof zeile, k->valuestring) > 0) {
    ok = e1_link_befehl(zeile, grund, sizeof grund);
  }
  cJSON_Delete(ein);
  cJSON *antwort = cJSON_CreateObject();
  cJSON_AddBoolToObject(antwort, "ok", ok);
  if (!ok) cJSON_AddStringToObject(antwort, "fehler", grund);
  return json_senden(r, antwort);
}

/* {"name": "silent", "wert": "1"}: Einstellung der Seite System des
 * Trockners (silent|box 0|1, display 0|1|5|10|30, einheit c|f, tempschritt
 * 1|5, zeitschritt 10|30). */
static esp_err_t einstellung_setzen(httpd_req_t *r) {
  char puf[96], zeile[32], grund[64] = "ungültige Anfrage";
  cJSON *ein = rumpf_lesen(r, puf, sizeof puf) ? cJSON_Parse(puf) : NULL;
  const cJSON *name = cJSON_GetObjectItem(ein, "name");
  const cJSON *wert = cJSON_GetObjectItem(ein, "wert");
  bool ok = false;
  if (cJSON_IsString(name) && cJSON_IsString(wert) &&
      e1_protokoll_einstellung_befehl(zeile, sizeof zeile, name->valuestring,
                                      wert->valuestring) > 0) {
    ok = e1_link_befehl(zeile, grund, sizeof grund);
  }
  cJSON_Delete(ein);
  cJSON *antwort = cJSON_CreateObject();
  cJSON_AddBoolToObject(antwort, "ok", ok);
  if (!ok) cJSON_AddStringToObject(antwort, "fehler", grund);
  return json_senden(r, antwort);
}

static esp_err_t konsole_roh(httpd_req_t *r) {
  static char puf[4 * 1536 + 16];
  e1_link_roh(puf, sizeof puf);
  httpd_resp_set_type(r, "text/plain; charset=utf-8");
  return httpd_resp_sendstr(r, puf);
}

static esp_err_t befehl(httpd_req_t *r) {
  char puf[256];
  cJSON *antwort = cJSON_CreateObject();
  cJSON *ein = rumpf_lesen(r, puf, sizeof puf) ? cJSON_Parse(puf) : NULL;
  const cJSON *b = cJSON_GetObjectItem(ein, "befehl");
  const cJSON *box = cJSON_GetObjectItem(ein, "box");
  const cJSON *temp = cJSON_GetObjectItem(ein, "temp");
  const cJSON *min = cJSON_GetObjectItem(ein, "min");
  /* "einheit": "f" = temp in °F (Weboberfläche bei Anzeige in °F) */
  const cJSON *einheit = cJSON_GetObjectItem(ein, "einheit");
  const bool fahrenheit = cJSON_IsString(einheit) && !strcmp(einheit->valuestring, "f");
  char zeile[48], grund[64] = "ungültige Anfrage";
  bool ok = false;
  if (cJSON_IsString(b) && cJSON_IsNumber(box) &&
      e1_protokoll_befehl(zeile, sizeof zeile, b->valuestring, (unsigned)box->valueint,
                          cJSON_IsNumber(temp) ? temp->valueint : -1,
                          cJSON_IsNumber(min) ? min->valueint : 0, fahrenheit) > 0) {
    ok = e1_link_befehl(zeile, grund, sizeof grund);
  }
  cJSON_Delete(ein);
  cJSON_AddBoolToObject(antwort, "ok", ok);
  if (!ok) cJSON_AddStringToObject(antwort, "fehler", grund);
  return json_senden(r, antwort);
}

static esp_err_t einstellungen_lesen(httpd_req_t *r) {
  e1_einstellungen_t e;
  e1_einstellungen_laden(&e);
  cJSON *w = cJSON_CreateObject();
  cJSON_AddStringToObject(w, "wlan_ssid", e.wlan_ssid);
  cJSON_AddStringToObject(w, "mqtt_uri", e.mqtt_uri);
  cJSON_AddStringToObject(w, "mqtt_user", e.mqtt_user);
  return json_senden(r, w);
}

static void feld(const cJSON *ein, const char *name, char *ziel, size_t n, bool leer_behalten) {
  const cJSON *f = cJSON_GetObjectItem(ein, name);
  if (!cJSON_IsString(f)) return;
  if (leer_behalten && !f->valuestring[0]) return;
  strncpy(ziel, f->valuestring, n - 1);
  ziel[n - 1] = 0;
}

static esp_err_t einstellungen_sichern(httpd_req_t *r) {
  char puf[512];
  cJSON *ein = rumpf_lesen(r, puf, sizeof puf) ? cJSON_Parse(puf) : NULL;
  cJSON *antwort = cJSON_CreateObject();
  bool ok = false;
  /* Neustart würde ein laufendes Flashen des Trockners abbrechen */
  if (ein && !e1_stm32_aktiv()) {
    e1_einstellungen_t e;
    e1_einstellungen_laden(&e);
    feld(ein, "wlan_ssid", e.wlan_ssid, sizeof e.wlan_ssid, false);
    feld(ein, "wlan_pass", e.wlan_pass, sizeof e.wlan_pass, true);
    feld(ein, "mqtt_uri", e.mqtt_uri, sizeof e.mqtt_uri, false);
    feld(ein, "mqtt_user", e.mqtt_user, sizeof e.mqtt_user, false);
    feld(ein, "mqtt_pass", e.mqtt_pass, sizeof e.mqtt_pass, true);
    ok = e1_einstellungen_sichern(&e);
  }
  cJSON_Delete(ein);
  cJSON_AddBoolToObject(antwort, "ok", ok);
  if (!ok && e1_stm32_aktiv()) cJSON_AddStringToObject(antwort, "fehler", "Update des Trockners läuft");
  const esp_err_t ergebnis = json_senden(r, antwort);
  if (ok) xTaskCreate(neustart_task, "neustart", 2048, NULL, 5, NULL);
  return ergebnis;
}

static esp_err_t wlan_scan(httpd_req_t *r) { return json_senden(r, e1_wlan_scannen()); }

static esp_err_t wlan_verbinden(httpd_req_t *r) {
  char puf[192];
  cJSON *ein = rumpf_lesen(r, puf, sizeof puf) ? cJSON_Parse(puf) : NULL;
  const cJSON *ssid = cJSON_GetObjectItem(ein, "ssid");
  const cJSON *pass = cJSON_GetObjectItem(ein, "pass");
  const bool ok = cJSON_IsString(ssid) && cJSON_IsString(pass) &&
                  e1_wlan_verbinden(ssid->valuestring, pass->valuestring);
  cJSON_Delete(ein);
  cJSON *a = cJSON_CreateObject();
  cJSON_AddBoolToObject(a, "ok", ok);
  return json_senden(r, a);
}

static esp_err_t wlan_hotspot(httpd_req_t *r) {
  e1_wlan_hotspot();
  cJSON *a = cJSON_CreateObject();
  cJSON_AddBoolToObject(a, "ok", true);
  return json_senden(r, a);
}

/* Rohdaten-Upload in die Partition „bilder“ (Firmware bzw. Backup) */
static esp_err_t hochladen(httpd_req_t *r, e1_datei_t art) {
  cJSON *a = cJSON_CreateObject();
  const char *f = e1_stm32_datei_beginnen(art, r->content_len);
  if (!f) {
    static uint8_t puf[2048];
    size_t rest = r->content_len;
    while (rest) {
      const int l = httpd_req_recv(r, (char *)puf, rest < sizeof puf ? rest : sizeof puf);
      if (l <= 0 || !e1_stm32_datei_daten(puf, (size_t)l)) break;
      rest -= (size_t)l;
    }
    f = e1_stm32_datei_ende();
  }
  cJSON_AddBoolToObject(a, "ok", f == NULL);
  if (f) cJSON_AddStringToObject(a, "fehler", f);
  return json_senden(r, a);
}

static esp_err_t e1_firmware(httpd_req_t *r) { return hochladen(r, E1_DATEI_FIRMWARE); }
static esp_err_t e1_backup_hoch(httpd_req_t *r) { return hochladen(r, E1_DATEI_BACKUP); }
static esp_err_t e1_bootloader_hoch(httpd_req_t *r) { return hochladen(r, E1_DATEI_BOOTLOADER); }

static esp_err_t auftrag(httpd_req_t *r, const char *f) {
  cJSON *a = cJSON_CreateObject();
  cJSON_AddBoolToObject(a, "ok", f == NULL);
  if (f) cJSON_AddStringToObject(a, "fehler", f);
  return json_senden(r, a);
}

static esp_err_t e1_installieren(httpd_req_t *r) { return auftrag(r, e1_stm32_installieren()); }
static esp_err_t e1_backup_lesen(httpd_req_t *r) { return auftrag(r, e1_stm32_backup_erstellen()); }
static esp_err_t e1_wiederherstellen(httpd_req_t *r) { return auftrag(r, e1_stm32_wiederherstellen()); }
static esp_err_t e1_bootloader_inst(httpd_req_t *r) {
  return auftrag(r, e1_stm32_bootloader_installieren());
}

static esp_err_t e1_backup_runter(httpd_req_t *r) {
  const size_t n = e1_stm32_backup_groesse();
  if (!n) return httpd_resp_send_err(r, HTTPD_404_NOT_FOUND, "kein Backup");
  httpd_resp_set_type(r, "application/octet-stream");
  httpd_resp_set_hdr(r, "Content-Disposition", "attachment; filename=\"e1_backup.bin\"");
  static uint8_t puf[4096];
  for (size_t pos = 0; pos < n; pos += sizeof puf) {
    /* Ohne Abschluss-Chunk abbrechen: der Browser meldet den Download dann
     * als fehlgeschlagen statt eine abgeschnittene Datei zu speichern. */
    if (!e1_stm32_backup_lesen(pos, puf, sizeof puf) ||
        httpd_resp_send_chunk(r, (const char *)puf, sizeof puf) != ESP_OK) {
      return ESP_FAIL;
    }
  }
  return httpd_resp_send_chunk(r, NULL, 0);
}

/* Captive Portal: unbekannte Adressen (z. B. /generate_204) → Startseite */
static esp_err_t umleiten(httpd_req_t *r, httpd_err_code_t fehler) {
  (void)fehler;
  httpd_resp_set_status(r, "302 Found");
  httpd_resp_set_hdr(r, "Location", "http://192.168.4.1/");
  return httpd_resp_send(r, NULL, 0);
}

static esp_err_t ota(httpd_req_t *r) {
  const esp_partition_t *ziel = esp_ota_get_next_update_partition(NULL);
  esp_ota_handle_t h;
  cJSON *antwort = cJSON_CreateObject();
  /* Neustart nach dem Update würde ein laufendes Flashen des Trockners abbrechen */
  const bool belegt = e1_stm32_aktiv();
  bool ok = !belegt && ziel && r->content_len > 0 &&
            esp_ota_begin(ziel, r->content_len, &h) == ESP_OK;
  if (ok) {
    static char puf[2048];
    size_t rest = r->content_len;
    while (ok && rest) {
      const int l = httpd_req_recv(r, puf, rest < sizeof puf ? rest : sizeof puf);
      ok = l > 0 && esp_ota_write(h, puf, (size_t)l) == ESP_OK;
      rest -= l > 0 ? (size_t)l : 0u;
    }
    ok = esp_ota_end(h) == ESP_OK && ok;
    ok = ok && esp_ota_set_boot_partition(ziel) == ESP_OK;
  }
  ESP_LOGI(TAG, "OTA %s", ok ? "ok" : "fehlgeschlagen");
  cJSON_AddBoolToObject(antwort, "ok", ok);
  if (belegt) cJSON_AddStringToObject(antwort, "fehler", "Update des Trockners läuft");
  const esp_err_t ergebnis = json_senden(r, antwort);
  if (ok) xTaskCreate(neustart_task, "neustart", 2048, NULL, 5, NULL);
  return ergebnis;
}

void e1_web_start(void) {
  httpd_config_t konf = HTTPD_DEFAULT_CONFIG();
  konf.stack_size = 8192;
  konf.max_uri_handlers = 24;
  httpd_handle_t s;
  ESP_ERROR_CHECK(httpd_start(&s, &konf));
  const httpd_uri_t routen[] = {
      {.uri = "/", .method = HTTP_GET, .handler = seite},
      {.uri = "/schrift.woff2", .method = HTTP_GET, .handler = schrift},
      {.uri = "/api/status", .method = HTTP_GET, .handler = status},
      {.uri = "/api/wlan/scan", .method = HTTP_GET, .handler = wlan_scan},
      {.uri = "/api/wlan", .method = HTTP_POST, .handler = wlan_verbinden},
      {.uri = "/api/wlan/hotspot", .method = HTTP_POST, .handler = wlan_hotspot},
      {.uri = "/api/e1/firmware", .method = HTTP_POST, .handler = e1_firmware},
      {.uri = "/api/e1/installieren", .method = HTTP_POST, .handler = e1_installieren},
      {.uri = "/api/e1/backup", .method = HTTP_POST, .handler = e1_backup_hoch},
      {.uri = "/api/e1/backup", .method = HTTP_GET, .handler = e1_backup_runter},
      {.uri = "/api/e1/backup_lesen", .method = HTTP_POST, .handler = e1_backup_lesen},
      {.uri = "/api/e1/wiederherstellen", .method = HTTP_POST, .handler = e1_wiederherstellen},
      {.uri = "/api/e1/bootloader", .method = HTTP_POST, .handler = e1_bootloader_hoch},
      {.uri = "/api/e1/bootloader_installieren", .method = HTTP_POST, .handler = e1_bootloader_inst},
      {.uri = "/api/befehl", .method = HTTP_POST, .handler = befehl},
      {.uri = "/api/sprachen", .method = HTTP_GET, .handler = sprachen_lesen},
      {.uri = "/api/sprache", .method = HTTP_POST, .handler = sprache_setzen},
      {.uri = "/api/einstellung", .method = HTTP_POST, .handler = einstellung_setzen},
      {.uri = "/api/e1/konsole", .method = HTTP_GET, .handler = konsole_roh},
      {.uri = "/api/einstellungen", .method = HTTP_GET, .handler = einstellungen_lesen},
      {.uri = "/api/einstellungen", .method = HTTP_POST, .handler = einstellungen_sichern},
      {.uri = "/api/ota", .method = HTTP_POST, .handler = ota},
  };
  for (size_t i = 0; i < sizeof routen / sizeof routen[0]; ++i) {
    ESP_ERROR_CHECK(httpd_register_uri_handler(s, &routen[i]));
  }
  httpd_register_err_handler(s, HTTPD_404_NOT_FOUND, umleiten);
}
