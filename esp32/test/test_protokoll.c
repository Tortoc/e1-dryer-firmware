/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Host-Test des Konsolenprotokolls (ohne ESP-IDF). */
#include <stdio.h>
#include <string.h>

#include "e1_protokoll.h"

static int fehler;
#define PRUEFE(b)                                                        \
  do {                                                                   \
    if (!(b)) {                                                          \
      printf("%s:%d: %s fehlgeschlagen\n", __FILE__, __LINE__, #b);      \
      ++fehler;                                                          \
    }                                                                    \
  } while (0)

static void test_zeile(void) {
  char z[64] = "> > @S1 z=bereit\r\n";
  PRUEFE(!strcmp(e1_protokoll_zeile(z), "@S1 z=bereit"));
  char leer[8] = "> ";
  PRUEFE(!strcmp(e1_protokoll_zeile(leer), ">"));
}

static void test_status(void) {
  e1_box_status_t s;
  unsigned box = 9;
  PRUEFE(e1_protokoll_status(
      "@S2 z=trocknen f=0 soll=5500 ist=4210 rf=1830 rest=7260 p=420 l=100 box=1 kl=1", &box,
      &s));
  PRUEFE(box == 1u);
  PRUEFE(s.gueltig && s.messung);
  PRUEFE(!strcmp(s.zustand, "trocknen"));
  PRUEFE(s.soll_c100 == 5500 && s.ist_c100 == 4210 && s.rf_p100 == 1830);
  PRUEFE(s.rest_s == 7260u && s.leistung_promille == 420u && s.luefter == 100u);
  PRUEFE(s.box && s.kuehler && s.fehler == 0);
  /* ohne Messung */
  PRUEFE(e1_protokoll_status("@S1 z=fehler f=1 soll=0 ist=- rf=- rest=0 p=0 l=100 box=0 kl=0",
                             &box, &s));
  PRUEFE(box == 0u && !s.messung && s.fehler == 1 && !s.box);
  /* negative Temperatur */
  PRUEFE(e1_protokoll_status("@S1 z=bereit f=0 soll=0 ist=-105 rf=4000 rest=0 p=0 l=0 box=1 kl=0",
                             &box, &s));
  PRUEFE(s.ist_c100 == -105);
  /* unvollständig, falsch, fremd */
  PRUEFE(!e1_protokoll_status("@S1 z=bereit f=0 soll=0", &box, &s));
  PRUEFE(!e1_protokoll_status("@S3 z=bereit f=0 soll=0 ist=- rf=- rest=0 p=0 l=0 box=1 kl=0",
                              &box, &s));
  PRUEFE(!e1_protokoll_status("@S1 z=bereit f=0 soll=0 ist=- rf=- rest=0 p=2000 l=0 box=1 kl=0",
                              &box, &s));
  PRUEFE(!e1_protokoll_status("Box 1: bereit", &box, &s));
}

static void test_antwort(void) {
  char g[32];
  PRUEFE(e1_protokoll_antwort("ok", g, sizeof g) == E1_ANTWORT_OK);
  PRUEFE(e1_protokoll_antwort("Fehler: keine Box", g, sizeof g) == E1_ANTWORT_FEHLER);
  PRUEFE(!strcmp(g, "keine Box"));
  PRUEFE(e1_protokoll_antwort("Unbekannter Befehl, \"hilfe\"", g, sizeof g) ==
         E1_ANTWORT_FEHLER);
  PRUEFE(e1_protokoll_antwort("start 1 55 60", g, sizeof g) == E1_ANTWORT_KEINE);
}

static void test_ereignis(void) {
  unsigned box = 9;
  char art[E1_EREIGNIS_NAME_MAX];
  int f = -1;
  PRUEFE(e1_protokoll_ereignis("@E1 fertig", &box, art, &f) && box == 0 && !strcmp(art, "fertig") && f == 0);
  PRUEFE(e1_protokoll_ereignis("@E2 start", &box, art, &f) && box == 1 && !strcmp(art, "start"));
  PRUEFE(e1_protokoll_ereignis("@E2 box", &box, art, &f) && !strcmp(art, "box"));
  PRUEFE(e1_protokoll_ereignis("@E1 fehler f=3", &box, art, &f) && !strcmp(art, "fehler") && f == 3);
  PRUEFE(!e1_protokoll_ereignis("@E1 fehler", &box, art, &f));
  PRUEFE(!e1_protokoll_ereignis("@E1 fehler f=x", &box, art, &f));
  PRUEFE(!e1_protokoll_ereignis("@E3 fertig", &box, art, &f));
  PRUEFE(!e1_protokoll_ereignis("@E1 fertig2", &box, art, &f));
  PRUEFE(!e1_protokoll_ereignis("@S1 z=bereit", &box, art, &f));
  char z[] = "> @E1 fertig\r\n";
  PRUEFE(e1_protokoll_ereignis(e1_protokoll_zeile(z), &box, art, &f));
}

static void test_befehl(void) {
  char p[40];
  PRUEFE(e1_protokoll_befehl(p, sizeof p, "start", 1, 55, 240, false) > 0);
  PRUEFE(!strcmp(p, "start 1 55 240"));
  PRUEFE(e1_protokoll_befehl(p, sizeof p, "stopp", 2, 0, 0, false) > 0);
  PRUEFE(!strcmp(p, "stopp 2"));
  PRUEFE(e1_protokoll_befehl(p, sizeof p, "neustart", 1, 0, 0, false) == 0); /* nicht erlaubt */
  PRUEFE(e1_protokoll_befehl(p, sizeof p, "test", 1, 0, 0, false) == 0);
  PRUEFE(e1_protokoll_befehl(p, sizeof p, "start", 3, 55, 60, false) == 0);
  PRUEFE(e1_protokoll_befehl(p, sizeof p, "start", 1, 55, 0, false) == 0);
  PRUEFE(e1_protokoll_befehl(p, sizeof p, "start", 1, -1, 60, false) == 0);
  /* Grenzen wie die Firmware: 35–80 °C, 1 min bis 99:59 h */
  PRUEFE(e1_protokoll_befehl(p, sizeof p, "start", 1, 34, 60, false) == 0);
  PRUEFE(e1_protokoll_befehl(p, sizeof p, "start", 1, 35, 60, false) > 0);
  PRUEFE(e1_protokoll_befehl(p, sizeof p, "start", 1, 80, 60, false) > 0);
  PRUEFE(e1_protokoll_befehl(p, sizeof p, "start", 1, 81, 60, false) == 0);
  PRUEFE(e1_protokoll_befehl(p, sizeof p, "start", 1, 50, 5999, false) > 0);
  PRUEFE(e1_protokoll_befehl(p, sizeof p, "start", 1, 50, 6000, false) == 0);
  PRUEFE(e1_protokoll_befehl(p, 8, "start", 1, 55, 240, false) == 0); /* Puffer zu klein */
  /* Start in °F (95–176) */
  PRUEFE(e1_protokoll_befehl(p, sizeof p, "start", 1, 110, 240, true) > 0);
  PRUEFE(!strcmp(p, "start 1 110f 240"));
  PRUEFE(e1_protokoll_befehl(p, sizeof p, "start", 1, 94, 240, true) == 0);
  PRUEFE(e1_protokoll_befehl(p, sizeof p, "start", 1, 176, 240, true) > 0);
  PRUEFE(e1_protokoll_befehl(p, sizeof p, "start", 1, 177, 240, true) == 0);
  PRUEFE(e1_protokoll_befehl(p, sizeof p, "stopp", 1, 0, 0, true) > 0 && !strcmp(p, "stopp 1"));
}

static void test_wlan(void) {
  char p[48];
  PRUEFE(e1_protokoll_wlan_befehl(p, sizeof p, "192.168.1.23", false) > 0 &&
         !strcmp(p, "wlan 192.168.1.23"));
  PRUEFE(e1_protokoll_wlan_befehl(p, sizeof p, "192.168.4.1", true) > 0 &&
         !strcmp(p, "wlan hotspot 192.168.4.1"));
  PRUEFE(e1_protokoll_wlan_befehl(p, sizeof p, "", false) > 0 && !strcmp(p, "wlan -"));
  PRUEFE(e1_protokoll_wlan_befehl(p, sizeof p, NULL, true) > 0 && !strcmp(p, "wlan -"));
  PRUEFE(e1_protokoll_wlan_befehl(p, sizeof p, "1.2.3.4\nstopp 1", false) == 0);
  PRUEFE(e1_protokoll_wlan_befehl(p, sizeof p, "1234.123.123.123", false) == 0);
  PRUEFE(e1_protokoll_wlan_befehl(p, 8, "192.168.1.23", false) == 0);
}

static void test_sprache(void) {
  e1_geraet_t g;
  /* Firmware 0.19: nur die Sprache */
  PRUEFE(e1_protokoll_geraet("@G sp=fr", &g) && !strcmp(g.sprache, "fr") && !g.einst && !g.vorgabe);
  PRUEFE(e1_protokoll_geraet("@G sp=uk xy=1", &g) && !strcmp(g.sprache, "uk"));
  PRUEFE(!e1_protokoll_geraet("@G sp=FR", &g));
  PRUEFE(!e1_protokoll_geraet("@G sp=f", &g));
  PRUEFE(!e1_protokoll_geraet("@G sp=fra", &g));
  PRUEFE(!e1_protokoll_geraet("@G si=1", &g));
  PRUEFE(!e1_protokoll_geraet("@S1 z=bereit", &g));
  /* ab 0.20: Einstellungen und Vorgaben */
  PRUEFE(e1_protokoll_geraet("@G sp=de si=1 be=0 da=10 fa=1 v1=5000,360 v2=6500,120", &g));
  PRUEFE(g.einst && g.silent && !g.box_erkennung && g.display_aus_min == 10 && g.fahrenheit);
  PRUEFE(g.vorgabe && g.vorgabe_soll_c100[0] == 5000 && g.vorgabe_min[0] == 360);
  PRUEFE(g.vorgabe_soll_c100[1] == 6500 && g.vorgabe_min[1] == 120);
  PRUEFE(g.temp_schritt == 0 && g.zeit_schritt == 0); /* vor 0.21: nicht gemeldet */
  /* ab 0.21: Temperatur- und Zeitschritt (optional, nur 1|5 bzw. 10|30) */
  PRUEFE(e1_protokoll_geraet("@G sp=de si=0 be=1 da=0 fa=0 ts=5 zs=30 v1=5000,360 v2=5000,360",
                             &g));
  PRUEFE(g.einst && g.temp_schritt == 5 && g.zeit_schritt == 30);
  PRUEFE(e1_protokoll_geraet("@G sp=de si=0 be=1 da=0 fa=0 ts=1 zs=10 v1=5000,360 v2=5000,360",
                             &g));
  PRUEFE(g.temp_schritt == 1 && g.zeit_schritt == 10);
  PRUEFE(e1_protokoll_geraet("@G sp=de si=0 be=1 da=0 fa=0 ts=3 zs=20 v1=5000,360 v2=5000,360",
                             &g));
  PRUEFE(g.einst && g.temp_schritt == 0 && g.zeit_schritt == 0);
  PRUEFE(e1_protokoll_geraet("@G sp=de si=0 be=1 da=0 v1=5000,360 v2=x", &g));
  PRUEFE(!g.einst && !g.vorgabe); /* unvollständig: nicht verwenden */
  char b[40];
  PRUEFE(e1_protokoll_einstellung_befehl(b, sizeof b, "silent", "1") > 0 &&
         !strcmp(b, "einstellung silent 1"));
  PRUEFE(e1_protokoll_einstellung_befehl(b, sizeof b, "display", "30") > 0 &&
         !strcmp(b, "einstellung display 30"));
  PRUEFE(e1_protokoll_einstellung_befehl(b, sizeof b, "einheit", "f") > 0);
  PRUEFE(e1_protokoll_einstellung_befehl(b, sizeof b, "tempschritt", "5") > 0 &&
         !strcmp(b, "einstellung tempschritt 5"));
  PRUEFE(e1_protokoll_einstellung_befehl(b, sizeof b, "tempschritt", "2") == 0);
  PRUEFE(e1_protokoll_einstellung_befehl(b, sizeof b, "zeitschritt", "10") > 0 &&
         !strcmp(b, "einstellung zeitschritt 10"));
  PRUEFE(e1_protokoll_einstellung_befehl(b, sizeof b, "zeitschritt", "5") == 0);
  PRUEFE(e1_protokoll_einstellung_befehl(b, sizeof b, "display", "7") == 0);
  PRUEFE(e1_protokoll_einstellung_befehl(b, sizeof b, "box", "2") == 0);
  PRUEFE(e1_protokoll_einstellung_befehl(b, sizeof b, "einheit", "c;neustart") == 0);
  PRUEFE(e1_protokoll_einstellung_befehl(b, sizeof b, "neustart", "1") == 0);
  PRUEFE(e1_protokoll_einstellung_befehl(b, sizeof b, NULL, "1") == 0);
  char l[16][3];
  PRUEFE(e1_protokoll_sprachen("Sprachen: de en fr ko", l, 16) == 4 && !strcmp(l[3], "ko"));
  PRUEFE(e1_protokoll_sprachen("Sprachen: de en", l, 1) == 1);
  PRUEFE(e1_protokoll_sprachen("Sprachen: de xyz Q en", l, 16) == 2 && !strcmp(l[1], "en"));
  PRUEFE(e1_protokoll_sprachen("Sprache: de", l, 16) == 0);
  char p[24];
  PRUEFE(e1_protokoll_sprache_befehl(p, sizeof p, "el") > 0 && !strcmp(p, "sprache el"));
  PRUEFE(e1_protokoll_sprache_befehl(p, sizeof p, "e") == 0);
  PRUEFE(e1_protokoll_sprache_befehl(p, sizeof p, "de;x") == 0);
  PRUEFE(e1_protokoll_sprache_befehl(p, sizeof p, NULL) == 0);
}

int main(void) {
  test_sprache();
  test_zeile();
  test_status();
  test_antwort();
  test_befehl();
  test_wlan();
  test_ereignis();
  printf("test_protokoll: %s\n", fehler ? "FEHLER" : "ok");
  return fehler != 0;
}
