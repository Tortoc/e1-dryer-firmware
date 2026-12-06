#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Binärdatei als C-Feld: bin_als_c.py EINGABE.bin AUSGABE.c NAME

Erzeugt `const unsigned char NAME[]` (4-Byte-ausgerichtet) und
`const unsigned long NAME_groesse`. Für das Installationsprogramm, das den
Bootloader eingebettet mitbringt.
"""
import sys


def main(argv):
    if len(argv) != 4:
        print(__doc__, file=sys.stderr)
        return 2
    daten = open(argv[1], "rb").read()
    name = argv[3]
    zeilen = [", ".join(f"0x{b:02x}" for b in daten[i:i + 16]) for i in range(0, len(daten), 16)]
    text = ("/* SPDX-License-Identifier: GPL-3.0-or-later */\n"
            f"/* Erzeugt von werkzeuge/bin_als_c.py aus {argv[1].rsplit('/', 1)[-1]} */\n"
            f"__attribute__((aligned(4))) const unsigned char {name}[{len(daten)}] = {{\n  "
            + ",\n  ".join(zeilen) + "\n};\n"
            f"const unsigned long {name}_groesse = {len(daten)}u;\n")
    open(argv[2], "w").write(text)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
