/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef E1_JSON_H
#define E1_JSON_H

/* Status als JSON (Web-API und MQTT). Rückgabe mit free() freigeben.
 * {"verbunden":true,"boxen":[{"zustand":"trocknen","fehler":0,"soll":55.0,
 *  "ist":42.1,"rf":18.3,"rest_min":121,"leistung":42.0,"luefter":100,
 *  "box":true}, …],"kuehler":true} – ist/rf null ohne Messung. */
char *e1_json_status(void);

#endif
