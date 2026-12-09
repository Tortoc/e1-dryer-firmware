/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef E1_PROTOKOLL_H
#define E1_PROTOKOLL_H

/*
 * Textprotokoll zur Konsole der E1-Firmware (USART1, 115200 8N1), siehe
 * esp32/README.md. Reine Zeichenkettenverarbeitung ohne ESP-IDF, damit auf
 * dem Host testbar (test/test_protokoll.c).
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define E1_BOXEN 2u
#define E1_SPRACHEN_MAX 16u /* Display-Sprachen der Firmware (derzeit 14) */
/* Grenzen wie in der E1-Firmware (firmware/core/include/e1/kammer.h) */
#define E1_SOLL_MIN_GRAD 35
#define E1_SOLL_MAX_GRAD 80
/* dieselben Grenzen in °F (Start in °F ab Firmware 0.21.0) */
#define E1_SOLL_MIN_GRAD_F 95
#define E1_SOLL_MAX_GRAD_F 176
#define E1_DAUER_MAX_MIN (99 * 60 + 59)

typedef struct {
  bool gueltig;         /* Zeile vollständig gelesen */
  char zustand[12];     /* bereit, trocknen, pause, fertig, fehler */
  int fehler;           /* 0 = keiner */
  int32_t soll_c100;
  bool messung;         /* ist/rf gültig */
  int32_t ist_c100;
  int32_t rf_p100;
  uint32_t rest_s;
  uint16_t leistung_promille;
  uint8_t luefter;      /* % */
  bool box;             /* Box auf dem Sockel */
  bool kuehler;         /* Kühlkörper-Lüfter */
} e1_box_status_t;

/* Entfernt Prompts ("> ") und Zeilenende; liefert den Anfang der Nutzdaten. */
const char *e1_protokoll_zeile(char *zeile);

/* "@S1 z=… f=… soll=… ist=… rf=… rest=… p=… l=… box=… kl=…".
 * true und Index 0/1, wenn die Zeile eine vollständige Statuszeile ist. */
bool e1_protokoll_status(const char *zeile, unsigned *box, e1_box_status_t *s);

/* Ereigniszeile, von der E1-Firmware von selbst gesendet:
 * "@E1 start", "@E1 fertig", "@E1 fehler f=<Code>", "@E1 box". art erhält
 * den Namen (start/fertig/fehler/box), fehler den Code (sonst 0). */
#define E1_EREIGNIS_NAME_MAX 8u
bool e1_protokoll_ereignis(const char *zeile, unsigned *box, char art[E1_EREIGNIS_NAME_MAX],
                           int *fehler);

/* Gerätezeile vor den Statuszeilen:
 * "@G sp=de si=0 be=1 da=0 fa=0 ts=5 zs=30 v1=5000,360 v2=5000,360"
 * Display-Sprache (ISO 639-1), Einstellungen der Seite System (Silent,
 * Box-Erkennung, Display aus in min, Fahrenheit, Temperaturschritt in °C,
 * Zeitschritt in min) und Vorgaben je Box (Soll in 1/100 °C, Dauer in
 * min). Firmware vor 0.20.0 sendet nur sp, vor 0.21.0 kein ts/zs. */
typedef struct {
  char sprache[3];
  bool einst;               /* si, be, da, fa gelesen */
  bool silent;
  bool box_erkennung;
  uint8_t display_aus_min;  /* 0 = nie */
  bool fahrenheit;
  uint8_t temp_schritt;     /* 1 oder 5 (°C); 0 = nicht gemeldet */
  uint8_t zeit_schritt;     /* 10 oder 30 (min); 0 = nicht gemeldet */
  bool vorgabe;             /* v1, v2 gelesen */
  int32_t vorgabe_soll_c100[E1_BOXEN];
  uint32_t vorgabe_min[E1_BOXEN];
} e1_geraet_t;

/* true, wenn die Zeile eine Gerätezeile mit gültiger Sprache ist. */
bool e1_protokoll_geraet(const char *zeile, e1_geraet_t *g);

/* Sprachkürzel: genau zwei Kleinbuchstaben. */
bool e1_protokoll_kuerzel_gueltig(const char *k);

/* Antwort auf "sprachen" ("Sprachen: de en …") in Kürzel zerlegen;
 * liefert die Anzahl (höchstens max). */
size_t e1_protokoll_sprachen(const char *zeile, char kuerzel[][3], size_t max);

typedef enum { E1_ANTWORT_KEINE = 0, E1_ANTWORT_OK, E1_ANTWORT_FEHLER } e1_antwort_t;

/* Erkennt "ok", "Fehler: …" und "Unbekannter Befehl…"; grund erhält den Text. */
e1_antwort_t e1_protokoll_antwort(const char *zeile, char *grund, size_t n);

/* Baut einen erlaubten Befehl (start/pause/weiter/stopp/quittieren) für
 * box 1|2. temp/min nur bei start; temp in ganzen °C oder mit fahrenheit in
 * ganzen °F ("start 1 110f 240", ab Firmware 0.21.0). Liefert die Länge
 * (ohne '\n') oder 0 bei ungültigen Werten. Nur diese Befehle gelangen vom
 * Netz zur Konsole. */
size_t e1_protokoll_befehl(char *puf, size_t n, const char *befehl, unsigned box, int temp,
                           int min, bool fahrenheit);
/* Adresse fürs Display des Trockners (ab Firmware 0.21.0): "wlan <ip>",
 * im Hotspot "wlan hotspot <ip>", ohne Adresse (ip leer/NULL) "wlan -".
 * 0 bei zu langer Adresse. */
size_t e1_protokoll_wlan_befehl(char *puf, size_t n, const char *ip, bool hotspot);
/* "sprache <kürzel>"; 0 bei ungültigem Kürzel. */
size_t e1_protokoll_sprache_befehl(char *puf, size_t n, const char *kuerzel);
/* "einstellung <name> <wert>" für silent|box (0|1), display (0|1|5|10|30),
 * einheit (c|f), tempschritt (1|5) und zeitschritt (10|30); 0 bei
 * unbekanntem Namen oder ungültigem Wert. */
size_t e1_protokoll_einstellung_befehl(char *puf, size_t n, const char *name, const char *wert);

#endif
