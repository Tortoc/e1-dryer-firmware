# e1-dryer-firmware

Open-source replacement firmware for the **Chitu E1** two-chamber filament
dryer, plus an optional ESP32-S3 WiFi module that adds a web interface,
MQTT/Home Assistant integration and over-the-air updates for the dryer.

> **Status: beta (0.x).** The firmware runs on the author's own device and
> has passed first real heating tests. Several parts are not yet verified on
> hardware (see [Status](#status)). Use at your own risk.

> **Safety warning.** The E1 switches its heaters directly from **mains
> voltage (230 V AC)** via triacs. Opening the device, connecting a
> debugger or installing the WiFi module exposes you to lethal voltages.
> Always unplug the dryer before opening it. A heating appliance running
> unverified firmware can overheat and cause a fire: never leave it
> unattended while testing. This project comes with **no warranty** (see
> GPL-3.0, sections 15–16).

This project is not affiliated with, endorsed by or supported by Chitu
Systems. "Chitu" and "E1" are used only to name the hardware this firmware
is built for. The original firmware is not included in this repository.

## Features

**Dryer firmware** (STM32F401, `firmware/`)

- Two independently controlled chambers: PI controller with anti-windup,
  setpoint ramp of 5 °C/min to protect the filament, triac burst-fire
  control.
- Protection logic the original firmware lacks: sensor failure and stuck
  sensor detection, over-temperature limit, thermal-runaway detection
  ("heater has no effect"), latching error state, box-removal stop,
  independent watchdog.
- Touch UI (LVGL 9) in 14 languages: German, English, French, Spanish,
  Italian, Portuguese, Turkish, Czech, Polish, Ukrainian, Greek, Simplified
  Chinese, Japanese, Korean (CJK in the "full" build variant only).
- Filament presets, fail-safe settings storage (two copies with CRC in the
  board's SPI flash), silent mode,
  screen timeout, °C/°F, quiet fan run-on after drying.
- Serial console on the debug header (status, commands, diagnostics).
- Own bootloader with USB-stick update (`E1_FW.BIN`) – optional, not yet
  tested on hardware.

**WiFi module** (ESP32-S3, `esp32/`, optional)

- Web interface in the style of the display: status and control of both
  chambers, presets, language and system settings, all 14 languages.
- MQTT with Home Assistant discovery (sensors, controls, "drying finished"
  events).
- Installs dryer firmware through the STM32 ROM bootloader (no USB stick, no
  debugger), including full flash backup and restore of the original
  firmware.
- OTA updates of the module itself with automatic rollback.

## Hardware

- Chitu E1 filament dryer (main board `PJ0001_DYBOX V1.2.0`, STM32F401xE).
  Other board revisions are untested.
- For installing: either the WiFi module (Waveshare ESP32-S3-Zero plus a
  12 V → 5 V step-down converter) or an ST-Link debugger. Wiring, photos and
  pin assignments are in [`hardware/`](hardware/) and
  [`esp32/INBETRIEBNAHME.md`](esp32/INBETRIEBNAHME.md).

**Make a full flash backup before installing anything** – it is the only way
back to the original firmware. Both the ST-Link tools and the WiFi module
create and restore complete backups.

## Building

```sh
git clone --recurse-submodules https://github.com/Tortoc/e1-dryer-firmware.git
sh firmware/test.sh   # host tests (ASan/UBSan) + device firmware builds
sh esp32/test.sh      # protocol/web tests + ESP-IDF build (if installed)
```

Requirements: CMake ≥ 3.20, GCC, `arm-none-eabi-gcc` with newlib-nano,
Python 3; optional SDL2 (PC simulator), QEMU (start-up probe) and ESP-IDF 5.5
(WiFi module).

Build outputs:

| File | Use |
|---|---|
| `firmware/build/arm-voll/e1_firmware.bin` | Full variant (all languages incl. CJK) for the WiFi module or ST-Link |
| `firmware/build/arm-boot/e1_firmware.bin`, `update.GZH` | Compact variant behind the original bootloader; `update.GZH` for the USB-stick path |
| `esp32/build/esp/e1_wlan.bin` | WiFi module firmware |

The PC simulator (`firmware/build/host/e1_simulator`) runs the complete UI
with simulated chambers.

## Installing

| Path | State |
|---|---|
| WiFi module → STM32 ROM bootloader | **Used on the author's device.** Web UI → Settings → Firmware. See [`esp32/INBETRIEBNAHME.md`](esp32/INBETRIEBNAHME.md). |
| ST-Link (SWD) | Tools with mandatory backup: `firmware/werkzeuge/flashen.sh`, `wiederherstellen.sh`, [`hardware/backup_tools/`](hardware/backup_tools/). |
| USB stick with `update.GZH` via the original bootloader | Prepared, format verified, **not yet confirmed on a device**. |
| Own bootloader with `E1_FW.BIN` | Implemented, **not yet tested on a device** ([`firmware/boot/`](firmware/boot/README.md)). |

## Status

Verified on hardware: display, touch, sensors, fans, heating with setpoint
ramp (50 °C: 1.1 °C overshoot, ±0.3 °C steady state), box-removal stop,
settings storage, WiFi module with web UI and firmware installation.

Not yet verified: controller and protection parameters over the full
temperature range (up to 80 °C), own bootloader, USB-stick update, LEDs,
heater thermal fuses. Open tasks are tracked in [`STATUS.md`](STATUS.md).

## Documentation

The **[wiki](https://github.com/Tortoc/e1-dryer-firmware/wiki)** is the
English user guide: installation, the WiFi module mod step by step, web
interface, Home Assistant, debugging.

The detailed developer documentation in the repository is written in
**German**:

| File | Content |
|---|---|
| [`firmware/README.md`](firmware/README.md) | Firmware architecture, build variants, console commands, test procedure on the device |
| [`firmware/boot/README.md`](firmware/boot/README.md) | Own bootloader |
| [`esp32/README.md`](esp32/README.md), [`esp32/INBETRIEBNAHME.md`](esp32/INBETRIEBNAHME.md) | WiFi module: protocol, web API, MQTT, step-by-step installation |
| [`hardware/README.md`](hardware/README.md), [`hardware/PINBELEGUNG.md`](hardware/PINBELEGUNG.md) | Hardware inventory, photos, pin assignment |
| [`STATUS.md`](STATUS.md), [`FORTSCHRITT.md`](FORTSCHRITT.md) | Project status, decisions and full work log |

The firmware was written from scratch. The behaviour of the original
firmware was studied only as a specification; that analysis is not part
of this repository, so some references to `analysis/` in the work log point
to material that is not published.

## Contributing

Bug reports, measurements, translations and pull requests are welcome,
including AI-assisted ones. See [`CONTRIBUTING.md`](CONTRIBUTING.md).

## License

Copyright © the e1-dryer-firmware authors. Licensed under the
**GNU General Public License v3.0 or later** ([`LICENSE`](LICENSE)); every
source file carries an `SPDX-License-Identifier`.

Third-party components keep their own licenses:

| Component | License |
|---|---|
| [LVGL](https://github.com/lvgl/lvgl) | MIT |
| [TinyUSB](https://github.com/hathach/tinyusb) | MIT |
| [FatFs](https://github.com/STMicroelectronics/stm32_mw_fatfs) (ChaN, STMicroelectronics) | BSD-style |
| [STM32F4 HAL/LL drivers](https://github.com/STMicroelectronics/stm32f4xx-hal-driver) | BSD-3-Clause |
| [CMSIS 6](https://github.com/ARM-software/CMSIS_6), [CMSIS device F4](https://github.com/STMicroelectronics/cmsis-device-f4) | Apache-2.0 |
| Montserrat, Source Han Sans, Font Awesome 5 Free (font subsets) | SIL OFL 1.1 – [`firmware/ui/schriften/lizenzen/`](firmware/ui/schriften/lizenzen/) |
| DejaVu Sans (Greek glyphs) | Bitstream Vera / DejaVu license – same folder |
| ESP-IDF (build dependency of the WiFi module, not included) | Apache-2.0 |
