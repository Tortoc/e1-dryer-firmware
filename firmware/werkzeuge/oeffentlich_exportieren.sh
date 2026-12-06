#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Erzeugt das öffentliche Repo „e1-dryer-firmware“ (Nutzerentscheidung
# 2026-12-06: neues Repo ohne Historie) aus dem committeten Stand (HEAD):
# alle Git-Dateien außer analysis/, rekonstruktion/ und CLAUDE.md (Arbeitsregeln,
# Nutzerentscheidung 2026-12-06: nicht veröffentlichen) und wiki/ (geht ins
# GitHub-Wiki, eigenes Repo e1-dryer-firmware.wiki), die Submodule als
# Verweis auf dieselben Commits, ein einziger Commit mit Tag v<Version>.
# Pusht nichts – das Hochladen bleibt ein bewusster Schritt.
#
# Aufruf: sh firmware/werkzeuge/oeffentlich_exportieren.sh ZIELORDNER [--test]
#   --test  Submodule holen (Netz) und firmware/test.sh sowie esp32/test.sh
#           im Export ausführen.
set -eu
quelle=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
ziel=${1:?Aufruf: oeffentlich_exportieren.sh ZIELORDNER [--test]}
pruefen_auch=${2:-}
PRIVAT="analysis rekonstruktion CLAUDE.md wiki"

fehler() { echo "Fehler: $*" >&2; exit 1; }

[ ! -e "$ziel" ] || fehler "Ziel existiert bereits: $ziel"
git -C "$quelle" diff --quiet HEAD -- || fehler "nicht committete Änderungen (exportiert wird HEAD)"
python3 -I "$quelle/firmware/werkzeuge/veroeffentlichung_pruefen.py" "$quelle" >/dev/null ||
  fehler "Veröffentlichungsprüfung meldet Fehler (firmware/werkzeuge/veroeffentlichung_pruefen.py)"
version=$(sed -n 's/^project(e1_firmware VERSION \([0-9.]*\).*/\1/p' "$quelle/firmware/CMakeLists.txt")
[ -n "$version" ] || fehler "Version nicht gefunden (firmware/CMakeLists.txt)"

mkdir -p "$ziel"
ziel=$(CDPATH= cd -- "$ziel" && pwd)
git -C "$quelle" archive --format=tar HEAD | tar -x -C "$ziel"
for p in $PRIVAT; do rm -rf "${ziel:?}/$p"; done

cd "$ziel"
git init -q -b main
# Submodule (Modus 160000) mit demselben Commit wie im privaten Repo
git -C "$quelle" ls-files -s | while read -r modus sha _stufe pfad; do
  if [ "$modus" = 160000 ]; then
    git update-index --add --cacheinfo "160000,$sha,$pfad"
  fi
done
git add -A
git commit -q -m "Initial public release v$version"
git tag -a "v$version" -m "e1-dryer-firmware $version (first public release)"

# Gegenprobe im Export
for p in $PRIVAT; do
  if git ls-files | grep -qE "^$p(/|\$)"; then fehler "private Datei bzw. privater Ordner $p im Export"; fi
done
if git ls-files | grep -qiE '\.(gzh|bin|hex|elf)$|^v[0-9]+\.[0-9]+\.[0-9]+/'; then
  fehler "Originaldateien bzw. Binärdateien im Export"
fi
python3 -I firmware/werkzeuge/veroeffentlichung_pruefen.py . >/dev/null ||
  fehler "Veröffentlichungsprüfung im Export meldet Fehler"
echo "Export: $ziel ($(git ls-files | wc -l) Dateien, Tag v$version)"

if [ "$pruefen_auch" = "--test" ]; then
  git submodule --quiet update --init
  sh firmware/test.sh >firmware-test.log 2>&1 || { tail -n 30 firmware-test.log; fehler "firmware/test.sh im Export"; }
  sh esp32/test.sh >esp32-test.log 2>&1 || { tail -n 30 esp32-test.log; fehler "esp32/test.sh im Export"; }
  rm -f firmware-test.log esp32-test.log
  git status --short | grep -q . && fehler "Tests hinterlassen Dateien im Export: $(git status --short | head -3)"
  echo "Tests im Export: ok"
fi
echo "Veröffentlichen: GitHub-Repo e1-dryer-firmware anlegen, dann im Export"
echo "  git remote add origin <url> && git push -u origin main --tags"
