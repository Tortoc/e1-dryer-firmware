# SPDX-License-Identifier: GPL-3.0-or-later
# Gemeinsame Funktionen für identify.sh und dump_flash.sh (wird per "." geladen).
# Enthält ausschließlich Lesezugriffe; siehe README.md, Abschnitt Sicherheit.

E1_TOOLS_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
E1_REPO_DIR=$(CDPATH= cd -- "$E1_TOOLS_DIR/../.." && pwd)
E1_BACKUP_ROOT=${E1_BACKUP_ROOT:-"$E1_REPO_DIR/hardware/backup"}
# SWD-Takte in kHz, der Reihe nach probiert (überschreibbar, z. B. E1_SPEEDS="100 50").
E1_SPEEDS=${E1_SPEEDS:-"480 100"}

e1_die() {
	printf 'FEHLER: %s\n' "$*" >&2
	exit 1
}

e1_need() {
	command -v "$1" >/dev/null 2>&1 || e1_die "'$1' nicht gefunden – zuerst check_setup.sh ausführen."
}

e1_openocd_version() {
	openocd --version 2>&1 | head -n 1
}

# e1_openocd TAKT LOG TIMEOUT_S BEFEHL...
# Eine OpenOCD-Sitzung mit Nur-Lese-Konfiguration (connect under reset).
# Führt nach "init" die Befehle aus und beendet sich. Ausgabe -> LOG (angehängt).
e1_openocd() {
	_speed=$1
	_log=$2
	_tmo=$3
	shift 3
	_n=$#
	for _cmd do
		set -- "$@" -c "$_cmd"
	done
	shift "$_n"
	_timeout=
	if command -v timeout >/dev/null 2>&1; then
		_timeout="timeout $_tmo"
	fi
	# shellcheck disable=SC2086 # $_timeout ist absichtlich leer oder zwei Wörter
	$_timeout openocd -s "$E1_TOOLS_DIR" \
		-f interface/stlink.cfg \
		-c "transport select hla_swd" \
		-c "set E1_SPEED $_speed" \
		-c "set E1_RESET_MANUELL ${E1_RESET_MANUELL:-0}" \
		-f e1_readonly.cfg \
		-f e1_procs.tcl \
		-c init \
		"$@" \
		-c shutdown >>"$_log" 2>&1 </dev/null
}

# e1_identify_run LOG
# Probiert die Takte aus E1_SPEEDS. Setzt E1_ID_SPEED (erfolgreicher Takt oder
# leer) und E1_ID_ATTEMPT_LOG (Log des erfolgreichen Versuchs). Alle Versuche
# landen zusätzlich in LOG.
e1_identify_run() {
	_main_log=$1
	E1_ID_SPEED=
	E1_ID_ATTEMPT_LOG=
	for _s in $E1_SPEEDS; do
		_alog="$_main_log.$_s"
		: >"$_alog"
		printf 'Verbindungsversuch mit %s kHz (connect under reset) ...\n' "$_s"
		e1_openocd "$_s" "$_alog" 60 e1_identify || true
		{
			printf '===== Versuch %s kHz =====\n' "$_s"
			cat "$_alog"
		} >>"$_main_log"
		if grep -Eq '^E1 (IDCODE|CPUID)=0x' "$_alog"; then
			E1_ID_SPEED=$_s
			E1_ID_ATTEMPT_LOG=$_alog
			return 0
		fi
		printf '  keine Verbindung bei %s kHz.\n' "$_s"
	done
	return 1
}
