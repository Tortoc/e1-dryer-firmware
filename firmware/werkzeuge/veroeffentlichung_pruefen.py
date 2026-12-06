#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Prüft vor einer Veröffentlichung, welche Dateien des Repos hinaus dürfen.

Geprüft werden alle von Git verfolgten Dateien (ohne Submodule):

* PRIVAT    – Bereiche mit Analyse der Originalfirmware (nie veröffentlichen)
* FEHLER    – Quelltext ohne SPDX-Kopf; Chitu-Originaldateien im Repo
* PRÜFEN    – Inhalt sieht nach Originalfirmware aus (Ghidra-Bezeichner,
              Adressen der Originalfirmware) oder ist bekannt übernommen
* HERKUNFT  – Bilder/Binärdateien: Herkunft muss klar sein

Aufruf: python3 -I firmware/werkzeuge/veroeffentlichung_pruefen.py [REPO]
Rückgabe 1, wenn es FEHLER gibt, sonst 0. Ändert nichts.
"""
import re
import subprocess
import sys
from pathlib import Path

# Nie veröffentlichen: Analyse und Rekonstruktion der Originalfirmware.
PRIVAT = ("analysis/", "rekonstruktion/")

# Originaldateien von Chitu dürfen nie im Repo stehen.
VERBOTEN = (re.compile(r"(^|/)v\d+\.\d+\.\d+/"), re.compile(r"\.gzh$", re.I),
            re.compile(r"^hardware/backup/"), re.compile(r"\.(bin|hex|elf)$", re.I))

QUELLTEXT = {".c", ".h", ".cpp", ".py", ".sh", ".java", ".tcl", ".cfg", ".cmake",
             ".ino", ".ld", ".in", ".s"}
QUELLTEXT_NAMEN = {"CMakeLists.txt"}
BINAER = {".png", ".jpg", ".jpeg", ".gif", ".bmp", ".pdf", ".ttf", ".otf", ".woff"}

# Bekannte Fälle mit Begründung (Pfad-Präfix → Hinweis)
BEKANNT_PRUEFEN = {
}
# Von Hand geprüft, Inhalt ist eigen (Pfad → Begründung)
GEPRUEFT = {
    "hardware/backup_tools/test_analyze_dump.py": "synthetische Testadressen",
    # Nutzerentscheidung 2026-11-18: unverändert veröffentlichen
    "FORTSCHRITT.md": "Arbeitsprotokoll inkl. Analyse-Details, freigegeben",
    "CLAUDE.md": "Arbeitsregeln, eigen; wird nicht veröffentlicht (Export lässt sie weg)",
    "hardware/PINBELEGUNG.md": "Adressen als Belege, freigegeben",
    "hardware/README.md": "Adressen als Belege, freigegeben",
}
HERKUNFT = {
    "firmware/ui/bilder/": "eigene Bildschirmfotos aus dem Simulator",
    "firmware/ui/logo/e1_logo_quelle.png": "Logo-Vorlage vom Nutzer (KI-generiert, Rechte beim Nutzer, 2026-11-18)",
    "firmware/ui/logo/e1_logo_vorschau.png": "aus der Logo-Vorlage erzeugt",
    "hardware/fotos/": "eigene Fotos des Geräts",
    "hardware/st-link_anschluss.png": "eigene Beschriftung auf eigenem Foto",
    "wiki/images/": "eigene Bildschirmfotos (Simulator, Mock-Server mit erfundenen Werten), "
    "englische Fassungen der eigenen Zeichnungen (hardware/werkzeuge --englisch), eigenes Foto",
    "hardware/esp32_anschluss_teil_a.png": "eigene Zeichnung (hardware/werkzeuge/esp32_anschluss.py)",
    "hardware/esp32_anschluss_teil_b.png": "eigene Zeichnung (hardware/werkzeuge/esp32_anschluss.py)",
    "hardware/esp32_modul_markiert.png": "eigenes Foto, markiert mit esp32_bauteile_markieren.py",
    "hardware/step_down_markiert.png": "eigenes Foto, markiert mit esp32_bauteile_markieren.py",
}
# Erlaubte Adressen (eigene Firmware, Bootloader-Schnittstelle,
# Sektorgrenzen des STM32F401 laut Datenblatt)
EIGENE_ADRESSEN = {"0x08000000", "0x08008000", "0x08007ffc", "0x08007fff",
                   "0x08004000", "0x0800c000", "0x08010000", "0x08020000",
                   "0x08040000", "0x08060000"}

GHIDRA = re.compile(r"\b(?:FUN|DAT|LAB|PTR|UNK|switchD)_0800[0-9a-fA-F]{4}\b"
                    r"|\bundefined[1248]\b|\b[iu]Var\d+\b|\bpu?[ci]Var\d+\b")
ADRESSE = re.compile(r"\b0x080[0-3][0-9a-fA-F]{4}\b")
ADRESSEN_SCHWELLE = 3


def git_dateien(repo):
    aus = subprocess.run(["git", "-C", str(repo), "ls-files", "-s"], check=True,
                         capture_output=True, text=True).stdout
    # Modus 160000 = Submodul (Fremdcode mit eigener Lizenz)
    return [z.split("\t", 1)[1] for z in aus.splitlines() if not z.startswith("160000")]


def passt(pfad, tabelle):
    for praefix, hinweis in tabelle.items():
        if pfad == praefix or (praefix.endswith("/") and pfad.startswith(praefix)):
            return hinweis
    return None


def ist_quelltext(p):
    return p.suffix.lower() in QUELLTEXT or p.name in QUELLTEXT_NAMEN


def pruefe(repo):
    privat, fehler, pruefen, herkunft, ok = [], [], [], [], 0
    for name in git_dateien(repo):
        pfad = repo / name
        p = Path(name)
        if any(r.search(name) for r in VERBOTEN):
            fehler.append((name, "Originaldatei bzw. Abzug – darf nicht ins Repo"))
            continue
        if name.startswith(PRIVAT):
            privat.append(name)
            continue
        if not pfad.is_file():
            continue
        if p.suffix.lower() in BINAER:
            herkunft.append((name, passt(name, HERKUNFT) or "Herkunft unbekannt"))
            continue
        text = pfad.read_text(encoding="utf-8", errors="replace")
        befund = []
        if passt(name, GEPRUEFT):
            text = ""  # nur noch SPDX prüfen (s. u.)
            text_kopf = pfad.read_text(encoding="utf-8", errors="replace")[:600]
        else:
            text_kopf = text[:600]
        hinweis = passt(name, BEKANNT_PRUEFEN)
        if hinweis:
            befund.append(hinweis)
        ghidra = sorted(set(GHIDRA.findall(text)))
        if ghidra:
            befund.append("Ghidra-Bezeichner: " + ", ".join(ghidra[:5]))
        adressen = sorted({a.lower() for a in ADRESSE.findall(text)} - EIGENE_ADRESSEN)
        if len(adressen) >= ADRESSEN_SCHWELLE:
            befund.append(f"{len(adressen)} Adressen der Originalfirmware, z. B. "
                          + ", ".join(adressen[:3]))
        if befund:
            pruefen.append((name, "; ".join(befund)))
        if ist_quelltext(p) and "SPDX-License-Identifier" not in text_kopf:
            fehler.append((name, "Quelltext ohne SPDX-Kopf"))
        elif not befund:
            ok += 1
    return privat, fehler, pruefen, herkunft, ok


def liste(titel, eintraege):
    print(f"\n{titel} ({len(eintraege)})")
    for name, grund in eintraege:
        print(f"  {name}\n      {grund}")


def gruppiert(titel, eintraege):
    gruppen = {}
    for name, grund in eintraege:
        gruppen.setdefault(grund, []).append(name)
    print(f"\n{titel} ({len(eintraege)})")
    for grund, namen in gruppen.items():
        print(f"  {grund}: " + (namen[0] if len(namen) == 1 else f"{len(namen)} Dateien"))
        if len(namen) > 1:
            ordner = sorted({n.rsplit("/", 1)[0] + "/" for n in namen})
            print("      " + ", ".join(ordner))


def main():
    repo = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).resolve().parents[2]
    privat, fehler, pruefen, herkunft, ok = pruefe(repo)
    bereiche = sorted({n.split("/", 1)[0] + "/" for n in privat})
    print(f"PRIVAT: {len(privat)} Dateien in {', '.join(bereiche) or '-'} (nicht veröffentlichen)")
    liste("FEHLER", fehler)
    liste("PRÜFEN", pruefen)
    gruppiert("HERKUNFT", herkunft)
    print(f"\nOhne Befund: {ok} Dateien")
    return 1 if fehler else 0


if __name__ == "__main__":
    sys.exit(main())
