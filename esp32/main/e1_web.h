/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef E1_WEB_H
#define E1_WEB_H

/*
 * Weboberfläche und API (Port 80, ohne Anmeldung – nur im eigenen Netz
 * betreiben):
 *   GET  /                    Oberfläche (web/index.html)
 *   GET  /api/status          Status (e1_json) + WLAN/MQTT/Version
 *   POST /api/befehl          {"befehl":"start","box":1,"temp":55,"min":240}
 *   GET  /api/einstellungen   WLAN-SSID, MQTT-URI/Benutzer (ohne Passwörter)
 *   POST /api/einstellungen   speichern, danach Neustart; leere Passwörter
 *                             behalten den alten Wert
 *   POST /api/ota             neue ESP-Firmware (.bin) als Rohdaten
 *   GET  /api/wlan/scan       gefundene Netze
 *   POST /api/wlan            {"ssid":…,"pass":…} verbinden (Hotspot bleibt)
 *   POST /api/wlan/hotspot    Hotspot öffnen („WLAN wechseln“)
 *   POST /api/e1/firmware     e1_firmware.bin (für 0x08008000) speichern
 *   POST /api/e1/installieren über den ROM-Bootloader flashen (UART)
 *   POST /api/e1/backup_lesen kompletten STM32-Flash ins Modul lesen
 *   GET  /api/e1/backup       Backup herunterladen (e1_backup.bin)
 *   POST /api/e1/backup       Backup (512 KiB) hochladen
 *   POST /api/e1/wiederherstellen  Backup komplett zurückschreiben
 *   GET  /schrift.woff2       Montserrat (wie das Display)
 * Unbekannte Adressen → Umleitung auf die Startseite (Captive Portal).
 */
void e1_web_start(void);

#endif
