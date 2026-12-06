/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef E1_I2C_SOFT_H
#define E1_I2C_SOFT_H

#include <stdbool.h>
#include <stdint.h>

/*
 * I²C per Software (wie Original: je Kammer ein eigener Bus, SDA Open-Drain).
 * sda(ctx, true) gibt die Leitung frei (Pull-up), false zieht sie auf 0.
 * warten() wartet eine halbe Taktperiode (≈ 5 µs für 100 kHz).
 */
typedef struct {
  void (*scl)(void *ctx, bool hoch);
  void (*sda)(void *ctx, bool hoch);
  bool (*sda_lesen)(void *ctx);
  void (*warten)(void *ctx);
  void *ctx;
} e1_i2c_t;

void e1_i2c_start(const e1_i2c_t *b);
void e1_i2c_stop(const e1_i2c_t *b);
bool e1_i2c_schreiben(const e1_i2c_t *b, uint8_t wert); /* true = ACK */
uint8_t e1_i2c_lesen(const e1_i2c_t *b, bool ack);
/* Hängenden Bus freitakten (9 Takte + STOP). */
void e1_i2c_freigeben(const e1_i2c_t *b);

/*
 * HDC1080-kompatibler Sensor (Adressbytes 0x80/0x81 wie im Original):
 * Konfiguration „Temperatur und Feuchte in einem Durchgang, 14 Bit“,
 * Messung mit Zeiger 0x00 auslösen, nach ≥ 15 ms vier Bytes abholen
 * (Temperatur High/Low, Feuchte High/Low).
 */
#define E1_HDC_MESSZEIT_MS 20u
bool e1_hdc_konfigurieren(const e1_i2c_t *b);
bool e1_hdc_ausloesen(const e1_i2c_t *b);
bool e1_hdc_abholen(const e1_i2c_t *b, uint8_t roh[4]);

#endif
