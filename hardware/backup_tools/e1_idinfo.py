#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Wertet die "E1 KEY=VALUE"-Zeilen eines OpenOCD-Logs (identify.sh) aus.

Aufruf:  python3 -I e1_idinfo.py LOGDATEI            -> Klartextbericht
         python3 -I e1_idinfo.py LOGDATEI --get KEY  -> einzelner Wert

Exitcodes (Bericht): 0 = STM32F4(-kompatibel) und RDP Level 0 (Abzug möglich),
3 = RDP Level 1, 4 = RDP Level 2, 5 = kein STM32F4 erkannt / unplausibel,
6 = keine verwertbaren Daten (keine Verbindung), 2 = Aufruffehler.
Nur Auswertung von Text, kein Gerätezugriff.
"""
import sys

EXIT_OK, EXIT_USAGE, EXIT_RDP1, EXIT_RDP2, EXIT_NOT_F4, EXIT_NO_DATA = 0, 2, 3, 4, 5, 6

# DBGMCU_IDCODE DEV_ID (Bits 11:0) der STM32F4-Familie (RM0090, RM0368,
# RM0383, RM0390, RM0401, RM0402, RM0386, RM0430). GD32F4-Klone melden
# meist dieselben Werte (z. B. 0x413), lassen sich darüber also nicht
# von ST unterscheiden.
F4_DEV_IDS = {
    0x413: "STM32F405/407/415/417 (oder Klon, z. B. GD32F405/407)",
    0x419: "STM32F42x/43x (oder Klon, z. B. GD32F450/470)",
    0x423: "STM32F401xB/C",
    0x433: "STM32F401xD/E",
    0x431: "STM32F411xC/E",
    0x458: "STM32F410",
    0x441: "STM32F412",
    0x421: "STM32F446",
    0x434: "STM32F469/479",
    0x463: "STM32F413/423",
}

KEYS = ("RESET_HALT", "ZUSTAND", "IDCODE", "CPUID", "FLASHSIZE_WORD",
        "UID0", "UID1", "UID2", "OPTCR", "IDENTIFY")


def parse_log(text):
    """Letzter Wert je Schlüssel aus Zeilen der Form 'E1 KEY=VALUE'."""
    values = {}
    for line in text.splitlines():
        line = line.strip()
        if not line.startswith("E1 ") or "=" not in line:
            continue
        key, value = line[3:].split("=", 1)
        values[key.strip()] = value.strip()
    return values


def _num(values, key):
    raw = values.get(key)
    if raw is None or raw == "FEHLER":
        return None
    try:
        return int(raw, 16)
    except ValueError:
        return None


def rdp_level(optcr):
    rdp = (optcr >> 8) & 0xFF
    if rdp == 0xAA:
        return 0
    if rdp == 0xCC:
        return 2
    return 1


def interpret(values):
    """Liefert (Exitcode, Liste von Klartextzeilen, Dict abgeleiteter Werte)."""
    lines = []
    derived = {}
    idcode = _num(values, "IDCODE")
    cpuid = _num(values, "CPUID")
    if idcode is None and cpuid is None:
        lines.append("FEHLER: Keine Register gelesen – keine SWD-Verbindung.")
        lines.append("Mögliche Ursachen: Verkabelung, Takt, NRST nicht verbunden,")
        lines.append("Firmware belegt PA13/PA14, oder RDP Level 2 (SWD gesperrt).")
        return EXIT_NO_DATA, lines, derived

    lines.append("Reset+Halt: %s (Zustand: %s)" % (
        values.get("RESET_HALT", "?"), values.get("ZUSTAND", "?")))
    plausible = True
    if idcode is not None:
        dev_id = idcode & 0xFFF
        rev_id = idcode >> 16
        derived["dev_id"] = "0x%03x" % dev_id
        name = F4_DEV_IDS.get(dev_id)
        lines.append("DBGMCU_IDCODE: 0x%08x (DEV_ID 0x%03x, REV_ID 0x%04x) -> %s" % (
            idcode, dev_id, rev_id, name or "UNBEKANNT (kein STM32F4-Wert)"))
        if name is None:
            plausible = False
    else:
        lines.append("DBGMCU_IDCODE: nicht lesbar")
        plausible = False

    if cpuid is not None:
        implementer = cpuid >> 24
        partno = (cpuid >> 4) & 0xFFF
        variant = (cpuid >> 20) & 0xF
        revision = cpuid & 0xF
        core = {0xC24: "Cortex-M4", 0xC23: "Cortex-M3", 0xC27: "Cortex-M7",
                0xC20: "Cortex-M0", 0xC60: "Cortex-M0+", 0xD21: "Cortex-M33"}.get(partno, "unbekannt")
        lines.append("CPUID: 0x%08x -> %s r%dp%d (Implementer 0x%02x)" % (
            cpuid, core, variant, revision, implementer))
        if partno != 0xC24 or implementer != 0x41:
            plausible = False
    else:
        lines.append("CPUID: nicht lesbar")
        plausible = False

    size_word = _num(values, "FLASHSIZE_WORD")
    flash_kb = None
    if size_word is not None:
        flash_kb = size_word >> 16
        if 64 <= flash_kb <= 2048:
            derived["flash_kb"] = str(flash_kb)
            derived["flash_bytes"] = str(flash_kb * 1024)
            lines.append("Flashgröße (0x1FFF7A22): %d KiB" % flash_kb)
        else:
            lines.append("Flashgröße (0x1FFF7A22): 0x%04x – UNPLAUSIBEL" % flash_kb)
            plausible = False
    else:
        lines.append("Flashgröße: nicht lesbar")
        plausible = False

    uid = [values.get("UID%d" % i, "FEHLER") for i in range(3)]
    if "FEHLER" not in uid:
        derived["uid"] = "-".join(u[2:] for u in uid)
        lines.append("UID (0x1FFF7A10): %s" % derived["uid"])
    else:
        lines.append("UID: nicht (vollständig) lesbar")

    optcr = _num(values, "OPTCR")
    level = None
    if optcr is not None:
        level = rdp_level(optcr)
        derived["optcr"] = "0x%08x" % optcr
        derived["rdp_level"] = str(level)
        rdp = (optcr >> 8) & 0xFF
        meaning = {0: "Level 0 – kein Ausleseschutz, Abzug möglich",
                   1: "Level 1 – Ausleseschutz AKTIV, Flash per SWD nicht lesbar",
                   2: "Level 2 – Chip dauerhaft gesperrt"}[level]
        lines.append("FLASH_OPTCR: 0x%08x -> RDP-Byte 0x%02x = %s" % (optcr, rdp, meaning))
        wdg_sw = (optcr >> 5) & 1
        lines.append("  Watchdog: %s" % (
            "Software (startet nur per Firmware)" if wdg_sw else
            "HARDWARE (IWDG läuft ab Reset; wird im Halt eingefroren)"))
        nwrp = (optcr >> 16) & 0xFFF
        protected = [str(i) for i in range(12) if not (nwrp >> i) & 1]
        lines.append("  Schreibschutz-Sektoren (nWRP=0): %s" % (", ".join(protected) or "keine"))
    else:
        lines.append("FLASH_OPTCR: nicht lesbar")
        plausible = False

    if not plausible:
        lines.append("")
        lines.append("ACHTUNG: Kein (plausibler) STM32F4 erkannt. Kein Abzug starten!")
        lines.append("Werte bitte unverändert mitteilen (Log-Datei), damit Klon/Typ geprüft wird.")
        return EXIT_NOT_F4, lines, derived
    if level == 0:
        lines.append("")
        lines.append("ERGEBNIS: STM32F4-kompatibel, RDP Level 0 -> Abzug mit dump_flash.sh möglich.")
        return EXIT_OK, lines, derived
    if level == 2:
        lines.append("")
        lines.append("ERGEBNIS: RDP Level 2 – Auslesen per SWD unmöglich. Nichts weiter versuchen.")
        return EXIT_RDP2, lines, derived
    lines.append("")
    lines.append("ERGEBNIS: RDP Level 1 – Flash ist ausgelesegeschützt. KEIN Abzug möglich.")
    lines.append("NICHT entsperren: Der Wechsel auf Level 0 löscht den kompletten Flash")
    lines.append("(Bootloader + Firmware) unwiderruflich. Stattdessen Befund mitteilen.")
    return EXIT_RDP1, lines, derived


def main(argv):
    if len(argv) not in (2, 4) or (len(argv) == 4 and argv[2] != "--get"):
        sys.stderr.write(__doc__)
        return EXIT_USAGE
    try:
        with open(argv[1], encoding="utf-8", errors="replace") as handle:
            values = parse_log(handle.read())
    except OSError as exc:
        sys.stderr.write("Log nicht lesbar: %s\n" % exc)
        return EXIT_USAGE
    code, lines, derived = interpret(values)
    if len(argv) == 4:
        key = argv[3]
        value = derived.get(key, values.get(key))
        if value is None:
            return EXIT_NO_DATA
        print(value)
        return 0
    print("\n".join(lines))
    return code


if __name__ == "__main__":
    sys.exit(main(sys.argv))
