# SPDX-License-Identifier: GPL-3.0-or-later
# Gemeinsame Prüfungen für flashen.sh und wiederherstellen.sh (wird eingebunden).

e1_repo=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
e1_backup_root=${E1_BACKUP_ROOT:-"$e1_repo/hardware/backup"}

e1_fehler() { printf 'FEHLER: %s\n' "$*" >&2; exit 1; }

# Neuestes vollständiges, per SHA-256 geprüftes Backup finden -> $e1_backup
e1_backup_pruefen() {
	e1_backup=""
	for d in $(ls -1d "$e1_backup_root"/*/ 2>/dev/null | sort -r); do
		[ -f "$d/flash.bin" ] && [ -f "$d/SHA256SUMS" ] && { e1_backup=${d%/}; break; }
	done
	[ -n "$e1_backup" ] || e1_fehler "kein Backup unter $e1_backup_root – erst hardware/backup_tools/dump_flash.sh"
	(cd "$e1_backup" && sha256sum -c --quiet SHA256SUMS) || e1_fehler "Prüfsummen in $e1_backup stimmen nicht"
	groesse=$(wc -c <"$e1_backup/flash.bin")
	[ "$groesse" -ge 262144 ] || e1_fehler "flash.bin zu klein ($groesse Byte)"
	printf 'Backup: %s (flash.bin %s Byte, Prüfsummen ok)\n' "$e1_backup" "$groesse"
}

e1_bestaetigen() {
	printf '\n*** %s ***\n' "$1"
	printf 'Netzstecker gezogen? Gerät nur über den ST-Link versorgt bzw. 12 V ohne Netz?\n'
	printf 'Zum Fortfahren genau "%s" eingeben: ' "$2"
	read -r antwort
	[ "$antwort" = "$2" ] || e1_fehler "abgebrochen"
}

# Reset von Hand (E1_RESET_MANUELL=1, ST-Link-Klon zieht NRST nicht): OpenOCD
# nutzt den Software-Reset (SYSRESETREQ + Vector Catch) statt der
# wirkungslosen NRST-Leitung; "reset halt" mit srst würde nur C_HALT
# freigeben. Vorher muss SWD erreichbar sein: BOOT0-Brücke, eigene Firmware
# mit SWD-Fenster (E1_SWD_FENSTER_MS > 0) nach dem Start, oder
# E1_ANHALTEN=taster (RST1, Originalfirmware).
#
# Kern per SWD anhalten: Software-Reset mit Vector Catch hält am Reset-Vektor
# des Bootloaders, bevor dieser SWD abschaltet. Der Kern bleibt danach
# angehalten, die Schreibsitzung verbindet ohne Zeitdruck.
e1_swd_halten() {
	openocd -s "$e1_repo/hardware/backup_tools" -f interface/stlink.cfg \
		-c "transport select hla_swd" -c "set E1_SPEED 480" -f e1_readonly.cfg \
		-c "reset_config none" -c init -c "reset halt" -c shutdown >/dev/null 2>&1
}

e1_anhalten() {
	[ "${E1_RESET_MANUELL:-0}" = 1 ] || return 0
	if [ "${E1_ANHALTEN:-}" = taster ]; then
		# Originalfirmware: SWD nur im Reset erreichbar.
		printf 'Reset von Hand: Kern anhalten (RST1 halten, nach ~5 s loslassen) ...\n'
		_ende=$(($(date +%s) + 20))
		until E1_RESET_MANUELL=1 E1_SPEEDS=480 sh "$e1_repo/hardware/backup_tools/identify.sh" >/dev/null 2>&1; do
			[ "$(date +%s)" -lt "$_ende" ] ||
				e1_fehler "Kern nicht angehalten – identify.sh mit E1_RESET_MANUELL=1 prüfen"
		done
		return 0
	fi
	if e1_swd_halten; then
		printf 'SWD erreichbar, Kern angehalten.\n'
		return 0
	fi
	# Eigene Firmware mit Box-Schaltern: SWD nur im Fenster nach dem Start
	# (E1_SWD_FENSTER_MS > 0); sonst hilft nur die BOOT0-Brücke.
	printf 'SWD gesperrt: Gerät jetzt aus- und wieder einschalten (warte bis 60 s) ...\n'
	_ende=$(($(date +%s) + 60))
	until e1_swd_halten; do
		[ "$(date +%s)" -lt "$_ende" ] ||
			e1_fehler "keine SWD-Verbindung – Notweg: BOOT0-Brücke oder E1_ANHALTEN=taster"
	done
	printf 'SWD erreichbar, Kern angehalten.\n'
}

# OpenOCD mit Flash-Treiber (schreibend!). Keine Telnet/GDB-Ports.
e1_openocd_schreiben() {
	command -v openocd >/dev/null || e1_fehler "openocd fehlt"
	if [ "${E1_RESET_MANUELL:-0}" = 1 ]; then
		e1_reset="reset_config none"
	else
		e1_reset="reset_config srst_only srst_nogate connect_assert_srst"
	fi
	openocd -f interface/stlink.cfg -c "transport select hla_swd" \
		-c "set CPUTAPID 0" -f target/stm32f4x.cfg \
		-c "adapter speed 480" \
		-c "$e1_reset" \
		-c "gdb_port disabled" -c "telnet_port disabled" -c "tcl_port disabled" \
		-c "$1"
}
