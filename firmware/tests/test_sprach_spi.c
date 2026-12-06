/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <stdio.h>
#include <string.h>

#include "e1_konsole.h"
#include "kopflos.h"
#include "pruefung.h"
#include "szenario.h"

static e1_szenario_t s;
static uint8_t daten[E1_SPRACHPAKET_MAX];
static void befehl(const char *b) {
  e1_sim_konsole_leeren();
  e1_konsole_befehl(&s.app, b, e1_sim.jetzt_ms);
}

int main(void) {
  e1_kopflos_init();
  e1_szenario_init(&s, 22.0, "test");
  PRUEFE(e1_texte_sprache_verfuegbar(E1_SPRACHE_DE));
  PRUEFE(!e1_texte_sprache_verfuegbar(E1_SPRACHE_FR));
  e1_ui_sprache_setzen(&s.app.ui, E1_SPRACHE_FR);
  PRUEFE_GLEICH(s.app.ui.sprache, E1_SPRACHE_DE);
  FILE *f = fopen(E1_TEST_SPRACHPAKET, "rb");
  PRUEFE(f != NULL);
  if (!f) return pruefung_ende("test_sprach_spi");
  const size_t n = fread(daten, 1, sizeof daten, f);
  fclose(f);
  PRUEFE(n > 0 && n < sizeof daten);
  char cmd[64];
  snprintf(cmd, sizeof cmd, "sprach beginn %u", (unsigned)n);
  PRUEFE_GLEICH(e1_kammer_starten(&s.app.kammer[0], 5000, 60), E1_ERG_OK);
  befehl(cmd);
  PRUEFE(strstr(e1_sim.konsole_aus, "Fehler:") != NULL);
  PRUEFE_GLEICH(s.app.sprachspeicher.ziel, -1);
  PRUEFE_GLEICH(e1_kammer_stoppen(&s.app.kammer[0]), E1_ERG_OK);
  befehl(cmd);
  PRUEFE(strcmp(e1_sim.konsole_aus, "ok\n") == 0);
  for (size_t i = 0; i < n; i += 16u) {
    const size_t teil = n - i < 16u ? n - i : 16u;
    memcpy(cmd, "sprach daten ", 13);
    for (size_t j = 0; j < teil; ++j) snprintf(cmd + 13 + 2u * j, 3, "%02x", daten[i + j]);
    befehl(cmd);
    PRUEFE(strcmp(e1_sim.konsole_aus, "ok\n") == 0);
  }
  befehl("sprach ende");
  PRUEFE(strcmp(e1_sim.konsole_aus, "ok\n") == 0);
  befehl("sprach freigabe 0");
  PRUEFE(strstr(e1_sim.konsole_aus, "Fehler:") != NULL); /* aktiver Platz */
  snprintf(cmd, sizeof cmd, "sprach beginn %u", (unsigned)n);
  befehl(cmd);
  PRUEFE(strcmp(e1_sim.konsole_aus, "ok\n") == 0);
  befehl("sprach daten 45314c50");
  PRUEFE(strcmp(e1_sim.konsole_aus, "ok\n") == 0);
  befehl("sprach abbruch");
  befehl("sprach freigabe 1");
  PRUEFE(strcmp(e1_sim.konsole_aus, "ok\n") == 0);
  for (unsigned i = 0; i < E1_SPRACHSPEICHER_SLOT / 4096u; ++i) {
    befehl("sprach sektor");
    PRUEFE(strcmp(e1_sim.konsole_aus, "ok\n") == 0);
  }
  PRUEFE(e1_texte_sprache_verfuegbar(E1_SPRACHE_FR));
  e1_ui_sprache_setzen(&s.app.ui, E1_SPRACHE_FR);
  PRUEFE(strcmp(lv_label_get_text(s.app.ui.tab_status[0]), "Prêt") == 0);
  e1_szenario_laufen(&s, 5000);
  e1_szenario_neustart(&s, "test");
  PRUEFE_GLEICH(s.app.ui.sprache, E1_SPRACHE_FR);
  PRUEFE(strcmp(lv_label_get_text(s.app.ui.tab_status[0]), "Prêt") == 0);
  e1_ui_sprache_setzen(&s.app.ui, E1_SPRACHE_EL);
  PRUEFE(strcmp(lv_label_get_text(s.app.ui.tab_status[0]), "Έτοιμο") == 0);
  /* Kompakte Variante: CJK nie verfügbar, auch nicht mit Paket; die
   * Sprachauswahl endet nach Griechisch. */
  PRUEFE(!e1_texte_sprache_verfuegbar(E1_SPRACHE_ZH));
  PRUEFE(!e1_texte_sprache_verfuegbar(E1_SPRACHE_KO));
  e1_ui_sprache_setzen(&s.app.ui, E1_SPRACHE_ZH);
  PRUEFE_GLEICH(s.app.ui.sprache, E1_SPRACHE_EL);
  s.app.ui.system_seite = 1;
  e1_ui_seite_zeigen(&s.app.ui, E1_SEITE_SYSTEM);
  lv_obj_send_event(s.app.ui.sprache_auswahl, LV_EVENT_CLICKED, NULL);
  e1_kopflos_zeit(1);
  /* 11 Sprachen: Seiten mit 6 und 5, Griechisch auf Platz 5 der zweiten */
  PRUEFE_GLEICH(E1_UI_SPRACHEN_PRO_SEITE, 6);
  PRUEFE_GLEICH(s.app.ui.sprache_seite, 1);
  PRUEFE(lv_obj_has_state(s.app.ui.sprache_vor, LV_STATE_DISABLED));
  PRUEFE(s.app.ui.dialog_knopf[5] != NULL);
  PRUEFE(s.app.ui.dialog_knopf[6] == NULL);
  lv_obj_send_event(s.app.ui.dialog_knopf[0], LV_EVENT_CLICKED, NULL);
  e1_kopflos_zeit(1);
  /* Manipuliertes Paket beim Neustart ablehnen; Deutsch bleibt benutzbar. */
  e1_sim.flash[E1_SPRACHSPEICHER_KOPF + 50u] ^= 1u;
  e1_szenario_neustart(&s, "test");
  PRUEFE_GLEICH(s.app.ui.sprache, E1_SPRACHE_DE);
  PRUEFE(!e1_texte_sprache_verfuegbar(E1_SPRACHE_FR));
  return pruefung_ende("test_sprach_spi");
}
