/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "e1_json.h"

#include "cJSON.h"
#include "e1_link.h"

char *e1_json_status(void) {
  e1_link_status_t s;
  e1_link_status(&s);
  cJSON *w = cJSON_CreateObject();
  cJSON_AddBoolToObject(w, "verbunden", s.verbunden);
  cJSON *boxen = cJSON_AddArrayToObject(w, "boxen");
  bool kuehler = false;
  for (unsigned k = 0; k < E1_BOXEN; ++k) {
    const e1_box_status_t *b = &s.box[k];
    cJSON *o = cJSON_CreateObject();
    cJSON_AddStringToObject(o, "zustand", b->gueltig ? b->zustand : "unbekannt");
    cJSON_AddNumberToObject(o, "fehler", b->fehler);
    cJSON_AddNumberToObject(o, "soll", b->soll_c100 / 100.0);
    if (b->messung) {
      cJSON_AddNumberToObject(o, "ist", b->ist_c100 / 100.0);
      cJSON_AddNumberToObject(o, "rf", b->rf_p100 / 100.0);
    } else {
      cJSON_AddNullToObject(o, "ist");
      cJSON_AddNullToObject(o, "rf");
    }
    cJSON_AddNumberToObject(o, "rest_min", (b->rest_s + 59u) / 60u);
    cJSON_AddNumberToObject(o, "rest_s", b->rest_s); /* Weboberfläche: h:mm:ss */
    cJSON_AddNumberToObject(o, "leistung", b->leistung_promille / 10.0);
    cJSON_AddNumberToObject(o, "luefter", b->luefter);
    cJSON_AddBoolToObject(o, "box", b->box);
    cJSON_AddItemToArray(boxen, o);
    kuehler = kuehler || b->kuehler;
  }
  cJSON_AddBoolToObject(w, "kuehler", kuehler);
  char *text = cJSON_PrintUnformatted(w);
  cJSON_Delete(w);
  return text;
}
