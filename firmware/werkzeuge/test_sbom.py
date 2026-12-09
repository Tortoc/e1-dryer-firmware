#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Prüft die eingecheckte SBOM (sbom.cdx.json) gegen den Stand des Repos.

Ohne ESP-IDF und Toolchain: Version wie in firmware/CMakeLists.txt, jedes
Submodul mit seinem Commit, Lizenztexte der Schriften vorhanden, bom-refs
eindeutig, alle Abhängigkeiten auflösbar. Bei Abweichung neu erzeugen mit
python3 -I firmware/werkzeuge/sbom_erzeugen.py -o sbom.cdx.json
"""
import json
import re
import subprocess
from pathlib import Path

repo = Path(__file__).resolve().parents[2]
bom = json.loads((repo / "sbom.cdx.json").read_text())
hinweis = " – neu erzeugen: python3 -I firmware/werkzeuge/sbom_erzeugen.py -o sbom.cdx.json"

assert bom["bomFormat"] == "CycloneDX" and bom["specVersion"] == "1.6"
version = re.search(r"^project\(e1_firmware VERSION ([0-9.]+)",
                    (repo / "firmware/CMakeLists.txt").read_text(), re.M).group(1)
assert bom["metadata"]["component"]["version"] == version, "Version veraltet" + hinweis


def alle(ks):
    for k in ks:
        yield k
        yield from alle(k.get("components", []))


komponenten = list(alle(bom["components"]))
refs = [bom["metadata"]["component"]["bom-ref"]] + [k["bom-ref"] for k in komponenten]
assert len(refs) == len(set(refs)), "bom-ref doppelt"
for k in komponenten:
    if k["type"] == "firmware":
        assert k["version"] == version, f"{k['name']}: Version veraltet" + hinweis
for d in bom["dependencies"]:
    assert d["ref"] in refs, d["ref"]
    for z in d["dependsOn"]:
        assert z in refs, z

pfade = {}
for k in komponenten:
    for p in k.get("properties", []):
        if p["name"] == "e1:path":
            pfade[p["value"]] = k
        if p["name"] == "e1:license-file":
            assert (repo / p["value"]).is_file(), p["value"]
aus = subprocess.run(["git", "-C", str(repo), "ls-files", "-s"], check=True,
                     capture_output=True, text=True).stdout
submodule = {z.split("\t", 1)[1]: z.split()[1] for z in aus.splitlines() if z.startswith("160000")}
assert set(submodule) == set(pfade), f"Submodule {sorted(set(submodule) ^ set(pfade))}" + hinweis
for pfad, commit in submodule.items():
    assert pfade[pfad]["purl"].endswith("@" + commit), f"{pfad}: Commit veraltet" + hinweis
print(f"SBOM: {len(komponenten)} Komponenten, Version {version}, ok")
