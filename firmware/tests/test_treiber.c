/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Protokolltests gegen nachgebildete Gegenstellen (I²C-Sensor, XPT2046, LCD). */
#include <string.h>

#include "e1/i2c_soft.h"
#include "e1/lcd_ili.h"
#include "e1/sensor.h"
#include "e1/xpt2046.h"
#include "pruefung.h"

/* ---- I²C-Sensor (HDC1080-artig) auf Bitebene ---- */
typedef struct {
  bool scl, sda_m, sda_s;
  int bit;          /* Bitzähler im Byte, -1 = untätig */
  uint8_t byte;
  int phase;        /* 0 Adresse, 1+ Datenbytes */
  bool lesen, ack_phase, sende;
  uint8_t zeiger;
  uint8_t reg[4];   /* Ausgabe T_hi T_lo RH_hi RH_lo */
  int lese_index;
  uint16_t konfig;
  int konfig_bytes;
  int messungen;
  bool bereit;      /* Messung fertig */
  bool anwesend;
  int stops;
} sensor_t;
static sensor_t sen;

static bool sda_leitung(void) { return sen.sda_m && sen.sda_s; }

static void sensor_bit_ausgeben(void) {
  const uint8_t b = sen.reg[sen.lese_index & 3];
  sen.sda_s = ((b >> (7 - sen.bit)) & 1u) != 0u;
}

/* sen.bit = Anzahl der im aktuellen Byte übertragenen Bits, -1 = untätig */
static void byte_fertig(void) {
  sen.ack_phase = true;
  if (sen.sende) {
    sen.sda_s = true; /* Master quittiert */
    return;
  }
  bool ack = true;
  if (sen.phase == 0) {
    if ((sen.byte & 0xFEu) != 0x80u) ack = false;
    sen.lesen = (sen.byte & 1u) != 0u;
    if (ack && sen.lesen) {
      if (!sen.bereit) ack = false;
      else {
        sen.sende = true;
        sen.lese_index = -1;
      }
    }
  } else if (sen.phase == 1) {
    sen.zeiger = sen.byte;
    if (sen.zeiger == 0x00) {
      ++sen.messungen;
      sen.bereit = true;
    }
  } else if (sen.zeiger == 0x02) {
    sen.konfig = (uint16_t)(((unsigned)sen.konfig << 8) | sen.byte);
    ++sen.konfig_bytes;
  }
  ++sen.phase;
  sen.byte = 0;
  if (!ack) {
    sen.sende = false;
    sen.ack_phase = false;
    sen.sda_s = true;
    sen.bit = -1;
    return;
  }
  sen.sda_s = false;
}

static void i2c_scl(void *c, bool h) {
  (void)c;
  const bool vorher = sen.scl;
  sen.scl = h;
  if (!sen.anwesend || sen.bit < 0) return;
  if (!vorher && h) { /* steigende Flanke: Bit gilt */
    if (sen.ack_phase) {
      if (sen.sende && sda_leitung()) { /* NACK des Masters: Ende */
        sen.bit = -1;
        sen.sende = false;
        sen.ack_phase = false;
        sen.sda_s = true;
      }
      return;
    }
    if (!sen.sende) sen.byte = (uint8_t)(((unsigned)sen.byte << 1) | (sda_leitung() ? 1u : 0u));
    ++sen.bit;
  } else if (vorher && !h) { /* fallende Flanke: nächstes Bit anlegen */
    if (sen.ack_phase) {
      sen.ack_phase = false;
      sen.sda_s = true;
      sen.bit = 0;
      if (sen.sende) {
        ++sen.lese_index;
        sensor_bit_ausgeben();
      }
      return;
    }
    if (sen.bit == 8) {
      byte_fertig();
    } else if (sen.sende) {
      sensor_bit_ausgeben();
    }
  }
}

static void i2c_sda(void *c, bool h) {
  (void)c;
  const bool vorher = sda_leitung();
  sen.sda_m = h;
  if (!sen.scl) return;
  if (vorher && !sda_leitung()) { /* START */
    sen.bit = 0; sen.byte = 0; sen.phase = 0; sen.sende = false; sen.ack_phase = false;
  } else if (!vorher && sda_leitung()) { /* STOP */
    sen.bit = -1;
    ++sen.stops;
  }
}
static bool i2c_lesen(void *c) { (void)c; return sda_leitung(); }
static void i2c_warten(void *c) { (void)c; }

static void test_i2c_hdc(void) {
  memset(&sen, 0, sizeof sen);
  sen.scl = sen.sda_m = sen.sda_s = true;
  sen.bit = -1;
  sen.anwesend = true;
  const e1_i2c_t bus = {i2c_scl, i2c_sda, i2c_lesen, i2c_warten, NULL};
  sen.reg[0] = 0x66; sen.reg[1] = 0x64; sen.reg[2] = 0x80; sen.reg[3] = 0x00;
  PRUEFE(e1_hdc_konfigurieren(&bus));
  PRUEFE_GLEICH(sen.konfig, 0x1000);
  uint8_t roh[4] = {0};
  PRUEFE(!e1_hdc_abholen(&bus, roh)); /* noch keine Messung -> NACK */
  PRUEFE(e1_hdc_ausloesen(&bus));
  PRUEFE_GLEICH(sen.messungen, 1);
  PRUEFE(e1_hdc_abholen(&bus, roh));
  PRUEFE(roh[0] == 0x66 && roh[1] == 0x64 && roh[2] == 0x80 && roh[3] == 0x00);
  e1_messwert_t m;
  PRUEFE_GLEICH(e1_sensor_umrechnen(roh, &m), E1_SENSOR_OK);
  PRUEFE_GLEICH(m.feuchte_p100, 5000);
  PRUEFE(sda_leitung() && sen.scl); /* Bus frei */
  /* Kein Sensor: NACK auf Adresse */
  sen.anwesend = false;
  PRUEFE(!e1_hdc_ausloesen(&bus));
  PRUEFE(!e1_hdc_abholen(&bus, roh));
  e1_i2c_freigeben(&bus);
  PRUEFE(sda_leitung() && sen.scl);
}

/* ---- XPT2046 ---- */
static struct {
  bool cs, clk, miso;
  int bits;
  uint8_t befehl;
  uint16_t antwort;
  int lesebit;
  uint16_t x, y, z1;
  bool gedrueckt;
  int messungen;
} xpt;

static void x_cs(void *c, bool h) { (void)c; xpt.cs = h; xpt.bits = 0; xpt.lesebit = -1; }
static bool x_mosi_wert;
static void x_mosi(void *c, bool h) { (void)c; x_mosi_wert = h; }
static void x_clk(void *c, bool h) {
  (void)c;
  const bool steigend = !xpt.clk && h;
  xpt.clk = h;
  if (xpt.cs || !steigend) return;
  if (xpt.lesebit >= 0) {
    const int i = xpt.lesebit++;
    xpt.miso = (i >= 1 && i <= 12) ? (((unsigned)xpt.antwort >> (unsigned)(12 - i)) & 1u) != 0u : false;
    if (xpt.lesebit >= 16) { xpt.lesebit = -1; xpt.bits = 0; }
    return;
  }
  xpt.befehl = (uint8_t)(((unsigned)xpt.befehl << 1) | (x_mosi_wert ? 1u : 0u));
  if (++xpt.bits == 8) {
    const uint8_t kanal = (xpt.befehl >> 4) & 7u;
    ++xpt.messungen;
    xpt.antwort = kanal == 5 ? xpt.x : kanal == 1 ? xpt.y : kanal == 3 ? (xpt.gedrueckt ? xpt.z1 : 0) : 0;
    xpt.lesebit = 0;
  }
}
static bool x_miso(void *c) { (void)c; return xpt.miso; }

static void test_xpt(void) {
  memset(&xpt, 0, sizeof xpt);
  xpt.cs = true;
  xpt.lesebit = -1;
  const e1_xpt_bus_t bus = {x_cs, x_clk, x_mosi, x_miso, i2c_warten, NULL};
  xpt.x = 3123; xpt.y = 456; xpt.z1 = 900;
  uint16_t x = 0, y = 0;
  PRUEFE(!e1_xpt_lesen(&bus, &x, &y)); /* nicht gedrückt */
  xpt.gedrueckt = true;
  PRUEFE(e1_xpt_lesen(&bus, &x, &y));
  PRUEFE_GLEICH(x, 3123);
  PRUEFE_GLEICH(y, 456);
  PRUEFE(xpt.cs);
  bus.cs(NULL, false);
  PRUEFE_GLEICH(e1_xpt_messen(&bus, 0xD0), 3123); /* Einzelmessung */
  bus.cs(NULL, true);
  /* MISO dauerhaft 1 (kein Controller): nie gedrückt */
  xpt.x = xpt.y = xpt.z1 = 0x0FFF;
  PRUEFE(!e1_xpt_lesen(&bus, &x, &y));
  /* Koordinate am Anschlag: verwerfen */
  xpt.z1 = 900;
  xpt.x = 0x0FFF;
  xpt.y = 500;
  PRUEFE(!e1_xpt_lesen(&bus, &x, &y));
}

/* ---- LCD ---- */
static uint8_t protokoll[2048];
static unsigned protokoll_n;
static uint16_t id_antwort[4];
static unsigned id_i;
static uint32_t pausen;
static void l_befehl(void *c, uint8_t b) { (void)c; if (protokoll_n < sizeof protokoll - 1) { protokoll[protokoll_n++] = 0xFF; protokoll[protokoll_n++] = b; } id_i = 0; }
static void l_daten(void *c, uint16_t d) { (void)c; if (protokoll_n < sizeof protokoll) protokoll[protokoll_n++] = (uint8_t)d; }
static uint16_t l_lesen(void *c) { (void)c; return id_antwort[id_i++ & 3]; }
static void l_warten(void *c, uint32_t ms) { (void)c; pausen += ms; }

static bool enthaelt_befehl(uint8_t b, const uint8_t *daten, unsigned n) {
  for (unsigned i = 0; i + 1 + n < protokoll_n; ++i) {
    if (protokoll[i] == 0xFF && protokoll[i + 1] == b && memcmp(&protokoll[i + 2], daten, n) == 0) return true;
  }
  return false;
}

static void test_lcd(void) {
  const e1_lcd_bus_t bus = {l_befehl, l_daten, l_lesen, l_warten, NULL};
  uint16_t id = 0;
  const uint16_t a[4] = {0x00, 0x00, 0x94, 0x88};
  memcpy(id_antwort, a, sizeof a);
  PRUEFE_GLEICH(e1_lcd_erkennen(&bus, &id), E1_LCD_ILI9488);
  PRUEFE_GLEICH(id, 0x9488);
  id_antwort[2] = 0x77; id_antwort[3] = 0x96;
  PRUEFE_GLEICH(e1_lcd_erkennen(&bus, &id), E1_LCD_ST7796);
  id_antwort[2] = 0x12; id_antwort[3] = 0x34;
  PRUEFE_GLEICH(e1_lcd_erkennen(&bus, &id), E1_LCD_UNBEKANNT);

  static const e1_lcd_typ_t typen[3] = {E1_LCD_ILI9488, E1_LCD_ST7796, E1_LCD_ILI9486};
  static const uint8_t madctl[1] = {0xE8}; /* MY|MX|MV|BGR, Querformat */
  static const uint8_t colmod[1] = {0x55}; /* RGB565 */
  for (unsigned t = 0; t < 3u; ++t) {
    protokoll_n = 0;
    pausen = 0;
    e1_lcd_init(&bus, typen[t]);
    PRUEFE(protokoll[0] == 0xFF && protokoll[1] == 0x01); /* Reset zuerst */
    PRUEFE(enthaelt_befehl(0x36, madctl, 1));
    PRUEFE(enthaelt_befehl(0x3A, colmod, 1));
    static const uint8_t leer[1] = {0};
    PRUEFE(enthaelt_befehl(0x11, leer, 0));
    PRUEFE(protokoll[protokoll_n - 2] == 0xFF && protokoll[protokoll_n - 1] == 0x29); /* Display an zuletzt */
    PRUEFE(pausen >= 240u);
  }
  protokoll_n = 0;
  e1_lcd_fenster(&bus, 10, 20, 479, 319);
  const uint8_t erwartet[] = {0xFF, 0x2A, 0, 10, 1, 0xDF, 0xFF, 0x2B, 0, 20, 1, 0x3F, 0xFF, 0x2C};
  PRUEFE_GLEICH(protokoll_n, sizeof erwartet);
  PRUEFE(memcmp(protokoll, erwartet, sizeof erwartet) == 0);
}

int main(void) {
  test_i2c_hdc();
  test_xpt();
  test_lcd();
  return pruefung_ende("test_treiber");
}
