#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Wertet ein Backup aus (nur lesend, offline, kein Gerät nötig):
#   Prüfsummen, analyze_dump.py, Bootloader-/Versionsprüfung, Ghidra-Import
#   des Bootloaders mit Pseudocode-Export.
# Aufruf: sh hardware/backup_tools/auswerten.sh [BACKUP-ORDNER]
# Ergebnis: <Backup>/auswertung.txt, bootloader.bin, bootloader_decompiled.c
set -eu
. "$(dirname -- "$0")/common.sh"

ordner=${1:-}
if [ -z "$ordner" ]; then
	ordner=$(ls -1d "$E1_BACKUP_ROOT"/*/ 2>/dev/null | sort -r | head -n 1)
	ordner=${ordner%/}
fi
[ -f "$ordner/flash.bin" ] || { echo "kein flash.bin in '$ordner'" >&2; exit 2; }
bericht="$ordner/auswertung.txt"
{
	printf 'Auswertung %s (%s)\n\n' "$ordner" "$(date -Iseconds)"
	printf '== Prüfsummen ==\n'
	(cd "$ordner" && sha256sum -c SHA256SUMS) || printf 'WARNUNG: Prüfsummen stimmen nicht!\n'
	printf '\n== analyze_dump.py ==\n'
	python3 -I "$E1_TOOLS_DIR/analyze_dump.py" "$ordner/flash.bin" --out-dir "$ordner"
	printf '\n== Bootloader und installierte Version ==\n'
	python3 -I "$E1_TOOLS_DIR/bootloader_pruefen.py" "$ordner/flash.bin"
} >"$bericht" 2>&1
cat "$bericht"

ghidra=/opt/ghidra/support/analyzeHeadless
if [ -x "$ghidra" ] && [ -f "$ordner/bootloader.bin" ]; then
	printf '\n== Ghidra-Import des Bootloaders (dauert etwas) ==\n'
	mkdir -p "$ordner/ghidra" /tmp/chitu-ghidra-home
	JAVA_TOOL_OPTIONS='-Duser.home=/tmp/chitu-ghidra-home' "$ghidra" \
		"$ordner/ghidra" Bootloader -import "$ordner/bootloader.bin" -overwrite \
		-processor ARM:LE:32:Cortex -loader BinaryLoader -loader-baseAddr 0x08000000 \
		-scriptPath "$E1_REPO_DIR/analysis" -preScript SeedVectors.java \
		-preScript SeedThumbPointers.java \
		-postScript ExportDecompiled.java "$ordner/bootloader_decompiled.c" \
		>"$ordner/ghidra.log" 2>&1 && printf 'Pseudocode: %s\n' "$ordner/bootloader_decompiled.c" \
		|| printf 'Ghidra fehlgeschlagen, siehe %s\n' "$ordner/ghidra.log"
	grep -c "update.GZH\|update_GZH" "$ordner/bootloader_decompiled.c" 2>/dev/null \
		| sed 's/^/Fundstellen update.GZH im Pseudocode: /' || true
fi
printf '\nBericht: %s\n' "$bericht"
