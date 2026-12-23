/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * PC-Simulator: dieselbe Anwendung (e1_app) wie auf dem Gerät, mit der
 * PC-HAL (Ersatzkammern). SDL-Fenster 480×320, Maus = Touch.
 *
 *   e1_simulator              Zoom 2 (Standard)
 *   e1_simulator --zoom 1     Pixel 1:1
 *   e1_simulator --echt       Originalgröße in mm (3,5″, 73,4 mm breit) nach
 *                             der DPI-Angabe des Monitors
 *   e1_simulator --echt --dpi 201   DPI selbst angeben (z. B. bei Skalierung)
 */
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "lvgl.h"
#include LV_SDL_INCLUDE_PATH
#include "szenario.h"

static e1_szenario_t s;
static unsigned tempo = 1;

/* Sichtbare Breite des 3,5″-Displays (480 × 320, Seitenverhältnis 3:2) */
#define DISPLAY_BREITE_MM 73.44f

/* Zoom aus den Aufrufargumenten; bei --echt aus der Monitor-DPI. */
static float zoom_bestimmen(int argc, char **argv) {
  float zoom = 2.0f, dpi = 0.0f;
  bool echt = false;
  for (int i = 1; i < argc; ++i) {
    if (!strcmp(argv[i], "--zoom") && i + 1 < argc) {
      zoom = strtof(argv[++i], NULL);
    } else if (!strcmp(argv[i], "--dpi") && i + 1 < argc) {
      dpi = strtof(argv[++i], NULL);
    } else if (!strcmp(argv[i], "--echt")) {
      echt = true;
    } else {
      fprintf(stderr, "Aufruf: %s [--zoom Z] [--echt [--dpi D]]\n", argv[0]);
      exit(2);
    }
  }
  if (echt) {
    float hdpi = 0.0f;
    if (dpi <= 0.0f && SDL_GetDisplayDPI(0, NULL, &hdpi, NULL) == 0) dpi = hdpi;
    if (dpi <= 0.0f) dpi = 96.0f;
    zoom = DISPLAY_BREITE_MM / 25.4f * dpi / 480.0f;
    printf("Originalgröße: %.0f dpi -> Zoom %.2f (Fensterbreite %.0f px). Mit dem Lineal\n"
           "prüfen: der Bildbereich sollte %.1f mm breit sein, sonst --dpi anpassen.\n",
           (double)dpi, (double)zoom, (double)(480.0f * zoom), (double)DISPLAY_BREITE_MM);
  }
  if (zoom < 0.25f) zoom = 0.25f;
  if (zoom > 8.0f) zoom = 8.0f;
  return zoom;
}

static const char *hilfe =
    "E1-Simulator – Tasten (Fenster muss aktiv sein):\n"
    "  1 / 2   Box 1 / 2 abnehmen bzw. aufsetzen\n"
    "  Q / W   Sensor Box 1 / 2 defekt ein/aus\n"
    "  H / J   Heizung Box 1 / 2 ohne Wirkung ein/aus\n"
    "  T       Triac Box 1 durchlegiert (heizt immer) ein/aus\n"
    "  + / -   Simulationstempo (1, 10, 60, 600)\n"
    "Serielle Konsole: Befehle hier im Terminal eingeben (\"hilfe\").\n";

static void titel_setzen(lv_display_t *d) {
  char t[200];
  snprintf(t, sizeof t, "E1-Simulator x%u%s | Box1 %s%s%s%s L%u%% | Box2 %s%s%s L%u%%", tempo,
           e1_sim.licht ? "" : " | DISPLAY AUS",
           e1_sim.box[0] ? "da" : "WEG", e1_sim.sensor_defekt[0] ? " Sensor!" : "",
           e1_sim.ersatz[0].heizung_defekt ? " Heizung!" : "",
           e1_sim.ersatz[0].triac_dauer_an ? " Triac!" : "", (unsigned)e1_sim.luefter[0],
           e1_sim.box[1] ? "da" : "WEG", e1_sim.sensor_defekt[1] ? " Sensor!" : "",
           e1_sim.ersatz[1].heizung_defekt ? " Heizung!" : "", (unsigned)e1_sim.luefter[1]);
  lv_sdl_window_set_title(d, t);
}

/* Terminal-Eingabe (nicht blockierend) an die Konsole der Anwendung */
static void konsole_stdin(void) {
  char p[128];
  const ssize_t n = read(STDIN_FILENO, p, sizeof p - 1u);
  if (n <= 0) return;
  p[n] = 0;
  e1_sim_konsole_eingeben(p);
  e1_sim_konsole_leeren();
}

static bool taste(const Uint8 *zustand, SDL_Scancode code, bool *vorher) {
  const bool jetzt = zustand[code] != 0;
  const bool flanke = jetzt && !*vorher;
  *vorher = jetzt;
  return flanke;
}

int main(int argc, char **argv) {
  lv_init();
  SDL_Init(SDL_INIT_VIDEO); /* für die DPI-Abfrage vor dem Fenster */
  const float zoom = zoom_bestimmen(argc, argv);
  lv_display_t *d = lv_sdl_window_create(480, 320);
  lv_sdl_window_set_zoom(d, zoom);
  (void)lv_sdl_mouse_create();

  e1_szenario_init(&s, 22.0, E1_VERSION " (Simulator)");
  e1_ui_startbild_zeigen(&s.app.ui, 2000);
  printf("%s", hilfe);
  e1_sim.konsole_stdout = true;
  (void)fcntl(STDIN_FILENO, F_SETFL, fcntl(STDIN_FILENO, F_GETFL) | O_NONBLOCK);
  titel_setzen(d);

  static bool vorher[12];
  uint32_t letzte = SDL_GetTicks();
  uint32_t letzter_titel = letzte;
  for (;;) {
    const uint32_t jetzt = SDL_GetTicks();
    uint32_t dt = (jetzt - letzte) * tempo;
    letzte = jetzt;
    if (dt > 600000u) dt = 600000u;
    e1_szenario_laufen(&s, dt);

    int mx = 0, my = 0;
    const Uint32 tasten = SDL_GetMouseState(&mx, &my);
    e1_sim_touch((tasten & SDL_BUTTON_LMASK) != 0, (int)((float)mx / zoom),
                 (int)((float)my / zoom));

    const Uint8 *k = SDL_GetKeyboardState(NULL);
    if (taste(k, SDL_SCANCODE_1, &vorher[0])) e1_sim.box[0] = !e1_sim.box[0];
    if (taste(k, SDL_SCANCODE_2, &vorher[1])) e1_sim.box[1] = !e1_sim.box[1];
    if (taste(k, SDL_SCANCODE_Q, &vorher[2])) e1_sim.sensor_defekt[0] = !e1_sim.sensor_defekt[0];
    if (taste(k, SDL_SCANCODE_W, &vorher[3])) e1_sim.sensor_defekt[1] = !e1_sim.sensor_defekt[1];
    if (taste(k, SDL_SCANCODE_H, &vorher[4])) e1_sim.ersatz[0].heizung_defekt = !e1_sim.ersatz[0].heizung_defekt;
    if (taste(k, SDL_SCANCODE_J, &vorher[5])) e1_sim.ersatz[1].heizung_defekt = !e1_sim.ersatz[1].heizung_defekt;
    if (taste(k, SDL_SCANCODE_T, &vorher[6])) e1_sim.ersatz[0].triac_dauer_an = !e1_sim.ersatz[0].triac_dauer_an;
    /* Jede Taste einzeln abfragen (kein ||), damit alle ihren Zustand aktualisieren. */
    bool plus = taste(k, SDL_SCANCODE_KP_PLUS, &vorher[7]);
    plus = taste(k, SDL_SCANCODE_EQUALS, &vorher[8]) || plus;
    plus = taste(k, SDL_SCANCODE_RIGHTBRACKET, &vorher[9]) || plus;
    bool minus = taste(k, SDL_SCANCODE_KP_MINUS, &vorher[10]);
    minus = taste(k, SDL_SCANCODE_MINUS, &vorher[11]) || minus;
    if (plus) tempo = tempo == 1u ? 10u : tempo == 10u ? 60u : 600u;
    if (minus) tempo = tempo == 600u ? 60u : tempo == 60u ? 10u : 1u;
    if (jetzt - letzter_titel >= 250u) {
      letzter_titel = jetzt;
      titel_setzen(d);
    }
    konsole_stdin();
    lv_timer_handler();
    SDL_Delay(5);
  }
}
