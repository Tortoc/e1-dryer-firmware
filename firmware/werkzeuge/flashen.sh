#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Spielt eine eigene Firmware per ST-Link auf den E1 – ÜBERSCHREIBT die
# Originalfirmware. Nur mit vollständigem, geprüftem Backup.
# Aufruf: sh firmware/werkzeuge/flashen.sh lebenszeichen|firmware|firmware-voll|bootloader
# firmware = kompakte Variante, firmware-voll = alle Sprachen samt CJK
# Rückweg: sh firmware/werkzeuge/wiederherstellen.sh
set -eu
. "$(dirname -- "$0")/flash_gemeinsam.sh"

case "${1:-}" in
	lebenszeichen) elf="$e1_repo/firmware/build/arm-boot/e1_lebenszeichen.elf" ;;
	firmware) elf="$e1_repo/firmware/build/arm-boot/e1_firmware.elf" ;;
	firmware-voll) elf="$e1_repo/firmware/build/arm-voll/e1_firmware.elf" ;;
	bootloader) elf="$e1_repo/firmware/build/arm-boot/e1_bootloader.elf" ;;
	*) e1_fehler "Aufruf: flashen.sh lebenszeichen|firmware|firmware-voll|bootloader" ;;
esac
[ -f "$elf" ] || e1_fehler "$elf fehlt – erst sh firmware/test.sh"
e1_backup_pruefen
start=$(arm-none-eabi-readelf -l "$elf" | awk '/LOAD/ {print $3; exit}')
printf 'Image: %s (Ladeadresse %s)\n' "$elf" "$start"
if [ "$start" = "0x08000000" ]; then
	printf 'Hinweis: ersetzt den Chitu-Bootloader. Danach startet nur noch Firmware\n'
	printf 'mit Kennblock (eigene, ab 0.12.0); Originalfirmware und update.GZH gehen\n'
	printf 'erst nach wiederherstellen.sh wieder.\n'
fi
e1_bestaetigen "Originalfirmware wird überschrieben" "FLASHEN"
e1_anhalten
e1_openocd_schreiben "program $elf verify reset exit"
printf 'Fertig. Log lesen: sh firmware/werkzeuge/lies_log.sh %s\n' "$elf"
