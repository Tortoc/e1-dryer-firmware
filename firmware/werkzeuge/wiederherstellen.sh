#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Schreibt das Backup (flash.bin, kompletter interner Flash inkl. Bootloader)
# per ST-Link zurück und stellt so die Originalfirmware wieder her.
# Der externe SPI-Flash (Chitu-Ressourcen) wird von der eigenen Firmware nur
# im Bereich 0x3FE000–0x3FFFFF beschrieben und muss nicht zurückgespielt werden.
# Aufruf: sh firmware/werkzeuge/wiederherstellen.sh
set -eu
. "$(dirname -- "$0")/flash_gemeinsam.sh"

e1_backup_pruefen
e1_bestaetigen "Interner Flash wird mit dem Backup überschrieben" "WIEDERHERSTELLEN"
e1_anhalten
e1_openocd_schreiben "program $e1_backup/flash.bin 0x08000000 verify reset exit"
printf 'Originalfirmware zurückgespielt.\n'
