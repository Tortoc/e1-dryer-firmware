/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef E1_EINHEITEN_H
#define E1_EINHEITEN_H

/*
 * Gemeinsame Einheiten des Kerns. Alles ganzzahlig, damit Host und Gerät
 * bitgleich rechnen:
 *  - Temperatur:  Hundertstel Grad Celsius (int32_t, Suffix _c100),
 *                 4500 = 45,00 °C
 *  - Feuchte:     Hundertstel Prozent rF (int32_t, Suffix _p100)
 *  - Zeit:        Millisekunden (uint32_t, Suffix _ms), freilaufender Zähler.
 *                 Differenzen werden vorzeichenlos gebildet (jetzt - vorher)
 *                 und überstehen so den Überlauf nach ca. 49 Tagen.
 *  - Heizleistung: Promille (uint16_t, 0 .. E1_LEISTUNG_MAX)
 */
#define E1_LEISTUNG_MAX 1000

#endif
