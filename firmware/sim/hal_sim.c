/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "hal_sim.h"

#include <stdio.h>
#include <string.h>

#include "e1_hal.h"

e1_sim_t e1_sim;

void e1_sim_init(double t_start, bool flash_behalten) {
  uint8_t flash[E1_SIM_FLASH_GROESSE];
  memcpy(flash, e1_sim.flash, sizeof flash);
  const bool eigener_bootloader = e1_sim.eigener_bootloader;
  memset(&e1_sim, 0, sizeof e1_sim);
  if (flash_behalten) {
    memcpy(e1_sim.flash, flash, sizeof flash);
    e1_sim.eigener_bootloader = eigener_bootloader;
  } else {
    memset(e1_sim.flash, 0xFF, sizeof e1_sim.flash);
  }
  for (unsigned k = 0; k < 2u; ++k) {
    e1_ersatz_init(&e1_sim.ersatz[k], t_start);
    e1_sim.box[k] = true;
  }
  e1_sim.licht = true;
}

void e1_sim_physik(uint32_t dt_ms) {
  for (unsigned k = 0; k < 2u; ++k) {
    e1_ersatz_schritt(&e1_sim.ersatz[k], e1_sim.heizung[k], dt_ms / 1000.0);
  }
}

void e1_sim_touch(bool gedrueckt, int32_t x, int32_t y) {
  e1_sim.touch_gedrueckt = gedrueckt;
  e1_sim.touch_x = (uint16_t)(3800 - y * 10);
  e1_sim.touch_y = (uint16_t)(300 + x * 7);
}

void e1_sim_konsole_eingeben(const char *text) {
  /* bereits gelesenen Teil verwerfen */
  const unsigned rest = (unsigned)strlen(e1_sim.konsole_ein + e1_sim.konsole_ein_pos);
  memmove(e1_sim.konsole_ein, e1_sim.konsole_ein + e1_sim.konsole_ein_pos, rest + 1u);
  e1_sim.konsole_ein_pos = 0;
  strncat(e1_sim.konsole_ein, text, sizeof e1_sim.konsole_ein - rest - 1u);
}

void e1_sim_konsole_leeren(void) {
  e1_sim.konsole_aus[0] = 0;
  e1_sim.konsole_aus_len = 0;
  e1_sim.konsole_aus_voll = false;
}

/* ---- e1_hal.h ---------------------------------------------------------------- */

uint32_t e1_hal_millis(void) { return e1_sim.jetzt_ms; }

bool e1_hal_sensor_ausloesen(unsigned k) {
  if (k >= 2u || e1_sim.sensor_defekt[k]) return false;
  e1_sim.sensor_ausgeloest_ms[k] = e1_sim.jetzt_ms;
  return true;
}

bool e1_hal_sensor_abholen(unsigned k, uint8_t roh[4]) {
  if (k >= 2u || e1_sim.sensor_defekt[k]) return false;
  if (e1_sim.jetzt_ms - e1_sim.sensor_ausgeloest_ms[k] < E1_SIM_SENSOR_WANDLUNG_MS) return false;
  if (e1_sim.sensor_fest[k]) {
    memcpy(roh, e1_sim.sensor_fest_roh[k], 4);
    return true;
  }
  /* Umkehrung der Sensorformel (HDC1080), 14 Bit */
  double t = (e1_sim.ersatz[k].t + 40.0) / 165.0 * 65536.0;
  double rf = e1_ersatz_feuchte_p100(&e1_sim.ersatz[k]) / 10000.0 * 65536.0;
  if (t < 0) t = 0;
  if (t > 65532) t = 65532;
  if (rf > 65532) rf = 65532;
  /* Ein echter Sensor rauscht; beim Heizen ein LSB (14 Bit) Rauschen, damit
   * die Erkennung festhängender Sensoren nicht anspricht. Im Leerlauf
   * rauschfrei, damit Tests feste Werte prüfen können. */
  if (e1_sim.heizung[k] > 0u && (++e1_sim.sensor_lesungen[k] & 1u)) t += 4.0;
  if (t > 65532) t = 65532;
  const uint16_t rt = (uint16_t)((uint32_t)(t + 2.0) & ~3u);
  const uint16_t rr = (uint16_t)((uint32_t)(rf + 2.0) & ~3u);
  roh[0] = (uint8_t)(rt >> 8);
  roh[1] = (uint8_t)rt;
  roh[2] = (uint8_t)(rr >> 8);
  roh[3] = (uint8_t)rr;
  return true;
}

bool e1_hal_box(unsigned k) { return k < 2u && e1_sim.box[k]; }
void e1_hal_heizung(unsigned k, uint16_t promille) { if (k < 2u) e1_sim.heizung[k] = promille; }
void e1_hal_luefter(unsigned k, uint8_t prozent) { if (k < 2u) e1_sim.luefter[k] = prozent; }
void e1_hal_watchdog(void) { ++e1_sim.watchdog; }

static bool bereich(uint32_t adr, uint32_t n) {
  return adr >= E1_SIM_FLASH_BASIS && adr + n <= E1_SIM_FLASH_BASIS + E1_SIM_FLASH_GROESSE;
}

bool e1_hal_flash_lesen(uint32_t adr, uint8_t *ziel, uint32_t n) {
  if (!bereich(adr, n)) return false;
  memcpy(ziel, &e1_sim.flash[adr - E1_SIM_FLASH_BASIS], n);
  return true;
}

bool e1_hal_flash_schreiben(uint32_t adr, const uint8_t *quelle, uint32_t n) {
  if (!bereich(adr, n) || e1_sim.flash_defekt) return false;
  for (uint32_t i = 0; i < n; ++i) e1_sim.flash[adr - E1_SIM_FLASH_BASIS + i] &= quelle[i];
  return true;
}

bool e1_hal_flash_loeschen(uint32_t sektor_adr) {
  if (!bereich(sektor_adr, 4096) || sektor_adr % 4096u || e1_sim.flash_defekt) return false;
  memset(&e1_sim.flash[sektor_adr - E1_SIM_FLASH_BASIS], 0xFF, 4096);
  return true;
}

bool e1_hal_sprachflash_lesen(uint32_t adr, uint8_t *ziel, uint32_t n) {
  return adr >= 0x3F2000u && adr <= 0x3FE000u && n <= 0x3FE000u - adr &&
         e1_hal_flash_lesen(adr, ziel, n);
}
bool e1_hal_sprachflash_schreiben(uint32_t adr, const uint8_t *quelle, uint32_t n) {
  return adr >= 0x3F2000u && adr <= 0x3FE000u && n <= 0x3FE000u - adr &&
         e1_hal_flash_schreiben(adr, quelle, n);
}
bool e1_hal_sprachflash_loeschen(uint32_t adr) {
  return adr >= 0x3F2000u && adr <= 0x3FE000u && 4096u <= 0x3FE000u - adr &&
         e1_hal_flash_loeschen(adr);
}

void e1_hal_touch_kalibrierung(const e1_touch_kal_t *k) {
  e1_sim.kal = *k;
  e1_sim.kal_gesetzt = true;
}

bool e1_hal_touch_roh(uint16_t *x, uint16_t *y) {
  if (!e1_sim.touch_gedrueckt) return false;
  *x = e1_sim.touch_x;
  *y = e1_sim.touch_y;
  return true;
}

bool e1_hal_touch_kalibrierung_noetig(void) { return e1_sim.kalibrierung_noetig; }

void e1_hal_sonderausgang(unsigned nr, bool an) {
  if (nr < 2u) e1_sim.sonder[nr] = an;
}

void e1_hal_diagnose(char *puffer, unsigned groesse) {
  snprintf(puffer, groesse, "Simulator (Ersatzkammern), PB10 %s, PB13 %s\n",
           e1_sim.sonder[0] ? "an" : "aus", e1_sim.sonder[1] ? "an" : "aus");
}

void e1_hal_hintergrundlicht(bool an) { e1_sim.licht = an; }

bool e1_hal_eigener_bootloader(void) { return e1_sim.eigener_bootloader; }

e1_kb_ergebnis_t e1_hal_bild_pruefen(e1_kennblock_t *kb) {
  memset(kb, 0, sizeof *kb);
  kb->laenge = 0x1234u;
  kb->crc = 0x89ABCDEFu;
  return e1_sim.bild_beschaedigt ? E1_KB_CRC : E1_KB_OK;
}

int e1_hal_konsole_lesen(void) {
  const char c = e1_sim.konsole_ein[e1_sim.konsole_ein_pos];
  if (!c) return -1;
  ++e1_sim.konsole_ein_pos;
  if (c == E1_SIM_KONSOLE_FEHLER) return E1_HAL_KONSOLE_FEHLER;
  return (unsigned char)c;
}

void e1_hal_konsole_schreiben(const char *text) {
  if (e1_sim.konsole_stdout) {
    fputs(text, stdout);
    fflush(stdout);
  }
  const size_t n = strlen(text);
  if (e1_sim.konsole_aus_len + n >= sizeof e1_sim.konsole_aus) {
    e1_sim.konsole_aus_voll = true;
    return;
  }
  memcpy(e1_sim.konsole_aus + e1_sim.konsole_aus_len, text, n + 1u);
  e1_sim.konsole_aus_len += (unsigned)n;
}

void e1_hal_neustart(void) {
  e1_sim.heizung[0] = e1_sim.heizung[1] = 0;
  ++e1_sim.neustarts;
}
