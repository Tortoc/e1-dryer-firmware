/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef E1_UI_H
#define E1_UI_H

/*
 * Bedienoberfläche des E1 (480×320, Touch) mit LVGL.
 *
 * Aufbau nah am Original: links eine Navigationsleiste, rechts die Seiten
 * Start (beide Boxen als Karten; Antippen öffnet das Einstellen-Overlay für
 * Temperatur und Zeit dieser Box), Voreinstellungen (Materialvorgaben) und System (Zahnrad, zwei Blätterseiten:
 * Silent, Box-Erkennung, Display aus, Temperatureinheit | Sprache,
 * Zeitformat, Firmware-Update, Kalibrieren, Version). Alle Grafiken sind eigene
 * LVGL-Elemente bzw. Symbole aus FontAwesome 5 Free.
 *
 * Die Oberfläche greift nur über die Befehle von e1_kammer_t auf die
 * Steuerung zu. Messwerte liefert die Anwendung in e1_ui_messung_t.
 */
#include <stdbool.h>
#include <stdint.h>

#include "e1/einstellungen.h"
#include "e1/kammer.h"
#include "e1/touch_kal.h"
#include "e1_texte.h"
#include "lvgl.h"

/* Sprachauswahl: wählbar sind ohne CJK-Schriften (kompakte Variante) nur die
 * Sprachen des SPI-Pakets. Verteilt auf möglichst wenige Seiten mit
 * höchstens E1_UI_SPRACHEN_MAX_SEITE Knöpfen (2 Spalten), gleichmäßig
 * gefüllt: 14 → 7 + 7, 11 → 6 + 5. */
#if defined(E1_CJK)
#define E1_UI_SPRACHEN_WAEHLBAR ((unsigned)E1_SPRACHEN)
#else
#define E1_UI_SPRACHEN_WAEHLBAR ((unsigned)E1_SPRACHEN_PAKET)
#endif
#define E1_UI_SPRACHEN_MAX_SEITE 8u
#define E1_UI_SPRACHEN_SEITEN \
  ((E1_UI_SPRACHEN_WAEHLBAR + E1_UI_SPRACHEN_MAX_SEITE - 1u) / E1_UI_SPRACHEN_MAX_SEITE)
#define E1_UI_SPRACHEN_PRO_SEITE \
  ((E1_UI_SPRACHEN_WAEHLBAR + E1_UI_SPRACHEN_SEITEN - 1u) / E1_UI_SPRACHEN_SEITEN)

#define E1_UI_KAMMERN 2u

typedef struct {
  bool gueltig;
  int32_t temperatur_c100;
  int32_t feuchte_p100;
} e1_ui_messung_t;

typedef enum {
  E1_SEITE_START = 0,
  E1_SEITE_SYSTEM,
  E1_SEITE_DIAGNOSE, /* versteckt: langer Druck auf die Firmware-Zeile */
  E1_SEITEN
} e1_seite_t;
#define E1_SYSTEM_SEITEN 3u /* Blätterseiten der Seite System */

typedef enum {
  E1_DIALOG_KEINER = 0,
  E1_DIALOG_HINWEIS,
  E1_DIALOG_FERTIG,
  E1_DIALOG_FEHLER,
  E1_DIALOG_START, /* Auswahl Box 1 / Box 2 / Beide / Abbrechen */
  E1_DIALOG_PAUSE,
  E1_DIALOG_STOPP,
  E1_DIALOG_UPDATE,
  E1_DIALOG_SPRACHE
} e1_dialog_t;

/* Wird nach jedem ausgeführten Befehl aufgerufen; die Anwendung sollte
 * dann sofort einen Kammerzyklus ausführen (z. B. Heizung bei Pause aus). */
typedef void (*e1_ui_nach_befehl_t)(void *kontext, unsigned kammer);

typedef e1_vorgabe_t e1_ui_vorgabe_t;

/* Interner Zustand; Felder nur über die Funktionen unten ändern.
 * Die Widget-Zeiger sind für Tests sichtbar. */
typedef struct {
  e1_kammer_t *kammer[E1_UI_KAMMERN];
  const e1_ui_messung_t *messung; /* Feld mit E1_UI_KAMMERN Einträgen */
  e1_ui_nach_befehl_t nach_befehl;
  void *kontext;
  const char *version;

  e1_sprache_t sprache;
  bool fahrenheit;    /* Standard: Celsius */
  bool box_erkennung; /* Standard: ein; wird an die Kammern weitergegeben */
  bool silent;        /* Lüfter 70 % */
  uint8_t display_aus_min; /* 0 = nie (e1_einst_display_aus_min) */
  uint8_t temp_schritt_c;  /* −/+ der Solltemperatur: 1 = fein (1 °C / 5 °F),
                            * 5 = grob (5 °C / 10 °F) */
  uint8_t zeit_schritt_min; /* −/+ der Minuten: 10 oder 30 min */

  /* Touch-Kalibrierung: Rohwerte von der Anwendung, Ergebnis für sie */
  bool (*touch_roh)(uint16_t *x, uint16_t *y);
  e1_touch_kal_t touch_kal;
  bool touch_neu_kalibriert;
  lv_obj_t *kal_ebene;
  lv_obj_t *kal_text;
  lv_obj_t *kal_kreuz;
  lv_timer_t *kal_zeit;
  unsigned kal_punkt;
  unsigned kal_proben;
  bool kal_warte_loslassen;
  unsigned kal_leerlauf; /* Abfragen ohne Berührung */
  int32_t kal_summe_x, kal_summe_y;
  e1_punkt_t kal_roh[3];

  /* Diagnose: Text liefert die Anwendung; Testausgänge 0..3 = PB10, PB12,
   * PB13, PB14. Solange die Seite offen ist, hält die Anwendung die Heizung
   * aus und steuert die Lüfterausgänge nur über test_an. */
  void (*diagnose_text)(void *kontext, char *puffer, unsigned groesse);
  void (*testausgang)(void *kontext, unsigned nr, bool an);
  /* Neustart für das Update per USB-Stick (Bootloader sucht update.GZH) */
  void (*neustart)(void *kontext);
  bool test_an[4];
  lv_obj_t *diag_text;
  lv_obj_t *diag_knopf[4];
  e1_seite_t seite;
  unsigned box;          /* Box im Einstellen-Overlay */
  unsigned auswahl;      /* lang gedrückte Box-Karte: 0 = keine, 1 = Box 1, 2 = Box 2 */
  bool lang_gedrueckt;   /* das folgende CLICKED gehört zu einem langen Druck */
  unsigned system_seite; /* Blätterseite der Seite System (0 = Steuerung,
                          * 1 = Anzeige, 2 = Gerät) */
  unsigned sprache_seite; /* E1_UI_SPRACHEN_PRO_SEITE Sprachen je Auswahlseite */
  e1_ui_vorgabe_t vorgabe[E1_UI_KAMMERN]; /* zuletzt gestartet je Box */
  e1_ui_vorgabe_t entwurf;                /* Werte auf der Seite Einstellen */
  e1_kammer_zustand_t gemeldet[E1_UI_KAMMERN];

  e1_dialog_t dialog;
  unsigned dialog_box;
  char dialog_titel[128];
  char dialog_text[256];
  /* Name der Update-Datei für den Hinweis (NULL = update.GZH) */
  const char *update_datei;

  /* Verzögerte Änderungen (nach dem auslösenden Ereignis, lv_async_call) */
  bool async_geplant;
  bool ziel_neu_aufbauen;
  bool ziel_dialog;
  bool dialog_spaeter; /* im Ereignis eines Dialogknopfs: erst danach zeichnen */
  bool einstellen_offen;  /* Einstellen-Overlay (Temperatur/Zeit einer Box) */
  bool ziel_einstellen;   /* Overlay nach dem Ereignis neu zeichnen */
  /* Tastenfeld im Einstellen-Overlay (Antippen eines Werts): 0 = zu, sonst
   * Wert + 1 (Temperatur, Dauer; Dauer als Ziffern h:mm, z. B. „630“). Solange tf_alt gilt, steht der
   * alte Wert grau hinterlegt in tf_eingabe; die erste Ziffer ersetzt ihn. */
  unsigned tastenfeld;
  char tf_eingabe[5];
  bool tf_alt;
  char wlan[16];     /* Adresse des WLAN-Moduls, leer = unbekannt */
  bool wlan_hotspot;
  e1_seite_t ziel_seite;

  /* Widgets */
  lv_obj_t *inhalt;     /* Behälter der sichtbaren Seite */
  lv_obj_t *einstellen_ebene; /* Overlay über der Seite, unter den Dialogen */
  e1_seite_t gebaut;    /* aktuell aufgebaute Seite (E1_SEITEN = keine) */
  /* Startseite: je Box eine Karte (Antippen = Einstellen), unten Start,
   * Pause, Stopp für beide Boxen (jeweils mit Auswahldialog) und System */
  lv_obj_t *tab[E1_UI_KAMMERN];
  lv_obj_t *tab_status[E1_UI_KAMMERN];
  lv_obj_t *ist[E1_UI_KAMMERN];
  lv_obj_t *soll[E1_UI_KAMMERN];
  lv_obj_t *feuchte[E1_UI_KAMMERN];
  lv_obj_t *restzeit[E1_UI_KAMMERN];
  lv_obj_t *bearbeiten[E1_UI_KAMMERN]; /* Stift auf der Karte: Einstellen-Overlay */
  lv_obj_t *knopf_start;
  lv_obj_t *knopf_pause;
  lv_obj_t *knopf_stopp;
  lv_obj_t *knopf_system; /* Startseite unten rechts: Seite System */
  lv_obj_t *knopf_home;   /* Seite System, gleiche Stelle: zurück zur Startseite */
  lv_obj_t *wert[2];   /* Einstellen: Temperatur, Dauer (h:mm) */
  lv_obj_t *minus[2];
  lv_obj_t *plus[2];
  lv_obj_t *knopf_uebernehmen;
  lv_obj_t *vorlage_name;     /* Einstellen: Voreinstellung oder „Eigene“ */
  lv_obj_t *vorlage_knopf[2]; /* ‹ und › */
  lv_obj_t *tf_anzeige;   /* Tastenfeld: eingegebener bzw. alter Wert */
  lv_obj_t *tf_ziffer[10];
  lv_obj_t *tf_loeschen;  /* ⌫: letzte Ziffer bzw. alten Wert löschen */
  lv_obj_t *tf_ok;        /* nur bei gültigem Wert aktiv */
  lv_obj_t *tf_abbrechen;
  lv_obj_t *display_aus_wert;
  lv_obj_t *display_aus_minus;
  lv_obj_t *display_aus_plus;
  lv_obj_t *knopf_update;
  lv_obj_t *knopf_kalibrieren;
  lv_obj_t *info_zeile; /* Firmware-Version (langer Druck: Diagnose) */
  lv_obj_t *wlan_wert;  /* Adresse des WLAN-Moduls (Seite 3) */
  lv_obj_t *system_einstellen[E1_UI_KAMMERN]; /* Seite 1: Box N einstellen */
  lv_obj_t *system_seitenzahl;
  lv_obj_t *sprache_auswahl;
  lv_obj_t *startbild; /* Startbild-Ebene, NULL wenn nicht sichtbar */
  lv_timer_t *startbild_zeit;
  lv_obj_t *dialog_ebene;
  /* Dialogknöpfe; Start/Pause/Stopp: 0 Abbrechen, 1 Box 1, 2 Box 2, 3 Beide */
  /* 0 = Abbrechen/OK, 1.. = Auswahl (Boxen bzw. Sprachen) */
  lv_obj_t *dialog_knopf[1u + E1_UI_SPRACHEN_MAX_SEITE];
  lv_obj_t *sprache_vor, *sprache_zurueck;
} e1_ui_t;

/* start: gespeicherte Einstellungen (NULL = Standardwerte). */
void e1_ui_init(e1_ui_t *ui, e1_kammer_t *kammern[E1_UI_KAMMERN],
                const e1_ui_messung_t messungen[E1_UI_KAMMERN],
                e1_ui_nach_befehl_t nach_befehl, void *kontext,
                const char *version, const e1_einstellungen_t *start);
/* Kalibrierbildschirm (3 Kreuze); braucht ui->touch_roh. */
void e1_ui_kalibrierung_starten(e1_ui_t *ui);
/* Einstellen-Overlay für eine Box öffnen (wie Antippen der Box-Karte). */
void e1_ui_einstellen_oeffnen(e1_ui_t *ui, unsigned box);

/* Nur die sichtbare Seite existiert; Widget-Zeiger anderer Seiten sind NULL.
 * Seitenwechsel und Neuaufbau aus Bedienereignissen laufen verzögert über
 * lv_async_call, also beim nächsten lv_timer_handler(). */

/* Periodisch aufrufen (z. B. alle 200 ms): Anzeige auffrischen, Ereignisse
 * (fertig, Fehler, Box abgenommen) als Dialog melden. */
void e1_ui_aktualisieren(e1_ui_t *ui);

void e1_ui_seite_zeigen(e1_ui_t *ui, e1_seite_t seite);
void e1_ui_sprache_setzen(e1_ui_t *ui, e1_sprache_t sprache);
/* Wie die Sprachwahl am Display (z. B. von der Konsole): nur wählbare und
 * verfügbare Sprachen, nicht während der Touch-Kalibrierung; Neuaufbau
 * beim nächsten lv_timer_handler(). false = abgelehnt. */
bool e1_ui_sprache_waehlen(e1_ui_t *ui, e1_sprache_t sprache);
/* Am Display wählbare und vorhandene Sprache? */
bool e1_ui_sprache_waehlbar(e1_sprache_t sprache);
void e1_ui_fahrenheit_setzen(e1_ui_t *ui, bool fahrenheit);
/* Adresse des WLAN-Moduls für System, Seite 3 („192.168.1.23“, im Hotspot
 * mit Vorsatz „Hotspot“); leer oder NULL = unbekannt („–“) */
void e1_ui_wlan_setzen(e1_ui_t *ui, const char *adresse, bool hotspot);
/* Ganze °F in 1/100 °C, gerundet (Tastenfeld, −/+ in °F, Konsole „start … 110f“) */
int32_t e1_ui_fahrenheit_zu_c100(int32_t grad_f);
/* Schritt der −/+-Knöpfe in Grad der Anzeige-Einheit (1/5 °C bzw. 5/10 °F) */
unsigned e1_ui_temp_schritt_grad(const e1_ui_t *ui);
/* Einstellungen der Seite System von außen (Konsole, WLAN-Modul) wie am
 * Display setzen und speichern: Silent und Box-Erkennung 0/1, Display aus
 * in Minuten (nur die Stufen aus e1_einst_display_aus_min), Fahrenheit 0/1,
 * Temperaturschritt 1/5 (°C), Zeitschritt 10/30 (min).
 * Nicht während der Touch-Kalibrierung. false = abgelehnt. */
typedef enum {
  E1_UI_EINST_SILENT,
  E1_UI_EINST_BOX_ERKENNUNG,
  E1_UI_EINST_DISPLAY_AUS,
  E1_UI_EINST_FAHRENHEIT,
  E1_UI_EINST_TEMP_SCHRITT,
  E1_UI_EINST_ZEIT_SCHRITT,
} e1_ui_einst_t;
bool e1_ui_einstellung_setzen(e1_ui_t *ui, e1_ui_einst_t art, unsigned wert);
void e1_ui_box_erkennung_setzen(e1_ui_t *ui, bool aktiv);
/* Startbild (Logo + Version) über der Oberfläche, verschwindet nach dauer_ms. */
void e1_ui_startbild_zeigen(e1_ui_t *ui, uint32_t dauer_ms);

#endif
