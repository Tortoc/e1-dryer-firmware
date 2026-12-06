#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Liest per ST-Link (nur lesend) die Kennung des Chips im Chitu E1:
# DBGMCU_IDCODE, CPUID, Flashgröße, UID, FLASH_OPTCR (-> RDP-Level).
# Aufruf: sh hardware/backup_tools/identify.sh
# Exitcode wie e1_idinfo.py (0 = STM32F4 + RDP Level 0, sonst kein Abzug).
set -eu
. "$(dirname -- "$0")/common.sh"

e1_need openocd
e1_need python3

ts=$(date +%Y%m%d-%H%M%S)
mkdir -p "$E1_BACKUP_ROOT/logs"
log="$E1_BACKUP_ROOT/logs/identify_$ts.log"
{
	printf 'identify.sh %s\n' "$(date -Iseconds)"
	printf 'openocd: %s\n' "$(e1_openocd_version)"
	printf 'Takte: %s\n' "$E1_SPEEDS"
} >"$log"

if ! e1_identify_run "$log"; then
	printf '\n'
	python3 -I "$E1_TOOLS_DIR/e1_idinfo.py" "$log" || true
	printf '\nOpenOCD-Meldungen (Auszug):\n'
	grep -E '^(Error|Warn)' "$log" | sort | uniq | head -n 12 || true
	printf '\nKomplettes Log: %s\n' "$log"
	printf 'Hinweise zur Fehlersuche: hardware/backup_tools/README.md, Abschnitt "Fehlersuche".\n'
	exit 6
fi

printf 'Verbunden mit %s kHz.\n\n' "$E1_ID_SPEED"
printf 'E1 SPEED_OK=%s\n' "$E1_ID_SPEED" >>"$E1_ID_ATTEMPT_LOG"
set +e
python3 -I "$E1_TOOLS_DIR/e1_idinfo.py" "$E1_ID_ATTEMPT_LOG"
code=$?
set -e
python3 -I "$E1_TOOLS_DIR/e1_idinfo.py" "$E1_ID_ATTEMPT_LOG" >>"$log" 2>&1 || true
printf '\nLog: %s\n' "$log"
exit "$code"
