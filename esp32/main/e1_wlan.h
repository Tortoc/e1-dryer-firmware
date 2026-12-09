/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef E1_WLAN_H
#define E1_WLAN_H

#include <stdbool.h>
#include <stddef.h>

#include "cJSON.h"
#include "e1_einstellungen.h"

/*
 * Einrichtung über den eigenen Hotspot (Nutzerwunsch 2026-11-17):
 * Ohne gespeichertes WLAN öffnet der ESP zuerst den Hotspot CONFIG_E1_AP_SSID
 * (WPA2, Passwort CONFIG_E1_AP_PASS) mit Captive Portal (alle DNS-Anfragen →
 * 192.168.4.1). Auf der Seite wählt man ein gefundenes Netz und gibt das
 * Passwort ein; der ESP verbindet sich bei weiterlaufendem Hotspot, speichert
 * die Daten erst nach erfolgreicher Verbindung und schaltet den Hotspot
 * 2 min danach ab (die neue Adresse wird vorher angezeigt).
 * Mit gespeichertem WLAN: Hotspot nur, wenn 30 s keine Verbindung steht.
 */
void e1_wlan_start(const e1_einstellungen_t *e);
bool e1_wlan_verbunden(void);
/* Erreichbar: mit dem WLAN verbunden oder Hotspot offen. */
bool e1_wlan_erreichbar(void);

/* Netzsuche (blockiert ~2–3 s): Array [{"ssid":…,"rssi":…,"offen":bool}]. */
cJSON *e1_wlan_scannen(void);

/* Verbindungsversuch mit neuen Zugangsdaten (Hotspot bleibt an). */
bool e1_wlan_verbinden(const char *ssid, const char *pass);

/* Hotspot sofort öffnen (z. B. „WLAN wechseln“). */
void e1_wlan_hotspot(void);

/* Adresse fürs Display: im WLAN die eigene, sonst die des offenen Hotspots
 * (*hotspot = true); false ohne beides. */
bool e1_wlan_adresse(char *ip, size_t n, bool *hotspot);

/* {"verbunden","ssid","ip","hotspot","versuch":"keiner|verbinde|ok|fehler"} */
void e1_wlan_status_json(cJSON *ziel);

#endif
