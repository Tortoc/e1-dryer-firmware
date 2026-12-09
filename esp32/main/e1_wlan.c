/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "e1_wlan.h"

#include <stdio.h>
#include <string.h>

#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "lwip/sockets.h"
#include "sdkconfig.h"

#define HOTSPOT_NACH_US (30LL * 1000000LL)  /* gespeichertes WLAN nicht erreichbar */
#define HOTSPOT_AUS_US (120LL * 1000000LL)  /* nach erfolgreicher Verbindung */
#define VERSUCHE_MAX 5

typedef enum { VERSUCH_KEINER, VERSUCH_VERBINDE, VERSUCH_OK, VERSUCH_FEHLER } versuch_t;

static const char *TAG = "e1_wlan";
static volatile bool verbunden;
static volatile bool hotspot;
static volatile versuch_t versuch;
static volatile int fehlversuche;
static esp_netif_t *sta_netif, *ap_netif;
static esp_timer_handle_t hotspot_an_timer, hotspot_aus_timer;
static SemaphoreHandle_t sperre;
static char ssid_aktiv[33];
static char neu_ssid[33], neu_pass[65]; /* erst nach Erfolg speichern */

/* ---- Captive Portal: jede DNS-Anfrage → 192.168.4.1 ------------------------ */

static void dns_task(void *arg) {
  (void)arg;
  const int s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  struct sockaddr_in adr = {.sin_family = AF_INET, .sin_port = htons(53)};
  if (s < 0 || bind(s, (struct sockaddr *)&adr, sizeof adr) < 0) {
    ESP_LOGE(TAG, "DNS-Port belegt");
    vTaskDelete(NULL);
    return;
  }
  uint8_t p[512];
  for (;;) {
    struct sockaddr_in von;
    socklen_t vl = sizeof von;
    const int n = recvfrom(s, p, sizeof p - 16, 0, (struct sockaddr *)&von, &vl);
    if (n < 12 || !hotspot) continue;
    /* Nur die erste Frage behalten (EDNS-Zusätze u. Ä. abschneiden) */
    int ende = 12;
    while (ende < n && p[ende]) ende += p[ende] + 1;
    ende += 5; /* Null-Byte, Typ, Klasse */
    if (ende > n) continue;
    p[4] = 0;
    p[5] = 1;
    /* Antwort = Frage + ein A-Eintrag (Zeiger auf den Namen bei Offset 12) */
    p[2] = 0x81; /* Antwort, Rekursion gewünscht */
    p[3] = 0x80; /* Rekursion verfügbar, kein Fehler */
    p[6] = 0;
    p[7] = 1; /* eine Antwort */
    p[8] = p[9] = p[10] = p[11] = 0;
    static const uint8_t a[16] = {0xC0, 0x0C, 0, 1, 0, 1, 0, 0, 0, 60, 0, 4, 192, 168, 4, 1};
    memcpy(p + ende, a, sizeof a);
    sendto(s, p, (size_t)ende + sizeof a, 0, (struct sockaddr *)&von, vl);
  }
}

/* ---- Hotspot ------------------------------------------------------------------ */

static void hotspot_an(void) {
  if (hotspot) return;
  wifi_config_t ap = {0};
  strncpy((char *)ap.ap.ssid, CONFIG_E1_AP_SSID, sizeof ap.ap.ssid - 1);
  ap.ap.ssid_len = (uint8_t)strlen(CONFIG_E1_AP_SSID);
  strncpy((char *)ap.ap.password, CONFIG_E1_AP_PASS, sizeof ap.ap.password - 1);
  ap.ap.authmode = WIFI_AUTH_WPA2_PSK;
  ap.ap.max_connection = 2;
  ap.ap.channel = 1;
  ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_APSTA));
  ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &ap));
  hotspot = true;
  esp_timer_stop(hotspot_aus_timer);
  ESP_LOGW(TAG, "Hotspot \"%s\" aktiv (http://192.168.4.1)", CONFIG_E1_AP_SSID);
}

static void hotspot_an_cb(void *arg) {
  (void)arg;
  if (!verbunden) hotspot_an();
}

static void hotspot_aus_cb(void *arg) {
  (void)arg;
  if (verbunden && hotspot) {
    esp_wifi_set_mode(WIFI_MODE_STA);
    hotspot = false;
    ESP_LOGI(TAG, "Hotspot aus");
  }
}

/* ---- Station ------------------------------------------------------------------- */

static void sta_konfigurieren(const char *ssid, const char *pass) {
  wifi_config_t sta = {0};
  strncpy((char *)sta.sta.ssid, ssid, sizeof sta.sta.ssid - 1);
  strncpy((char *)sta.sta.password, pass, sizeof sta.sta.password - 1);
  esp_wifi_set_config(WIFI_IF_STA, &sta);
  strncpy(ssid_aktiv, ssid, sizeof ssid_aktiv - 1);
}

static void ereignis(void *arg, esp_event_base_t basis, int32_t id, void *daten) {
  (void)arg;
  (void)daten;
  if (basis == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
    if (ssid_aktiv[0]) esp_wifi_connect();
  } else if (basis == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
    verbunden = false;
    if (versuch == VERSUCH_VERBINDE && ++fehlversuche >= VERSUCHE_MAX) {
      versuch = VERSUCH_FEHLER;
      ESP_LOGW(TAG, "Verbindung zu \"%s\" fehlgeschlagen", ssid_aktiv);
      return;
    }
    if (ssid_aktiv[0] && versuch != VERSUCH_FEHLER) esp_wifi_connect();
  } else if (basis == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
    verbunden = true;
    ESP_LOGI(TAG, "verbunden mit \"%s\"", ssid_aktiv);
    if (versuch == VERSUCH_VERBINDE) {
      versuch = VERSUCH_OK;
      e1_einstellungen_t e;
      e1_einstellungen_laden(&e);
      strcpy(e.wlan_ssid, neu_ssid);
      strcpy(e.wlan_pass, neu_pass);
      e1_einstellungen_sichern(&e);
    }
    if (hotspot) esp_timer_start_once(hotspot_aus_timer, HOTSPOT_AUS_US);
  }
}

void e1_wlan_start(const e1_einstellungen_t *e) {
  sperre = xSemaphoreCreateMutex();
  ESP_ERROR_CHECK(esp_netif_init());
  sta_netif = esp_netif_create_default_wifi_sta();
  ap_netif = esp_netif_create_default_wifi_ap();
  esp_netif_set_hostname(sta_netif, CONFIG_LWIP_LOCAL_HOSTNAME);
  const wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
  ESP_ERROR_CHECK(esp_wifi_init(&init));
  ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
  ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, ereignis, NULL));
  ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, ereignis, NULL));
  const esp_timer_create_args_t an = {.callback = hotspot_an_cb, .name = "hs_an"};
  const esp_timer_create_args_t aus = {.callback = hotspot_aus_cb, .name = "hs_aus"};
  ESP_ERROR_CHECK(esp_timer_create(&an, &hotspot_an_timer));
  ESP_ERROR_CHECK(esp_timer_create(&aus, &hotspot_aus_timer));
  xTaskCreate(dns_task, "e1_dns", 3072, NULL, 4, NULL);

  ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
  if (e->wlan_ssid[0]) {
    sta_konfigurieren(e->wlan_ssid, e->wlan_pass);
    ESP_ERROR_CHECK(esp_timer_start_once(hotspot_an_timer, HOTSPOT_NACH_US));
  } else {
    hotspot_an(); /* Ersteinrichtung */
  }
  ESP_ERROR_CHECK(esp_wifi_start());
}

bool e1_wlan_verbunden(void) { return verbunden; }

bool e1_wlan_erreichbar(void) { return verbunden || hotspot; }

void e1_wlan_hotspot(void) { hotspot_an(); }

cJSON *e1_wlan_scannen(void) {
  cJSON *liste = cJSON_CreateArray();
  xSemaphoreTake(sperre, portMAX_DELAY);
  const wifi_scan_config_t konf = {.show_hidden = false};
  if (esp_wifi_scan_start(&konf, true) == ESP_OK) {
    uint16_t n = 20;
    wifi_ap_record_t ap[20];
    if (esp_wifi_scan_get_ap_records(&n, ap) == ESP_OK) {
      /* nach Feldstärke sortiert geliefert; doppelte SSIDs (Repeater) weglassen */
      for (uint16_t i = 0; i < n; ++i) {
        bool doppelt = !ap[i].ssid[0];
        for (uint16_t j = 0; j < i && !doppelt; ++j) {
          doppelt = !strcmp((const char *)ap[i].ssid, (const char *)ap[j].ssid);
        }
        if (doppelt) continue;
        cJSON *o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "ssid", (const char *)ap[i].ssid);
        cJSON_AddNumberToObject(o, "rssi", ap[i].rssi);
        cJSON_AddBoolToObject(o, "offen", ap[i].authmode == WIFI_AUTH_OPEN);
        cJSON_AddItemToArray(liste, o);
      }
    }
  }
  xSemaphoreGive(sperre);
  return liste;
}

bool e1_wlan_verbinden(const char *ssid, const char *pass) {
  if (!ssid || !ssid[0] || strlen(ssid) >= sizeof neu_ssid || !pass ||
      strlen(pass) >= sizeof neu_pass) {
    return false;
  }
  xSemaphoreTake(sperre, portMAX_DELAY);
  strcpy(neu_ssid, ssid);
  strcpy(neu_pass, pass);
  fehlversuche = 0;
  versuch = VERSUCH_VERBINDE;
  hotspot_an(); /* Seite bleibt erreichbar, bis die neue Adresse bekannt ist */
  esp_wifi_disconnect();
  sta_konfigurieren(ssid, pass);
  const bool ok = esp_wifi_connect() == ESP_OK;
  xSemaphoreGive(sperre);
  return ok;
}

bool e1_wlan_adresse(char *ip, size_t n, bool *hotspot) {
  esp_netif_ip_info_t info = {0};
  *hotspot = false;
  if (verbunden && sta_netif && esp_netif_get_ip_info(sta_netif, &info) == ESP_OK) {
    snprintf(ip, n, IPSTR, IP2STR(&info.ip));
    return true;
  }
  if (hotspot && ap_netif && esp_netif_get_ip_info(ap_netif, &info) == ESP_OK) {
    snprintf(ip, n, IPSTR, IP2STR(&info.ip));
    *hotspot = true;
    return true;
  }
  return false;
}

void e1_wlan_status_json(cJSON *ziel) {
  static const char *const namen[] = {"keiner", "verbinde", "ok", "fehler"};
  char ip[20] = "-";
  esp_netif_ip_info_t info = {0};
  if (verbunden && esp_netif_get_ip_info(sta_netif, &info) == ESP_OK) {
    snprintf(ip, sizeof ip, IPSTR, IP2STR(&info.ip));
  }
  cJSON_AddBoolToObject(ziel, "verbunden", verbunden);
  cJSON_AddStringToObject(ziel, "ssid", ssid_aktiv);
  cJSON_AddStringToObject(ziel, "ip", ip);
  cJSON_AddBoolToObject(ziel, "hotspot", hotspot);
  cJSON_AddStringToObject(ziel, "versuch", namen[versuch]);
}
