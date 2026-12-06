#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Startprobe der Gerätefirmware in QEMU (Maschine netduinoplus2, STM32F405):
# Startcode, Vektortabelle, Taktumschaltung ohne Quarz, Init ohne Display/
# Touch/Sensoren, Hauptschleife und serielle Konsole. Zwei Varianten:
#   direkt     e1_firmware ab 0x08000000 (wie per ST-Link geflasht)
#   bootloader Ersatz-Bootloader springt mit CPSID i nach 0x08008000
#   bootloader_voll  dasselbe mit der vollen Variante (CJK, build/arm-voll)
#   eigener_bootloader  e1_bootloader prüft den Kennblock und startet
#                       e1_firmware ab 0x08008000
# Dazu zwei Fehlerfälle des eigenen Bootloaders (bleibt stehen, meldet den
# Grund): ohne Anwendung und mit beschädigter Anwendung (1 Byte geändert).
# QEMU bildet RCC/GPIO/DWT nicht nach: die Firmware muss ohne sie starten
# (Zeitgrenzen in allen Warteschleifen). Kein Gerätezugriff.
set -eu
dir=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
command -v qemu-system-arm >/dev/null || {
  echo "qemu-system-arm fehlt (Arch: sudo pacman -S qemu-system-arm)" >&2
  exit 2
}
arbeit=$(mktemp -d "${TMPDIR:-/tmp}/e1-qemu-XXXXXX")
trap 'rm -r -- "$arbeit"' EXIT HUP INT TERM

arm-none-eabi-gcc -mcpu=cortex-m4 -mthumb -nostdlib -Wl,-e,start -Wl,--section-start=.vektoren=0x08000000 \
  -Wl,-Ttext=0x08000100 -o "$arbeit/stub.elf" "$dir/werkzeuge/qemu/boot_stub.S"

# $1 Name, $2.. QEMU-Ladeargumente; Konsole: nach 6 s "status", nach 9 s "diag"
probe() {
  name=$1
  shift
  { sleep 6; printf 'status\r'; sleep 3; printf 'diag\r'; sleep 3; } |
    timeout 15 qemu-system-arm -machine netduinoplus2 -display none -monitor none \
      -serial stdio "$@" >"$arbeit/$name.txt" 2>"$arbeit/$name.err" || true
  tr -d '\r' <"$arbeit/$name.txt" >"$arbeit/$name.log"
  echo "== $name"
  sed 's/^/   /' "$arbeit/$name.log"
  echo
  fehler=0
  for erwartet in "E1-Firmware" "Konsole bereit" "Box 1:" "Zyklen"; do
    grep -q "$erwartet" "$arbeit/$name.log" || {
      echo "FEHLT: $erwartet"
      fehler=1
    }
  done
  # Hauptschleife lebt: Zyklenzähler > 0
  grep -Eq "Zyklen [1-9]" "$arbeit/$name.log" || {
    echo "FEHLT: Zyklen > 0 (Regelzyklus läuft nicht)"
    fehler=1
  }
  [ "$fehler" = 0 ] && echo "$name: ok" || echo "$name: FEHLER"
  return "$fehler"
}

# Bootloader ohne startbare Anwendung: $1 Name, $2 erwartete Meldung, $3.. QEMU
probe_halt() {
  name=$1
  erwartet=$2
  shift 2
  timeout 5 qemu-system-arm -machine netduinoplus2 -display none -monitor none \
    -serial stdio "$@" </dev/null >"$arbeit/$name.txt" 2>"$arbeit/$name.err" || true
  tr -d '\r' <"$arbeit/$name.txt" >"$arbeit/$name.log"
  echo "== $name"
  sed 's/^/   /' "$arbeit/$name.log"
  echo
  if grep -q "$erwartet" "$arbeit/$name.log" && ! grep -q "E1-Firmware" "$arbeit/$name.log"; then
    echo "$name: ok"
    return 0
  fi
  echo "$name: FEHLER (erwartet: $erwartet, Anwendung darf nicht starten)"
  return 1
}

ergebnis=0
probe direkt -kernel "$dir/build/arm/e1_firmware.elf" || ergebnis=1
probe bootloader -kernel "$arbeit/stub.elf" \
  -device loader,file="$dir/build/arm-boot/e1_firmware.bin",addr=0x08008000 || ergebnis=1
# Volle Variante (CJK, > 256 KiB) hinter dem Ersatz-Bootloader. Hinter dem
# eigenen Bootloader nicht prüfbar: QEMU meldet keine Flashgröße, der
# Bootloader rechnet dann vorsichtig mit 256 KiB.
probe bootloader_voll -kernel "$arbeit/stub.elf" \
  -device loader,file="$dir/build/arm-voll/e1_firmware.bin",addr=0x08008000 || ergebnis=1
boot="$dir/build/arm-boot/e1_bootloader.elf"
app="$dir/build/arm-boot/e1_firmware.bin"
probe eigener_bootloader -kernel "$boot" -device loader,file="$app",addr=0x08008000 || ergebnis=1
probe_halt bootloader_ohne_anwendung "Keine gueltige Anwendung" -kernel "$boot" || ergebnis=1
cp "$app" "$arbeit/kaputt.bin"
printf '\125' | dd of="$arbeit/kaputt.bin" bs=1 seek=4096 conv=notrunc 2>/dev/null
probe_halt bootloader_kaputte_anwendung "Anwendung: CRC falsch" -kernel "$boot" \
  -device loader,file="$arbeit/kaputt.bin",addr=0x08008000 || ergebnis=1
# Installationsprogramm hinter dem Ersatz-Bootloader: startet, prüft den
# eingebetteten Bootloader und versucht zu schreiben. QEMU schreibt den
# Flash nicht, daher endet es (richtig) mit „FEHLER BEIM SCHREIBEN“.
probe_halt installationsprogramm "BOOT0 NOETIG" -kernel "$arbeit/stub.elf" \
  -device loader,file="$dir/build/arm-boot/e1_bootinstaller.bin",addr=0x08008000 || ergebnis=1
exit "$ergebnis"
