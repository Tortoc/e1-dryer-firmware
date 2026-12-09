#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Host-Tests (mit ASan/UBSan) und Cross-Build für den E1 (Cortex-M4F).
# Kein Gerätezugriff, kein Flash-Image.
set -eu
dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
cmake -S "$dir" -B "$dir/build/host" -DCMAKE_BUILD_TYPE=Debug -DE1_SPI_SPRACHEN=OFF -DE1_CJK=ON >/dev/null
cmake --build "$dir/build/host"
ctest --test-dir "$dir/build/host" --output-on-failure
python3 -I "$dir/tests/test_sprachen.py"
python3 -I "$dir/tests/test_sprachpaket.py"
python3 -I "$dir/tests/test_sprach_upload.py"
python3 -I "$dir/ressourcen/sprachpaket.py" "$dir/build/sprachpaket.bin"
# Kompakte Variante (ohne eingebaute Zusatzsprachen, ohne CJK): Installation,
# Neustart und Rückfall bei korruptem Paket im simulierten SPI-Flash prüfen.
cmake -S "$dir" -B "$dir/build/host-spi" -DCMAKE_BUILD_TYPE=Debug -DE1_SPI_SPRACHEN=ON \
  -DE1_CJK=OFF >/dev/null
cmake --build "$dir/build/host-spi" --target test_sprach_spi
ctest --test-dir "$dir/build/host-spi" -R '^sprach_spi$' --output-on-failure
cmake -S "$dir" -B "$dir/build/arm" -DCMAKE_BUILD_TYPE=MinSizeRel \
  -DCMAKE_TOOLCHAIN_FILE="$dir/cmake/arm-none-eabi.cmake" >/dev/null
cmake --build "$dir/build/arm"
python3 -I "$dir/werkzeuge/test_log_dekodieren.py"
python3 -I "$dir/werkzeuge/test_gzh_packen.py"
python3 -I "$dir/werkzeuge/test_kennblock.py"
python3 -I "$dir/werkzeuge/test_sbom.py"
# Lizenzköpfe/Originaldateien (nur Git-verfolgte Dateien; Befund bei Fehler)
if python3 -I "$dir/werkzeuge/veroeffentlichung_pruefen.py" >"$dir/build/veroeffentlichung.txt"; then
  echo "veroeffentlichung_pruefen: ok"
else
  cat "$dir/build/veroeffentlichung.txt"
  exit 1
fi
# Gerätevariante hinter dem Original-Bootloader (0x08008000), kompakt: für
# flashen.sh und als update.GZH. Bootloader des Geräts = Community-Referenz.
cmake -S "$dir" -B "$dir/build/arm-boot" -DCMAKE_BUILD_TYPE=MinSizeRel \
  -DCMAKE_TOOLCHAIN_FILE="$dir/cmake/arm-none-eabi.cmake" -DE1_FLASH_START=0x08008000 \
  -DE1_BOX_SCHALTER=ON >/dev/null
cmake --build "$dir/build/arm-boot" --target e1_firmware e1_lebenszeichen e1_bootloader \
  e1_bootinstaller
python3 -I "$dir/werkzeuge/gzh_packen.py" "$dir/build/arm-boot/e1_firmware.bin" \
  "$dir/build/arm-boot/update.GZH"
# Volle Variante (alle Sprachen samt CJK intern, bis 480 KiB): nicht als
# update.GZH, sondern per eigenem Bootloader (E1_FW.BIN), ST-Link oder ESP.
cmake -S "$dir" -B "$dir/build/arm-voll" -DCMAKE_BUILD_TYPE=MinSizeRel \
  -DCMAKE_TOOLCHAIN_FILE="$dir/cmake/arm-none-eabi.cmake" -DE1_FLASH_START=0x08008000 \
  -DE1_BOX_SCHALTER=ON -DE1_SPI_SPRACHEN=OFF -DE1_CJK=ON >/dev/null
cmake --build "$dir/build/arm-voll" --target e1_firmware
# Update-Datei für den eigenen Bootloader (USB-Stick, Hauptverzeichnis): voll
cp "$dir/build/arm-voll/e1_firmware.bin" "$dir/build/arm-boot/E1_FW.BIN"
# Umstieg auf den eigenen Bootloader per Stick: dieses update.GZH
# (Installationsprogramm) zusammen mit E1_FW.BIN ins Hauptverzeichnis
mkdir -p "$dir/build/arm-boot/umstieg"
python3 -I "$dir/werkzeuge/gzh_packen.py" "$dir/build/arm-boot/e1_bootinstaller.bin" \
  "$dir/build/arm-boot/umstieg/update.GZH"
cp "$dir/build/arm-voll/e1_firmware.bin" "$dir/build/arm-boot/umstieg/E1_FW.BIN"
# Startprobe in QEMU (optional, ~30 s; braucht qemu-system-arm)
if command -v qemu-system-arm >/dev/null; then
  sh "$dir/werkzeuge/qemu_startprobe.sh" >"$dir/build/qemu_startprobe.txt" || {
    cat "$dir/build/qemu_startprobe.txt"
    exit 1
  }
  grep ": ok$" "$dir/build/qemu_startprobe.txt"
else
  echo "qemu_startprobe: übersprungen (qemu-system-arm fehlt)"
fi
