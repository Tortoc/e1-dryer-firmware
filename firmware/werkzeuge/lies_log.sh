#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Liest den RAM-Logpuffer der eigenen Firmware per ST-Link aus, ohne Reset
# (nur lesend; nutzt die Nur-Lese-Konfiguration ohne Flash-Bank aus
# hardware/backup_tools). Hält den Kern dafür kurz an (einige ms): Am Gerät
# liefert der ST-Link-Klon bei laufendem Kern für SRAM/Flash/Peripherie nur
# Nullen (2026-11-17, trotz DBGMCU_CR=7). Funktioniert nur, solange die Firmware PA13/PA14
# als SWD lässt.
# Aufruf: sh firmware/werkzeuge/lies_log.sh [ELF-Datei]
set -eu
dir=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
repo=$(CDPATH= cd -- "$dir/.." && pwd)
elf=${1:-"$dir/build/arm-boot/e1_firmware.elf"}

[ -f "$elf" ] || { echo "ELF fehlt: $elf (erst sh firmware/test.sh)" >&2; exit 2; }
adr=$(arm-none-eabi-nm "$elf" | awk '$3 == "e1_debug_puffer" { print $1 }')
[ -n "$adr" ] || { echo "Symbol e1_debug_puffer nicht in $elf" >&2; exit 2; }
groesse=$((8 + 2048))

tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
if ! openocd -s "$repo/hardware/backup_tools" \
	-f interface/stlink.cfg -c "transport select hla_swd" \
	-c "set E1_SPEED 480" -f e1_readonly.cfg \
	-c "reset_config none" -c init \
	-c halt -c "dump_image $tmp/log.bin 0x$adr $groesse" -c resume -c shutdown \
	>"$tmp/openocd.log" 2>&1; then
	echo "OpenOCD fehlgeschlagen (Box-Schalter aktiv? SWD nur mit E1_SWD_FENSTER_MS > 0 im Fenster nach dem Start oder per BOOT0-Brücke):" >&2
	grep -E '^(Error|Warn)' "$tmp/openocd.log" >&2 || tail -n 20 "$tmp/openocd.log" >&2
	exit 3
fi
python3 -I "$dir/werkzeuge/log_dekodieren.py" "$tmp/log.bin"
