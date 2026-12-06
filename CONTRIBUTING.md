# Contributing

Thanks for your interest in e1-dryer-firmware! Contributions of every size are
welcome: a bug report, a measurement from your own dryer, a translation fix or
a pull request.

Issues and pull requests can be written in English or German.

## Ways to help

- **Test on your device** and report what works and what doesn't. Please
  include your main board revision, the chip ID and display ID from the
  diagnostics page (or `diag`) and the firmware version.
- **Measurements:** heat-up curves and steady-state behaviour up to 80 °C,
  whether your heaters have a thermal fuse, sensor noise. They help to set
  the controller and protection parameters, which are only verified at 50 °C
  so far.
- **Translations:** the display and web interface have 14 languages. Several,
  especially Chinese, Japanese and Korean, are machine translations and need
  a review by native speakers.
- **Untested paths:** the USB-stick update (`update.GZH`) and the project's
  own bootloader have not run on a real device yet.
- **Code and documentation:** bug fixes, features, the wiki.

## AI-assisted contributions

Contributions made with AI tools (code assistants, chat models, agents) are
**allowed and welcome**. They are held to the same standard as any other
contribution:

- You understand what you submit and can explain it in the review.
- The tests pass (see below) and new behaviour comes with tests.
- Claims in the description are checked, not guessed: if you ran it on a
  device, say so; if you only ran the host tests, say that.

A short note in the pull request on how you used AI helps the review, but it
is not required.

## Before you open a pull request

```sh
sh firmware/test.sh   # host tests with ASan/UBSan, device builds, publication check
sh esp32/test.sh      # protocol and web tests, ESP-IDF build if installed
```

- **Safety first.** This firmware switches mains-powered heaters. Never weaken
  a protection check (sensor timeout, over-temperature, heater-ineffective
  detection, box removal, watchdog) without discussing it in an issue first.
  Changes to heating, protection or fan logic need host tests in
  `firmware/tests/`. Test on hardware only under supervision.
- **Clean-room rule.** Do not submit code, data, images or fonts taken or
  derived from the original Chitu firmware or its update files. Behaviour
  may be re-implemented from observation and datasheets, not copied.
- **License.** The project is GPL-3.0-or-later. New source files start with
  `SPDX-License-Identifier: GPL-3.0-or-later`; by contributing you agree to
  license your contribution under these terms. Third-party code must have a
  compatible license and keep its notice.
- **Style.** Follow the existing code: C11, integers only in the core
  (1/100 °C, ms, per mille), no dynamic allocation. Identifiers and comments
  in the code are German; keep it consistent within a file. Commit messages
  in English, imperative mood, first line up to about 72 characters.
- **Keep it focused.** One topic per pull request; no unrelated
  reformatting.

## Reporting a bug

Please include the firmware version, what you did and what happened, the
output of `status` and `diag`, and `/api/e1/konsole` if you use the WiFi
module. Remove your WiFi name and IP address before posting. See
[Debugging and troubleshooting](https://github.com/Tortoc/e1-dryer-firmware/wiki/Debugging-and-Troubleshooting)
in the wiki.
