# SPDX-License-Identifier: GPL-3.0-or-later
idf_component_register(
  SRCS main.c e1_protokoll.c e1_link.c e1_einstellungen.c e1_wlan.c e1_json.c e1_web.c e1_mqtt.c
       e1_an3155.c e1_stm32.c
  INCLUDE_DIRS "."
  EMBED_TXTFILES web/index.html
  EMBED_FILES web/montserrat.woff2
  REQUIRES esp_driver_uart esp_wifi esp_netif esp_event esp_timer nvs_flash esp_http_server
           json mqtt app_update esp_app_format esp_partition esp_driver_gpio lwip esp_rom)
target_compile_options(${COMPONENT_LIB} PRIVATE -Wall -Wextra -Werror)
