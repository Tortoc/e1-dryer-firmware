/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "e1_mqtt.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cJSON.h"
#include "e1_json.h"
#include "e1_link.h"
#include "e1_protokoll.h"
#include "esp_app_desc.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "mqtt_client.h"

/* Grenzen wie in der E1-Firmware (e1_protokoll.h) */
#define SOLL_MIN E1_SOLL_MIN_GRAD
#define SOLL_MAX E1_SOLL_MAX_GRAD
#define DAUER_MAX E1_DAUER_MAX_MIN

static const char *TAG = "e1_mqtt";
static esp_mqtt_client_handle_t client;
static volatile bool verbunden;
static char id[8];
static char basis[16];
static int soll[E1_BOXEN] = {50, 50};
static int dauer[E1_BOXEN] = {360, 360}; /* PLA: 50 °C · 6 h wie am Gerät */

static void senden(const char *thema, const char *daten, bool behalten) {
  esp_mqtt_client_publish(client, thema, daten, 0, 1, behalten);
}

static void vorgabe_senden(unsigned k) {
  char t[48], w[12];
  snprintf(t, sizeof t, "%s/box%u/soll", basis, k + 1u);
  snprintf(w, sizeof w, "%d", soll[k]);
  senden(t, w, true);
  snprintf(t, sizeof t, "%s/box%u/dauer", basis, k + 1u);
  snprintf(w, sizeof w, "%d", dauer[k]);
  senden(t, w, true);
}

static cJSON *geraet(void) {
  cJSON *g = cJSON_CreateObject();
  cJSON *ids = cJSON_AddArrayToObject(g, "identifiers");
  char kennung[16];
  snprintf(kennung, sizeof kennung, "e1_%s", id);
  cJSON_AddItemToArray(ids, cJSON_CreateString(kennung));
  cJSON_AddStringToObject(g, "name", "E1 Trockner");
  cJSON_AddStringToObject(g, "model", "E1 (eigene Firmware)");
  cJSON_AddStringToObject(g, "sw_version", esp_app_get_description()->version);
  return g;
}

/* Eine Discovery-Nachricht: art = sensor/button/number/binary_sensor. */
static void entdecken(const char *art, const char *objekt, const char *name, cJSON *extra) {
  char thema[96], uid[48], t[64];
  snprintf(uid, sizeof uid, "e1_%s_%s", id, objekt);
  snprintf(thema, sizeof thema, "homeassistant/%s/e1_%s/%s/config", art, id, objekt);
  cJSON_AddStringToObject(extra, "name", name);
  cJSON_AddStringToObject(extra, "unique_id", uid);
  snprintf(t, sizeof t, "%s/verfuegbar", basis);
  cJSON_AddStringToObject(extra, "availability_topic", t);
  cJSON_AddItemToObject(extra, "device", geraet());
  char *text = cJSON_PrintUnformatted(extra);
  cJSON_Delete(extra);
  if (text) senden(thema, text, true);
  free(text);
}

static cJSON *sensor(const char *feld, unsigned k, const char *einheit, const char *klasse) {
  cJSON *o = cJSON_CreateObject();
  char t[48], vorlage[64];
  snprintf(t, sizeof t, "%s/status", basis);
  cJSON_AddStringToObject(o, "state_topic", t);
  snprintf(vorlage, sizeof vorlage, "{{ value_json.boxen[%u].%s }}", k, feld);
  cJSON_AddStringToObject(o, "value_template", vorlage);
  if (einheit) cJSON_AddStringToObject(o, "unit_of_measurement", einheit);
  if (klasse) cJSON_AddStringToObject(o, "device_class", klasse);
  return o;
}

static void discovery_senden(void) {
  for (unsigned k = 0; k < E1_BOXEN; ++k) {
    char obj[24], name[32], t[48];
    const unsigned n = k + 1u;
#define OBJ(fmt) (snprintf(obj, sizeof obj, fmt, n), obj)
#define NAME(fmt) (snprintf(name, sizeof name, fmt, n), name)
    entdecken("sensor", OBJ("box%u_temp"), NAME("Box %u Temperatur"),
              sensor("ist", k, "\xC2\xB0" "C", "temperature"));
    entdecken("sensor", OBJ("box%u_rf"), NAME("Box %u Feuchte"), sensor("rf", k, "%", "humidity"));
    entdecken("sensor", OBJ("box%u_zustand"), NAME("Box %u Zustand"),
              sensor("zustand", k, NULL, NULL));
    entdecken("sensor", OBJ("box%u_rest"), NAME("Box %u Restzeit"),
              sensor("rest_min", k, "min", "duration"));
    entdecken("sensor", OBJ("box%u_leistung"), NAME("Box %u Heizleistung"),
              sensor("leistung", k, "%", NULL));
    cJSON *ev = cJSON_CreateObject();
    snprintf(t, sizeof t, "%s/box%u/ereignis", basis, n);
    cJSON_AddStringToObject(ev, "state_topic", t);
    static const char *const ereignisse[] = {"start", "fertig", "fehler", "box"};
    cJSON_AddItemToObject(ev, "event_types", cJSON_CreateStringArray(ereignisse, 4));
    entdecken("event", OBJ("box%u_ereignis"), NAME("Box %u Ereignis"), ev);
    cJSON *bs = sensor("box", k, NULL, NULL);
    char vorlage[64];
    snprintf(vorlage, sizeof vorlage, "{{ 'ON' if value_json.boxen[%u].box else 'OFF' }}", k);
    cJSON_ReplaceItemInObject(bs, "value_template", cJSON_CreateString(vorlage));
    entdecken("binary_sensor", OBJ("box%u_box"), NAME("Box %u eingesetzt"), bs);
    /* Vorgaben */
    static const char *const vorgaben[2] = {"soll", "dauer"};
    for (unsigned v = 0; v < 2u; ++v) {
      cJSON *o = cJSON_CreateObject();
      snprintf(t, sizeof t, "%s/box%u/%s", basis, n, vorgaben[v]);
      cJSON_AddStringToObject(o, "state_topic", t);
      snprintf(t, sizeof t, "%s/box%u/%s/setzen", basis, n, vorgaben[v]);
      cJSON_AddStringToObject(o, "command_topic", t);
      cJSON_AddNumberToObject(o, "min", v ? 1 : SOLL_MIN);
      cJSON_AddNumberToObject(o, "max", v ? DAUER_MAX : SOLL_MAX);
      cJSON_AddStringToObject(o, "unit_of_measurement", v ? "min" : "\xC2\xB0" "C");
      cJSON_AddStringToObject(o, "mode", "box");
      snprintf(obj, sizeof obj, "box%u_%s", n, vorgaben[v]);
      entdecken("number", obj, v ? NAME("Box %u Dauer") : NAME("Box %u Solltemperatur"), o);
    }
    /* Befehle */
    static const char *const befehle[] = {"start", "pause", "weiter", "stopp", "quittieren"};
    static const char *const namen[] = {"Start", "Pause", "Weiter", "Stopp", "Fehler quittieren"};
    for (unsigned b = 0; b < sizeof befehle / sizeof befehle[0]; ++b) {
      cJSON *o = cJSON_CreateObject();
      snprintf(t, sizeof t, "%s/box%u/befehl", basis, n);
      cJSON_AddStringToObject(o, "command_topic", t);
      cJSON_AddStringToObject(o, "payload_press", befehle[b]);
      snprintf(obj, sizeof obj, "box%u_%s", n, befehle[b]);
      snprintf(name, sizeof name, "Box %u %s", n, namen[b]);
      entdecken("button", obj, name, o);
    }
    vorgabe_senden(k);
#undef OBJ
#undef NAME
  }
}

/* Ereignis der E1-Firmware → <basis>/box<k>/ereignis (nicht gespeichert),
 * in Home Assistant eine Event-Entität. Ohne Verbindung entfällt es. */
static void ereignis_senden(unsigned box, const char *art, int fehler) {
  if (!verbunden || box >= E1_BOXEN) return;
  char t[48], d[48];
  snprintf(t, sizeof t, "%s/box%u/ereignis", basis, box + 1u);
  if (fehler) {
    snprintf(d, sizeof d, "{\"event_type\":\"%s\",\"fehler\":%d}", art, fehler);
  } else {
    snprintf(d, sizeof d, "{\"event_type\":\"%s\"}", art);
  }
  /* enqueue: blockiert die Link-Task nicht */
  esp_mqtt_client_enqueue(client, t, d, 0, 1, false, true);
}

/* box<k>/befehl, box<k>/soll/setzen, box<k>/dauer/setzen */
static void nachricht(const char *thema, int tl, const char *daten, int dl, bool behalten) {
  char t[64], d[24];
  if (tl >= (int)sizeof t || dl >= (int)sizeof d) return;
  memcpy(t, thema, (size_t)tl);
  t[tl] = 0;
  memcpy(d, daten, (size_t)dl);
  d[dl] = 0;
  const size_t bl = strlen(basis);
  if (strncmp(t, basis, bl) || strncmp(t + bl, "/box", 4)) return;
  const char *r = t + bl + 4;
  const unsigned k = (unsigned)(r[0] - '1');
  if (k >= E1_BOXEN || r[1] != '/') return;
  r += 2;
  if (!strcmp(r, "befehl")) {
    /* Ein gespeicherter Befehl käme bei jeder neuen Verbindung erneut an
     * (z. B. Start nach jedem Neustart des Moduls) → ignorieren. */
    if (behalten) {
      ESP_LOGW(TAG, "gespeicherten Befehl ignoriert: %s", d);
      return;
    }
    char zeile[48], grund[64] = "";
    if (e1_protokoll_befehl(zeile, sizeof zeile, d, k + 1u, soll[k], dauer[k], false) &&
        !e1_link_befehl(zeile, grund, sizeof grund)) {
      ESP_LOGW(TAG, "%s: %s", zeile, grund);
    }
  } else if (!strcmp(r, "soll/setzen") || !strcmp(r, "dauer/setzen")) {
    const int w = (int)strtol(d, NULL, 10); /* HA sendet ggf. "55.0" */
    if (r[0] == 's' && w >= SOLL_MIN && w <= SOLL_MAX) soll[k] = w;
    if (r[0] == 'd' && w >= 1 && w <= DAUER_MAX) dauer[k] = w;
    vorgabe_senden(k);
  }
}

static void ereignis(void *arg, esp_event_base_t basis_e, int32_t ereignis_id, void *daten) {
  (void)arg;
  (void)basis_e;
  esp_mqtt_event_handle_t e = daten;
  char t[48];
  switch ((esp_mqtt_event_id_t)ereignis_id) {
    case MQTT_EVENT_CONNECTED:
      verbunden = true;
      snprintf(t, sizeof t, "%s/verfuegbar", basis);
      senden(t, "online", true);
      snprintf(t, sizeof t, "%s/+/befehl", basis);
      esp_mqtt_client_subscribe(client, t, 1);
      snprintf(t, sizeof t, "%s/+/+/setzen", basis);
      esp_mqtt_client_subscribe(client, t, 1);
      discovery_senden();
      ESP_LOGI(TAG, "verbunden");
      break;
    case MQTT_EVENT_DISCONNECTED:
      verbunden = false;
      break;
    case MQTT_EVENT_DATA:
      nachricht(e->topic, e->topic_len, e->data, e->data_len, e->retain);
      break;
    default:
      break;
  }
}

static void status_task(void *arg) {
  (void)arg;
  char t[48];
  snprintf(t, sizeof t, "%s/status", basis);
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(5000));
    if (!verbunden) continue;
    char *s = e1_json_status();
    if (s) senden(t, s, true);
    free(s);
  }
}

void e1_mqtt_start(const e1_einstellungen_t *e) {
  if (!e->mqtt_uri[0]) return;
  uint8_t mac[6];
  esp_read_mac(mac, ESP_MAC_WIFI_STA);
  snprintf(id, sizeof id, "%02x%02x%02x", mac[3], mac[4], mac[5]);
  snprintf(basis, sizeof basis, "e1/%s", id);
  static char lwt[32];
  snprintf(lwt, sizeof lwt, "%s/verfuegbar", basis);
  esp_mqtt_client_config_t k = {
      .broker.address.uri = e->mqtt_uri,
      .credentials.username = e->mqtt_user[0] ? e->mqtt_user : NULL,
      .credentials.authentication.password = e->mqtt_pass[0] ? e->mqtt_pass : NULL,
      .session.last_will = {.topic = lwt, .msg = "offline", .qos = 1, .retain = 1},
  };
  client = esp_mqtt_client_init(&k);
  if (!client) {
    ESP_LOGE(TAG, "ungültige MQTT-Einstellungen");
    return;
  }
  esp_mqtt_client_register_event(client, ESP_EVENT_ANY_ID, ereignis, NULL);
  e1_link_ereignisse_an(ereignis_senden);
  esp_mqtt_client_start(client);
  xTaskCreate(status_task, "e1_mqtt", 4096, NULL, 4, NULL);
}

bool e1_mqtt_verbunden(void) { return verbunden; }
