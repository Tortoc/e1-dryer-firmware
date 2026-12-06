#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Sichert per ST-Link (nur lesend) den internen Flash, den OTP-/Systembereich
# (0x1FFF7800, 528 Bytes) und die Option Bytes (0x1FFFC000, 16 Bytes).
# Läuft NUR bei erkanntem STM32F4(-kompatiblen) Chip mit RDP Level 0.
# Jeder Bereich wird in zwei getrennten OpenOCD-Sitzungen gelesen und per
# SHA-256 verglichen. Ablage: hardware/backup/<Zeitstempel>/ (gitignored).
# Aufruf: sh hardware/backup_tools/dump_flash.sh
set -eu
. "$(dirname -- "$0")/common.sh"

e1_need openocd
e1_need python3
e1_need sha256sum

ts=$(date +%Y%m%d-%H%M%S)
out="$E1_BACKUP_ROOT/$ts"
[ ! -e "$out" ] || e1_die "Zielordner existiert bereits: $out"
mkdir -p "$out"
log="$out/openocd.log"
{
	printf 'dump_flash.sh %s\n' "$(date -Iseconds)"
	printf 'openocd: %s\n' "$(e1_openocd_version)"
} >"$log"

case "$out" in
"$E1_REPO_DIR"/*) in_repo=1 ;;
*) in_repo=0 ;;
esac
if [ "$in_repo" -eq 1 ] && command -v git >/dev/null 2>&1 && git -C "$E1_REPO_DIR" rev-parse >/dev/null 2>&1; then
	if ! git -C "$E1_REPO_DIR" check-ignore -q "$out/flash.bin"; then
		e1_die "$out ist nicht per .gitignore ausgeschlossen – Abbruch (Abzüge sind proprietär)."
	fi
fi

# --- Schritt 1: Kennung und Ausleseschutz prüfen ------------------------------
printf '== Schritt 1/4: Chip erkennen und RDP-Level prüfen ==\n'
if ! e1_identify_run "$log"; then
	python3 -I "$E1_TOOLS_DIR/e1_idinfo.py" "$log" || true
	e1_die "Keine Verbindung. Kein Abzug. Log: $log"
fi
id_log=$E1_ID_ATTEMPT_LOG
set +e
python3 -I "$E1_TOOLS_DIR/e1_idinfo.py" "$id_log" | tee "$out/identify.txt"
code=$(python3 -I "$E1_TOOLS_DIR/e1_idinfo.py" "$id_log" >/dev/null 2>&1; echo $?)
set -e
if [ "$code" -ne 0 ]; then
	e1_die "Kein Abzug: Chip nicht als STM32F4 mit RDP Level 0 erkannt (Code $code). Details: $out/identify.txt"
fi
get() {
	python3 -I "$E1_TOOLS_DIR/e1_idinfo.py" "$id_log" --get "$1"
}
flash_bytes=$(get flash_bytes)
speed=$E1_ID_SPEED
printf '\nInterner Flash: %s Bytes, Takt %s kHz.\n' "$flash_bytes" "$speed"

# --- Schritt 2: zwei getrennte Lesedurchgänge ---------------------------------
dump_pass() {
	_pass=$1
	_speeds=$speed
	for _s in $E1_SPEEDS; do
		case " $_speeds " in *" $_s "*) ;; *) _speeds="$_speeds $_s" ;; esac
	done
	for _s in $_speeds; do
		_plog="$out/openocd_pass${_pass}_${_s}.log"
		: >"$_plog"
		printf 'Durchgang %s mit %s kHz ... (dauert bei 1 MiB etwa 1–5 Minuten)\n' "$_pass" "$_s"
		e1_openocd "$_s" "$_plog" 1800 "e1_dump {$out} $_pass $flash_bytes" || true
		cat "$_plog" >>"$log"
		if grep -q '^E1 DUMP=OK' "$_plog" && grep -q '^E1 ZUSTAND_NACH_ABZUG=halted' "$_plog"; then
			return 0
		fi
		printf '  Durchgang %s bei %s kHz fehlgeschlagen.\n' "$_pass" "$_s"
		rm -f "$out/flash_pass$_pass.bin" "$out/otp_pass$_pass.bin" "$out/optionbytes_pass$_pass.bin"
	done
	return 1
}
printf '\n== Schritt 2/4: Lesedurchgang 1 ==\n'
dump_pass 1 || e1_die "Lesedurchgang 1 fehlgeschlagen. Log: $log"
printf '\n== Schritt 3/4: Lesedurchgang 2 (unabhängige Sitzung) ==\n'
dump_pass 2 || e1_die "Lesedurchgang 2 fehlgeschlagen. Log: $log"

# --- Schritt 4: vergleichen, ablegen, auswerten -------------------------------
printf '\n== Schritt 4/4: Vergleich und Ablage ==\n'
size_of() {
	wc -c <"$1" | tr -d ' '
}
sha_of() {
	sha256sum "$1" | cut -d ' ' -f 1
}
ok=1
for region in flash:"$flash_bytes" otp:528 optionbytes:16; do
	name=${region%%:*}
	want=${region#*:}
	a="$out/${name}_pass1.bin"
	b="$out/${name}_pass2.bin"
	sa=$(size_of "$a")
	sb=$(size_of "$b")
	ha=$(sha_of "$a")
	hb=$(sha_of "$b")
	if [ "$sa" != "$want" ] || [ "$sb" != "$want" ]; then
		printf '  %-12s GRÖSSE FALSCH (%s/%s statt %s Bytes)\n' "$name" "$sa" "$sb" "$want"
		ok=0
	elif [ "$ha" != "$hb" ]; then
		printf '  %-12s UNTERSCHIEDLICH zwischen Durchgang 1 und 2!\n' "$name"
		ok=0
	else
		printf '  %-12s %8s Bytes  SHA-256 %s  (2x identisch)\n' "$name" "$sa" "$ha"
		cp "$a" "$out/$name.bin"
	fi
done
if [ "$ok" -ne 1 ]; then
	e1_die "Abzüge nicht konsistent – NICHT verwenden. Mit niedrigerem Takt wiederholen (E1_SPEEDS=\"100 50\"). Ordner: $out"
fi

get_or() {
	get "$1" 2>/dev/null || printf 'unbekannt'
}
{
	printf 'datum=%s\n' "$(date -Iseconds)"
	printf 'openocd_version=%s\n' "$(e1_openocd_version)"
	printf 'takt_khz=%s\n' "$speed"
	printf 'idcode=%s\n' "$(get_or IDCODE)"
	printf 'dev_id=%s\n' "$(get_or dev_id)"
	printf 'cpuid=%s\n' "$(get_or CPUID)"
	printf 'uid=%s\n' "$(get_or uid)"
	printf 'flash_optcr=%s\n' "$(get_or optcr)"
	printf 'rdp_level=%s\n' "$(get_or rdp_level)"
	printf 'flash_kib=%s\n' "$(get_or flash_kb)"
	for name in flash otp optionbytes; do
		printf '%s_bytes=%s\n' "$name" "$(size_of "$out/$name.bin")"
		printf '%s_sha256=%s\n' "$name" "$(sha_of "$out/$name.bin")"
	done
	printf 'flash_adresse=0x08000000\notp_adresse=0x1FFF7800\noptionbytes_adresse=0x1FFFC000\n'
	printf 'durchgaenge=2 (identisch)\n'
} >"$out/metadaten.txt"
(cd "$out" && sha256sum flash.bin otp.bin optionbytes.bin >SHA256SUMS)

python3 -I "$E1_TOOLS_DIR/analyze_dump.py" "$out/flash.bin" --out-dir "$out" >"$out/analyse.txt" 2>&1 || true

printf '\nFERTIG. Backup in: %s\n' "$out"
printf '  flash.bin, otp.bin, optionbytes.bin, metadaten.txt, SHA256SUMS, analyse.txt\n'
printf 'Bitte den Ordner zusätzlich an einen zweiten Ort kopieren (z. B. USB-Stick).\n\n'
sed -n '1,40p' "$out/analyse.txt"
