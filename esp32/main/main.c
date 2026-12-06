/* SPDX-License-Identifier: GPL-3.0-or-later */
/* WLAN-Modul für den E1: UART-Brücke zur E1-Firmware, Weboberfläche, MQTT.
 * Plan und Protokoll: esp32/README.md */
#include "e1_einstellungen.h"
#include "e1_link.h"
#include "e1_mqtt.h"
#include "e1_stm32.h"
#include "e1_web.h"
#include "e1_wlan.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"

/* Nach einem OTA-Update (Zustand „wartet auf Prüfung“) gilt die neue
 * Firmware erst als gut, wenn das Modul wieder erreichbar ist (WLAN
 * verbunden oder Hotspot offen; der Hotspot öffnet spätestens 30 s nach dem
 * Start). Klappt das nicht innerhalb von PRUEF_MS, oder stürzt die neue
 * Firmware vorher ab, startet der Bootloader wieder die alte
 * (CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE). */
#define PRUEF_MS (120 * 1000)

static void ota_pruefen(void) {
  esp_ota_img_states_t zustand;
  const esp_partition_t *laufend = esp_ota_get_running_partition();
  if (esp_ota_get_state_partition(laufend, &zustand) != ESP_OK ||
      zustand != ESP_OTA_IMG_PENDING_VERIFY) {
    return;
  }
  ESP_LOGW("e1", "neue Firmware: Prüfung, bis zu %d s", PRUEF_MS / 1000);
  for (int t = 0; t < PRUEF_MS; t += 500) {
    if (e1_wlan_erreichbar()) {
      esp_ota_mark_app_valid_cancel_rollback();
      ESP_LOGI("e1", "neue Firmware bestätigt");
      return;
    }
    vTaskDelay(pdMS_TO_TICKS(500));
  }
  ESP_LOGE("e1", "neue Firmware nicht erreichbar – zurück zur alten");
  /* Ein laufendes Flashen des Trockners nicht durch den Neustart abbrechen */
  while (e1_stm32_aktiv()) vTaskDelay(pdMS_TO_TICKS(1000));
  esp_ota_mark_app_invalid_rollback_and_reboot();
}

void app_main(void) {
  esp_err_t e = nvs_flash_init();
  if (e == ESP_ERR_NVS_NO_FREE_PAGES || e == ESP_ERR_NVS_NEW_VERSION_FOUND) {
    ESP_ERROR_CHECK(nvs_flash_erase());
    e = nvs_flash_init();
  }
  ESP_ERROR_CHECK(e);
  ESP_ERROR_CHECK(esp_event_loop_create_default());

  static e1_einstellungen_t einst; /* MQTT/WLAN verweisen darauf */
  e1_einstellungen_laden(&einst);
  e1_link_start();
  e1_stm32_start();
  e1_wlan_start(&einst);
  e1_web_start();
  e1_mqtt_start(&einst);
  ESP_LOGI("e1", "bereit");
  ota_pruefen();
}
