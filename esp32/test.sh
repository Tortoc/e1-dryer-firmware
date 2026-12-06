#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Host-Test des Konsolenprotokolls, Prüfung der Weboberfläche (Texte,
# Presets) und (falls ESP-IDF vorhanden) Build des
# WLAN-Moduls für den ESP32-S3. Kein Gerätezugriff.
set -eu
dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
mkdir -p "$dir/build/host"
cc -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined -I"$dir/main" \
  "$dir/main/e1_protokoll.c" "$dir/test/test_protokoll.c" -o "$dir/build/host/test_protokoll"
"$dir/build/host/test_protokoll"
cc -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined -I"$dir/main" \
  "$dir/main/e1_an3155.c" "$dir/test/test_an3155.c" -o "$dir/build/host/test_an3155"
"$dir/build/host/test_an3155"
python3 -I "$dir/test/test_web.py"
idf=${IDF_PATH:-"$HOME/esp/esp-idf"}
if [ -f "$idf/export.sh" ]; then
  # export.sh verlangt bash/zsh-kompatibles sh; Ausgabe nur bei Fehlern
  ziel=""
  [ -f "$dir/build/esp/CMakeCache.txt" ] || ziel="idf.py -B '$dir/build/esp' set-target esp32s3 >/dev/null &&"
  bash -c ". '$idf/export.sh' >/dev/null 2>&1 && cd '$dir' && $ziel idf.py -B '$dir/build/esp' build" \
    >"$dir/build/idf.txt" 2>&1 || { tail -n 40 "$dir/build/idf.txt"; exit 1; }
  echo "ESP-Build ok ($(grep -oE "e1_wlan.bin binary size [^.]*" "$dir/build/idf.txt" | tail -n 1))"
else
  echo "ESP-IDF fehlt ($idf): ESP-Build übersprungen"
fi
