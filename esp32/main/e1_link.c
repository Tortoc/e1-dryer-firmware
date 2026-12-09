/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "e1_link.h"

#include <stdio.h>
#include <string.h>

#include "driver/uart.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "e1_wlan.h"
#include "sdkconfig.h"

#define UART_NR UART_NUM_1
#define ZEILE_MAX 200
#define ABFRAGE_MS 500 /* Box-Zustand schnell in der Weboberfläche */
#define ANTWORT_MS 2000
#define VERBUNDEN_MS 6000
#define WLAN_MELDEN_MS 10000  /* Adresse fürs Display; der STM32 vergisst sie nach 60 s */
#define WLAN_NOCHMAL_MS 60000 /* abgelehnt (Firmware vor 0.21.0) oder keine Antwort */

static const char *TAG = "e1_link";

typedef struct {
  char zeile[48];
  const char *erwartet; /* NULL: ok/Fehler; sonst Zeilenanfang der Antwort */
  bool ok;
  char grund[64];
  SemaphoreHandle_t fertig;
} auftrag_t;

static QueueHandle_t auftraege;
static SemaphoreHandle_t sperre;
static SemaphoreHandle_t uart_sperre; /* gehört der Link-Task oder e1_stm32 */
static volatile bool pausiert;
static e1_box_status_t status_box[E1_BOXEN];
static int64_t status_zeit_us;
static e1_geraet_t status_geraet;

/* Diagnose: die letzten Bytes auf der Leitung (gesendet mit 0x01 markiert),
 * abrufbar über e1_link_roh(). Nur von der Link-Task beschrieben. */
#define ROH_GROESSE 1536u
static uint8_t roh[ROH_GROESSE];
static uint32_t roh_pos;
static portMUX_TYPE roh_mux = portMUX_INITIALIZER_UNLOCKED;

static void roh_merken(uint8_t c) {
  taskENTER_CRITICAL(&roh_mux);
  roh[roh_pos++ % ROH_GROESSE] = c;
  taskEXIT_CRITICAL(&roh_mux);
}

/* Liest eine Zeile (bis '\n') mit Zeitgrenze; false bei Zeitablauf. */
static bool zeile_lesen(char *z, size_t n, TickType_t bis) {
  size_t l = 0;
  for (;;) {
    const TickType_t jetzt = xTaskGetTickCount();
    if ((int32_t)(bis - jetzt) <= 0) return false;
    uint8_t c;
    if (uart_read_bytes(UART_NR, &c, 1, bis - jetzt) != 1) return false;
    roh_merken(c);
    if (c == '\n') {
      z[l] = 0;
      return true;
    }
    if (l + 1 < n) z[l++] = (char)c;
  }
}

static volatile e1_link_ereignis_t ereignis_ziel;

void e1_link_ereignisse_an(e1_link_ereignis_t f) { ereignis_ziel = f; }

/* true, wenn die Zeile ein Ereignis war (dann bereits weitergemeldet). */
static bool ereignis_auswerten(const char *nutz) {
  unsigned box;
  char art[E1_EREIGNIS_NAME_MAX];
  int fehler;
  if (!e1_protokoll_ereignis(nutz, &box, art, &fehler)) return false;
  ESP_LOGI(TAG, "Ereignis Box %u: %s", box + 1u, art);
  const e1_link_ereignis_t f = ereignis_ziel;
  if (f) f(box, art, fehler);
  return true;
}

/* Vor einem neuen Befehl: inzwischen eingetroffene Zeilen (Ereignisse)
 * auswerten statt sie zu verwerfen; Bruchstücke ohne Zeilenende fallen weg. */
static void anstehende_lesen(void) {
  char z[ZEILE_MAX];
  size_t n = 0;
  while (uart_get_buffered_data_len(UART_NR, &n) == ESP_OK && n > 0u &&
         zeile_lesen(z, sizeof z, xTaskGetTickCount() + pdMS_TO_TICKS(20))) {
    ereignis_auswerten(e1_protokoll_zeile(z));
  }
}

static void senden(const char *zeile) {
  anstehende_lesen();
  uart_flush_input(UART_NR);
  roh_merken(0x01);
  for (const char *p = zeile; *p; ++p) roh_merken((uint8_t)*p);
  roh_merken('\n');
  uart_write_bytes(UART_NR, zeile, strlen(zeile));
  uart_write_bytes(UART_NR, "\n", 1);
}

static void status_abfragen(void) {
  senden("st");
  char z[ZEILE_MAX];
  unsigned gelesen = 0;
  e1_box_status_t neu[E1_BOXEN];
  e1_geraet_t geraet;
  memset(&geraet, 0, sizeof geraet);
  const TickType_t bis = xTaskGetTickCount() + pdMS_TO_TICKS(ANTWORT_MS);
  while (gelesen != (1u << E1_BOXEN) - 1u && zeile_lesen(z, sizeof z, bis)) {
    unsigned box;
    e1_box_status_t s;
    const char *nutz = e1_protokoll_zeile(z);
    if (ereignis_auswerten(nutz)) continue;
    if (e1_protokoll_geraet(nutz, &geraet)) continue;
    if (e1_protokoll_status(nutz, &box, &s)) {
      neu[box] = s;
      gelesen |= 1u << box;
    }
  }
  if (gelesen != (1u << E1_BOXEN) - 1u) return;
  xSemaphoreTake(sperre, portMAX_DELAY);
  memcpy(status_box, neu, sizeof status_box);
  status_geraet = geraet;
  status_zeit_us = esp_timer_get_time();
  xSemaphoreGive(sperre);
}

static void antwort_lesen(auftrag_t *a) {
  senden(a->zeile);
  char z[ZEILE_MAX];
  a->ok = false;
  strcpy(a->grund, "keine Antwort");
  const TickType_t bis = xTaskGetTickCount() + pdMS_TO_TICKS(ANTWORT_MS);
  while (zeile_lesen(z, sizeof z, bis)) {
    const char *nutz = e1_protokoll_zeile(z);
    if (ereignis_auswerten(nutz)) continue;
    if (a->erwartet && !strncmp(nutz, a->erwartet, strlen(a->erwartet))) {
      a->ok = true;
      strncpy(a->grund, nutz, sizeof a->grund - 1);
      a->grund[sizeof a->grund - 1] = 0;
      break;
    }
    const e1_antwort_t e = e1_protokoll_antwort(nutz, a->grund, sizeof a->grund);
    if (e != E1_ANTWORT_KEINE) {
      a->ok = e == E1_ANTWORT_OK;
      break;
    }
  }
}

static void auftrag_ausfuehren(auftrag_t *a) {
  antwort_lesen(a);
  ESP_LOGI(TAG, "%s -> %s %s", a->zeile, a->ok ? "ok" : "Fehler:", a->ok ? "" : a->grund);
}

/* Eigene Adresse alle 10 s und bei jeder Änderung an den STM32 melden
 * (System, Seite 3); lehnt er ab, erst nach einer Minute wieder. */
static void wlan_melden(void) {
  static char zuletzt[sizeof ((auftrag_t *)0)->zeile];
  static int64_t faellig_us;
  char ip[16];
  bool hotspot = false;
  if (!e1_wlan_adresse(ip, sizeof ip, &hotspot)) ip[0] = 0;
  auftrag_t a = {0};
  if (!e1_protokoll_wlan_befehl(a.zeile, sizeof a.zeile, ip, hotspot)) return;
  const int64_t jetzt = esp_timer_get_time();
  const bool neu = strcmp(a.zeile, zuletzt) != 0;
  if (!neu && jetzt < faellig_us) return;
  antwort_lesen(&a);
  if (neu) ESP_LOGI(TAG, "%s -> %s", a.zeile, a.ok ? "ok" : a.grund);
  strcpy(zuletzt, a.zeile);
  faellig_us = jetzt + (int64_t)(a.ok ? WLAN_MELDEN_MS : WLAN_NOCHMAL_MS) * 1000;
}

static void link_task(void *arg) {
  (void)arg;
  for (;;) {
    auftrag_t *a;
    const bool auftrag = xQueueReceive(auftraege, &a, pdMS_TO_TICKS(ABFRAGE_MS)) == pdTRUE;
    if (pausiert) {
      if (auftrag) {
        a->ok = false;
        strcpy(a->grund, "Firmware-Update läuft");
        xSemaphoreGive(a->fertig);
      }
      continue;
    }
    xSemaphoreTake(uart_sperre, portMAX_DELAY);
    if (auftrag) {
      auftrag_ausfuehren(a);
      xSemaphoreGive(a->fertig);
    }
    wlan_melden();
    status_abfragen();
    xSemaphoreGive(uart_sperre);
  }
}

void e1_link_start(void) {
  const uart_config_t konf = {
      .baud_rate = CONFIG_E1_UART_BAUD,
      .data_bits = UART_DATA_8_BITS,
      .parity = UART_PARITY_DISABLE,
      .stop_bits = UART_STOP_BITS_1,
      .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
      .source_clk = UART_SCLK_DEFAULT,
  };
  ESP_ERROR_CHECK(uart_driver_install(UART_NR, 1024, 0, 0, NULL, 0));
  ESP_ERROR_CHECK(uart_param_config(UART_NR, &konf));
  ESP_ERROR_CHECK(uart_set_pin(UART_NR, CONFIG_E1_UART_TX_GPIO, CONFIG_E1_UART_RX_GPIO,
                               UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));
  auftraege = xQueueCreate(4, sizeof(auftrag_t *));
  sperre = xSemaphoreCreateMutex();
  uart_sperre = xSemaphoreCreateMutex();
  xTaskCreate(link_task, "e1_link", 4096, NULL, 5, NULL);
}

void e1_link_status(e1_link_status_t *s) {
  xSemaphoreTake(sperre, portMAX_DELAY);
  memcpy(s->box, status_box, sizeof s->box);
  s->geraet = status_geraet;
  const int64_t t = status_zeit_us;
  xSemaphoreGive(sperre);
  const int64_t alter = t ? (esp_timer_get_time() - t) / 1000 : INT32_MAX;
  s->alter_ms = alter > INT32_MAX ? INT32_MAX : (uint32_t)alter;
  s->verbunden = t != 0 && s->alter_ms < VERBUNDEN_MS;
}

size_t e1_link_roh(char *aus, size_t n) {
  static uint8_t kopie[ROH_GROESSE];
  taskENTER_CRITICAL(&roh_mux);
  const uint32_t ende = roh_pos;
  memcpy(kopie, roh, sizeof kopie);
  taskEXIT_CRITICAL(&roh_mux);
  const uint32_t anfang = ende > ROH_GROESSE ? ende - ROH_GROESSE : 0u;
  size_t l = 0;
  for (uint32_t i = anfang; i < ende && l + 5u < n; ++i) {
    const uint8_t c = kopie[i % ROH_GROESSE];
    if (c == 0x01) {
      l += (size_t)snprintf(aus + l, n - l, ">> ");
    } else if (c == '\n' || (c >= 0x20 && c < 0x7F)) {
      aus[l++] = (char)c;
    } else {
      l += (size_t)snprintf(aus + l, n - l, "\\x%02x", c);
    }
  }
  aus[l < n ? l : n - 1] = 0;
  return l;
}

bool e1_link_befehl(const char *zeile, char *grund, size_t n) {
  return e1_link_anfrage(zeile, NULL, grund, n);
}

bool e1_link_anfrage(const char *zeile, const char *erwartet, char *antwort, size_t n) {
  char *grund = antwort;
  auftrag_t a;
  memset(&a, 0, sizeof a);
  a.erwartet = erwartet;
  strncpy(a.zeile, zeile, sizeof a.zeile - 1);
  a.fertig = xSemaphoreCreateBinary();
  auftrag_t *p = &a;
  if (xQueueSend(auftraege, &p, pdMS_TO_TICKS(1000)) != pdTRUE) {
    vSemaphoreDelete(a.fertig);
    strncpy(grund, "beschäftigt", n);
    if (n) grund[n - 1] = 0;
    return false;
  }
  /* a liegt auf diesem Stack: warten, bis die Link-Task fertig ist. Jeder
   * Auftrag endet spätestens nach ANTWORT_MS, die Wartezeit ist begrenzt. */
  xSemaphoreTake(a.fertig, portMAX_DELAY);
  vSemaphoreDelete(a.fertig);
  strncpy(grund, a.grund, n);
  if (n) grund[n - 1] = 0;
  return a.ok;
}

void e1_link_uart_nehmen(void) {
  pausiert = true;
  xSemaphoreTake(uart_sperre, portMAX_DELAY); /* laufende Abfrage abwarten */
}

void e1_link_uart_geben(void) {
  uart_flush_input(UART_NR);
  xSemaphoreGive(uart_sperre);
  pausiert = false;
}
