#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Prüft vor dem ersten Anschließen: Werkzeuge, OpenOCD-Konfiguration,
# ST-Link per USB, udev-Rechte, Ablageordner, Nur-Lese-Selbstprüfung.
# Greift NICHT auf den Chip zu. Aufruf: sh hardware/backup_tools/check_setup.sh
set -u
. "$(dirname -- "$0")/common.sh"

fails=0
warns=0
ok() { printf '  [OK]      %s\n' "$*"; }
warn() { printf '  [HINWEIS] %s\n' "$*"; warns=$((warns + 1)); }
fail() { printf '  [FEHLER]  %s\n' "$*"; fails=$((fails + 1)); }

printf '== Werkzeuge ==\n'
for tool in openocd python3 sha256sum; do
	if command -v "$tool" >/dev/null 2>&1; then
		ok "$tool gefunden ($(command -v "$tool"))"
	else
		fail "$tool fehlt (z. B. 'sudo pacman -S openocd python coreutils')"
	fi
done
for tool in lsusb git timeout st-info; do
	if command -v "$tool" >/dev/null 2>&1; then
		ok "$tool gefunden (optional)"
	else
		warn "$tool fehlt (optional; lsusb aus Paket usbutils für die USB-Prüfung)"
	fi
done
if command -v openocd >/dev/null 2>&1; then
	ok "$(e1_openocd_version)"
fi

printf '\n== OpenOCD-Konfiguration (ohne Adapter) ==\n'
if command -v openocd >/dev/null 2>&1; then
	cfg_log=$(mktemp)
	if openocd -s "$E1_TOOLS_DIR" -f interface/stlink.cfg -c "transport select hla_swd" \
		-c "set E1_SPEED 480" -f e1_readonly.cfg -f e1_procs.tcl \
		-c 'if {[llength [info procs e1_dump]] != 1} {error "e1_dump fehlt"}' \
		-c 'if {[llength [flash list]] != 0} {error "Flash-Bank definiert"}' \
		-c shutdown >"$cfg_log" 2>&1; then
		ok "e1_readonly.cfg und e1_procs.tcl werden fehlerfrei geladen, keine Flash-Bank definiert"
	else
		fail "OpenOCD-Konfiguration fehlerhaft:"
		sed 's/^/            /' "$cfg_log"
	fi
	rm -f "$cfg_log"
fi

printf '\n== ST-Link per USB ==\n'
found=
if command -v lsusb >/dev/null 2>&1; then
	found=$(lsusb -d 0483: 2>/dev/null | grep -Ei '3744|3748|374b|374d|374e|374f|3752|3753|3754' || true)
	if [ -n "$found" ]; then
		printf '%s\n' "$found" | while IFS= read -r line; do ok "erkannt: $line"; done
	else
		fail "kein ST-Link (USB-ID 0483:3748 o. ä.) gefunden."
		printf '            -> ST-Link direkt (ohne Hub) einstecken, anderes Kabel/Port, dann erneut prüfen.\n'
		printf '            -> "sudo dmesg | tail" zeigt, ob überhaupt ein USB-Gerät erkannt wurde.\n'
		other=$(lsusb 2>/dev/null | grep -Ei 'st-?link|stmicro' || true)
		[ -z "$other" ] || warn "ähnliches Gerät gefunden: $other"
	fi
else
	warn "lsusb fehlt – USB-Prüfung übersprungen"
fi

printf '\n== Zugriffsrechte (udev) ==\n'
if [ -n "$found" ]; then
	while IFS= read -r line; do
		bus=$(printf '%s' "$line" | sed -n 's/^Bus \([0-9]*\) Device \([0-9]*\).*/\1/p')
		dev=$(printf '%s' "$line" | sed -n 's/^Bus \([0-9]*\) Device \([0-9]*\).*/\2/p')
		node="/dev/bus/usb/$bus/$dev"
		if [ -r "$node" ] && [ -w "$node" ]; then
			ok "$node ist für $(id -un) les- und schreibbar"
		else
			fail "$node ($(ls -l "$node" 2>/dev/null | cut -d ' ' -f 1,3,4)) – kein Zugriff für $(id -un)."
			printf '            -> udev-Regel fehlt oder greift nicht. Pakete stlink/openocd bringen\n'
			printf '               Regeln mit (49-stlinkv2.rules, 60-openocd.rules). Danach:\n'
			printf '               sudo udevadm control --reload-rules && sudo udevadm trigger\n'
			printf '               und den ST-Link neu einstecken (bzw. neu anmelden).\n'
		fi
	done <<EOF
$found
EOF
else
	rules=$(grep -l '3748' /etc/udev/rules.d/*.rules /usr/lib/udev/rules.d/*.rules 2>/dev/null | tr '\n' ' ')
	if [ -n "$rules" ]; then
		ok "udev-Regeln für 0483:3748 vorhanden: $rules"
	else
		warn "keine udev-Regel für 0483:3748 gefunden (sonst ggf. nur mit sudo nutzbar)"
	fi
fi

printf '\n== Ablageordner ==\n'
if command -v git >/dev/null 2>&1 && git -C "$E1_REPO_DIR" rev-parse >/dev/null 2>&1; then
	if git -C "$E1_REPO_DIR" check-ignore -q "$E1_BACKUP_ROOT/x/flash.bin"; then
		ok "hardware/backup/ ist per .gitignore ausgeschlossen"
	else
		fail "hardware/backup/ ist NICHT gitignored – Abzüge könnten ins Repo geraten"
	fi
else
	warn "kein Git-Repo – .gitignore-Prüfung übersprungen"
fi
mkdir -p "$E1_BACKUP_ROOT" 2>/dev/null && [ -w "$E1_BACKUP_ROOT" ] && ok "$E1_BACKUP_ROOT beschreibbar" || fail "$E1_BACKUP_ROOT nicht beschreibbar"

printf '\n== Selbstprüfung: keine Schreib-/Lösch-/Entsperrbefehle, Tests ==\n'
if command -v python3 >/dev/null 2>&1; then
	if python3 -I "$E1_TOOLS_DIR/test_analyze_dump.py" >/dev/null 2>&1; then
		ok "test_analyze_dump.py bestanden (inkl. Prüfung auf verbotene Befehle)"
	else
		fail "test_analyze_dump.py fehlgeschlagen: python3 -I $E1_TOOLS_DIR/test_analyze_dump.py"
	fi
fi

printf '\n'
if [ "$fails" -eq 0 ]; then
	printf 'Ergebnis: bereit (%s Hinweis(e)). Nächster Schritt: sh hardware/backup_tools/identify.sh\n' "$warns"
	exit 0
fi
printf 'Ergebnis: %s Fehler, %s Hinweis(e) – bitte zuerst beheben.\n' "$fails" "$warns"
exit 1
