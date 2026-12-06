/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Kennblock dieses Abbilds (Länge und CRC setzt werkzeuge/kennblock.py). */
#include "e1/kennblock.h"

#ifndef E1_BILD_ART
#define E1_BILD_ART E1_BILD_ANWENDUNG
#endif

__attribute__((section(".e1_kennblock"), used)) const e1_kennblock_t e1_kennblock = {
    E1_KENNBLOCK_MAGIE, E1_KENNBLOCK_FORMAT, E1_BILD_ART, 0u, 0u, E1_BILD_START, E1_VERSION,
};

_Static_assert(sizeof(e1_kennblock_t) == E1_KENNBLOCK_GROESSE, "Kennblock-Layout");
