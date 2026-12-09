#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Erzeugt die SBOM (CycloneDX 1.6, JSON) für Trockner- und WLAN-Firmware.

Erfasst wird, was in den ausgelieferten Abbildern steckt:

* Trockner (STM32): Submodule unter firmware/third_party (Commit und
  `git describe`), Schriften (Teilmengen aus dem LVGL-Submodul), newlib-nano
  und libgcc der ARM-Toolchain.
* WLAN-Modul (ESP32-S3): ESP-IDF mit den Fremdbibliotheken, die im Abbild
  landen (Versionen aus dem ESP-IDF-Baum), newlib und GCC-Laufzeit der
  Xtensa-Toolchain, Webschrift.

Die Ausgabe ist für denselben Stand reproduzierbar (kein Zeitstempel,
Seriennummer aus der Version). Für ein Release nach dem Bauen neu erzeugen.

Aufruf: python3 -I firmware/werkzeuge/sbom_erzeugen.py [-o DATEI]
            [--esp-build esp32/build/esp] [--arm-gcc arm-none-eabi-gcc]
Benötigt: ausgecheckte Submodule, gebautes WLAN-Modul (project_description.json).
"""
import argparse
import json
import re
import subprocess
import sys
import uuid
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
OEFFENTLICH = "https://github.com/Tortoc/e1-dryer-firmware"

# Submodule: Pfad → (Name, Lizenz, Beschreibung, Abbilder)
SUBMODULE = {
    "firmware/third_party/lvgl": ("lvgl", "MIT", "Graphics library for the display", ("trockner",)),
    "firmware/third_party/CMSIS_6": ("CMSIS_6", "Apache-2.0", "CMSIS-Core headers",
                                     ("trockner", "bootloader")),
    "firmware/third_party/cmsis-device-f4": ("cmsis-device-f4", "Apache-2.0",
                                             "STM32F4 device files (startup code, system clock)",
                                             ("trockner", "bootloader")),
    "firmware/third_party/stm32f4xx-hal-driver": ("stm32f4xx-hal-driver", "BSD-3-Clause",
                                                  "STM32F4 LL headers", ("trockner", "bootloader")),
    "firmware/third_party/tinyusb": ("tinyusb", "MIT", "USB host stack (own bootloader)",
                                     ("bootloader",)),
    "firmware/third_party/fatfs": ("fatfs", "BSD-3-Clause", "FAT file system (own bootloader)",
                                   ("bootloader",)),
}

# Schriften (Teilmengen, als C-Tabellen bzw. WOFF2 eingebaut)
SCHRIFTEN = (
    ("Montserrat", "OFL-1.1", "Montserrat-OFL.txt", ("trockner", "wlan")),
    ("Source Han Sans SC", "OFL-1.1", "SourceHanSans-OFL.txt", ("trockner",)),
    ("Font Awesome 5 Free", "OFL-1.1", "FontAwesome5-LICENSE.txt", ("trockner",)),
    ("DejaVu Sans", "Bitstream-Vera", "DejaVu-LICENSE.txt", ("trockner",)),
)
GCC_AUSNAHME = "GPL-3.0-or-later WITH GCC-exception-3.1"


def git(*args, cwd=REPO):
    return subprocess.run(["git", *args], cwd=cwd, check=True, capture_output=True,
                          text=True).stdout.strip()


def fehler(text):
    sys.exit(f"Fehler: {text}")


def lizenz(ausdruck):
    if " " in ausdruck:
        return [{"expression": ausdruck}]
    return [{"license": {"id": ausdruck}}]


def komponente(ref, name, version, lizenz_ausdruck, art="library", **mehr):
    k = {"type": art, "bom-ref": ref, "name": name}
    if version:
        k["version"] = version
    if lizenz_ausdruck:
        k["licenses"] = lizenz(lizenz_ausdruck)
    k.update(mehr)
    return k


def makro(datei, name):
    m = re.search(rf"#define\s+{name}\s+\"?([^\"\s]+)\"?", Path(datei).read_text(errors="replace"))
    if not m:
        fehler(f"{name} nicht gefunden in {datei}")
    return m.group(1)


def newlib_version(include):
    return makro(Path(include) / "_newlib_version.h", "_NEWLIB_VERSION")


def submodule():
    eintraege = {}
    for zeile in git("ls-files", "-s").splitlines():
        if not zeile.startswith("160000"):
            continue
        kopf, pfad = zeile.split("\t", 1)
        commit = kopf.split()[1]
        if pfad not in SUBMODULE:
            fehler(f"Submodul {pfad} fehlt in SUBMODULE (Lizenz eintragen)")
        url = git("config", "-f", ".gitmodules", f"submodule.{pfad}.url")
        m = re.match(r"https://github\.com/([^/]+)/([^/]+?)(?:\.git)?$", url)
        if not m:
            fehler(f"unerwartete URL {url}")
        try:
            beschreibung = git("describe", "--tags", "--always", cwd=REPO / pfad)
        except subprocess.CalledProcessError:
            fehler(f"Submodul {pfad} nicht ausgecheckt (git submodule update --init)")
        name, lz, text, abbilder = SUBMODULE[pfad]
        eintraege[pfad] = (komponente(
            f"submodule:{name}", name, beschreibung, lz, description=text,
            purl=f"pkg:github/{m.group(1)}/{m.group(2)}@{commit}",
            externalReferences=[{"type": "vcs", "url": url}],
            properties=[{"name": "e1:commit", "value": commit},
                        {"name": "e1:path", "value": pfad}]), abbilder)
    fehlend = set(SUBMODULE) - set(eintraege)
    if fehlend:
        fehler(f"in SUBMODULE, aber kein Submodul: {sorted(fehlend)}")
    return eintraege


def arm_toolchain(gcc):
    version = subprocess.run([gcc, "-dumpversion"], check=True, capture_output=True,
                             text=True).stdout.strip()
    kopf = subprocess.run([gcc, "-print-file-name=include/_newlib_version.h"], check=True,
                          capture_output=True, text=True).stdout.strip()
    if not Path(kopf).is_file():
        sysroot = subprocess.run([gcc, "-print-sysroot"], capture_output=True, text=True).stdout.strip()
        kopf = str(Path(sysroot or "/usr/arm-none-eabi") / "include/_newlib_version.h")
    return version, newlib_version(Path(kopf).parent)


def esp_teile(esp_build):
    beschreibung = Path(esp_build) / "project_description.json"
    if not beschreibung.is_file():
        fehler(f"{beschreibung} fehlt (WLAN-Modul erst bauen: sh esp32/test.sh)")
    d = json.loads(beschreibung.read_text())
    idf, idf_version = Path(d["idf_path"]), d["git_revision"]
    k = idf / "components"
    cc = Path(d["c_compiler"])
    gcc_version = subprocess.run([str(cc), "-dumpversion"], check=True, capture_output=True,
                                 text=True).stdout.strip()
    xtensa_include = cc.parents[1] / "xtensa-esp-elf" / "include"
    lwip = ".".join(makro(k / "lwip/lwip/src/include/lwip/init.h", f"LWIP_VERSION_{t}")
                    for t in ("MAJOR", "MINOR", "REVISION"))
    cjson = ".".join(makro(k / "json/cJSON/cJSON.h", f"CJSON_VERSION_{t}")
                     for t in ("MAJOR", "MINOR", "PATCH"))
    http = ".".join(makro(k / "http_parser/http_parser.h", f"HTTP_PARSER_VERSION_{t}")
                    for t in ("MAJOR", "MINOR", "PATCH"))
    mbedtls = makro(k / "mbedtls/mbedtls/include/mbedtls/build_info.h", "MBEDTLS_VERSION_STRING")
    freertos = makro(k / "freertos/FreeRTOS-Kernel/include/freertos/task.h",
                     "tskKERNEL_VERSION_NUMBER").lstrip("V")
    mqtt_commit = git("rev-parse", "HEAD", cwd=k / "mqtt/esp-mqtt")
    v = idf_version.lstrip("v")
    teile = [
        komponente("esp:freertos", "FreeRTOS-Kernel (ESP-IDF)", freertos, "MIT",
                   description="Real-time kernel, ESP-IDF port"),
        komponente("esp:lwip", "lwIP (ESP-IDF)", lwip, "BSD-3-Clause",
                   description="TCP/IP stack, Espressif fork",
                   cpe=f"cpe:2.3:a:lwip_project:lwip:{lwip}:*:*:*:*:*:*:*"),
        komponente("esp:mbedtls", "Mbed TLS (ESP-IDF)", mbedtls,
                   "Apache-2.0 OR GPL-2.0-or-later",
                   description="Cryptography (WPA, hashes), Espressif fork",
                   cpe=f"cpe:2.3:a:arm:mbed_tls:{mbedtls}:*:*:*:*:*:*:*"),
        komponente("esp:cjson", "cJSON", cjson, "MIT", description="JSON for the web API and MQTT",
                   cpe=f"cpe:2.3:a:cjson_project:cjson:{cjson}:*:*:*:*:*:*:*"),
        komponente("esp:esp-mqtt", "esp-mqtt", None, "Apache-2.0", description="MQTT client",
                   purl=f"pkg:github/espressif/esp-mqtt@{mqtt_commit}"),
        komponente("esp:http_parser", "http_parser", http, "MIT",
                   description="HTTP parser of the web server"),
        komponente("esp:wpa_supplicant", "wpa_supplicant (ESP-IDF)", None, "BSD-3-Clause",
                   description="WPA/WPA2/WPA3 (part of ESP-IDF " + idf_version + ")"),
        komponente("esp:wifi-libraries", "Espressif Wi-Fi/PHY libraries", None, "Apache-2.0",
                   description="Binary libraries (net80211, pp, phy, coex) from ESP-IDF "
                   + idf_version),
        komponente("esp:newlib", "newlib (Xtensa-Toolchain)", newlib_version(xtensa_include),
                   None, description="C library, BSD-style per-file licenses"),
        komponente("esp:gcc-runtime", "libgcc, libstdc++ (Xtensa-Toolchain)", gcc_version,
                   GCC_AUSNAHME, description="GCC runtime, " + cc.parents[2].name),
    ]
    idf_k = komponente("esp:esp-idf", "ESP-IDF", idf_version, "Apache-2.0", art="framework",
                       description="Espressif IoT Development Framework (target esp32s3)",
                       purl=f"pkg:github/espressif/esp-idf@{idf_version}",
                       cpe=f"cpe:2.3:a:espressif:esp-idf:{v}:*:*:*:*:*:*:*",
                       components=teile)
    return idf_k, [t["bom-ref"] for t in teile]


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("-o", "--ausgabe", help="Zieldatei (sonst Standardausgabe)")
    ap.add_argument("--esp-build", default=str(REPO / "esp32/build/esp"))
    ap.add_argument("--arm-gcc", default="arm-none-eabi-gcc")
    a = ap.parse_args()

    cmake = (REPO / "firmware/CMakeLists.txt").read_text()
    m = re.search(r"^project\(e1_firmware VERSION ([0-9.]+)", cmake, re.M)
    if not m:
        fehler("Version nicht gefunden (firmware/CMakeLists.txt)")
    version = m.group(1)

    subs = submodule()
    gcc_version, newlib = arm_toolchain(a.arm_gcc)
    idf, idf_teile = esp_teile(a.esp_build)

    lizenzordner = REPO / "firmware/ui/schriften/lizenzen"
    schriften = []
    for name, lz, datei, abbilder in SCHRIFTEN:
        if not (lizenzordner / datei).is_file():
            fehler(f"Lizenztext fehlt: {lizenzordner / datei}")
        ref = "font:" + name.lower().replace(" ", "-")
        schriften.append((komponente(
            ref, name, None, lz, art="data",
            description="Subset from lvgl/scripts/generators/built_in_font",
            properties=[{"name": "e1:license-file",
                         "value": f"firmware/ui/schriften/lizenzen/{datei}"}]), abbilder))

    arm = [
        komponente("arm:newlib-nano", "newlib-nano (ARM-Toolchain)", newlib, None,
                   description="C library, BSD-style per-file licenses"),
        komponente("arm:libgcc", "libgcc (ARM-Toolchain)", gcc_version, GCC_AUSNAHME,
                   description="GCC runtime"),
    ]
    abbild_def = {
        "trockner": ("e1_firmware", "Dryer firmware, STM32F401 (full and compact variants)"),
        "bootloader": ("e1_bootloader", "Own bootloader with USB-stick update "
                       "(not in the release, not tested on a device)"),
        "wlan": ("e1_wlan", "WiFi module firmware, ESP32-S3"),
    }
    abbilder = {s: komponente(f"firmware:{n}", n, version, "GPL-3.0-or-later", art="firmware",
                              description=t)
                for s, (n, t) in abbild_def.items()}
    abh = {s: [] for s in abbilder}
    for k, ziele in [*subs.values(), *schriften]:
        for z in ziele:
            abh[z].append(k["bom-ref"])
    for z in ("trockner", "bootloader"):
        abh[z] += [k["bom-ref"] for k in arm]
    abh["wlan"].append(idf["bom-ref"])

    wurzel = komponente("e1-dryer-firmware", "e1-dryer-firmware", version, "GPL-3.0-or-later",
                        art="application",
                        description="Open-source replacement firmware for the Chitu E1 "
                        "filament dryer and its WiFi module",
                        purl=f"pkg:github/Tortoc/e1-dryer-firmware@v{version}",
                        externalReferences=[{"type": "vcs", "url": OEFFENTLICH + ".git"},
                                            {"type": "website", "url": OEFFENTLICH}])
    bom = {
        "bomFormat": "CycloneDX",
        "specVersion": "1.6",
        "serialNumber": "urn:uuid:" + str(uuid.uuid5(uuid.NAMESPACE_URL,
                                                      f"{OEFFENTLICH}/sbom/{version}")),
        "version": 1,
        "metadata": {
            "tools": {"components": [{"type": "application", "name": "sbom_erzeugen.py",
                                      "description": "firmware/werkzeuge/sbom_erzeugen.py"}]},
            "component": wurzel,
        },
        "components": [*abbilder.values(), *(k for k, _ in subs.values()),
                       *(k for k, _ in schriften), *arm, idf],
        "dependencies": [
            {"ref": wurzel["bom-ref"], "dependsOn": [k["bom-ref"] for k in abbilder.values()]},
            *({"ref": abbilder[s]["bom-ref"], "dependsOn": sorted(abh[s])} for s in abbilder),
            {"ref": idf["bom-ref"], "dependsOn": idf_teile},
        ],
    }
    text = json.dumps(bom, ensure_ascii=False, indent=2) + "\n"
    if a.ausgabe:
        Path(a.ausgabe).write_text(text)
    else:
        sys.stdout.write(text)


if __name__ == "__main__":
    main()
