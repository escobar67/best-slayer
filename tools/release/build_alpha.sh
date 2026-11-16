#!/usr/bin/env bash
# Build alpha Windows pour testeurs (2026-11-16).
# Usage : GODOT=/chemin/vers/godot tools/release/build_alpha.sh
# Exporte le preset « Windows Desktop » (export_presets.cfg) en release vers build/BestSlayer.exe, puis crée
# build/alpha-<version>-b<build>.zip avec l'exe et README-testeurs.txt (version lue dans assets/data/alpha.json).
# build/ est ignoré par Git : rien n'est commité.
set -euo pipefail
cd "$(dirname "$0")/../.."
GODOT="${GODOT:-godot}"

read -r VERSION BUILD < <(python3 -c 'import json;d=json.load(open("assets/data/alpha.json"));print(d["version"],d["build"])')
DATA=$(python3 -c 'import json;print(json.load(open("assets/data/data_manifest.json"))["data_version"])')
LABEL="${VERSION} (build ${BUILD}, données v${DATA})"
NAME="alpha-${VERSION}-b${BUILD}"

mkdir -p build
rm -f build/BestSlayer.exe "build/${NAME}.zip"
"$GODOT" --headless --path . --export-release "Windows Desktop" build/BestSlayer.exe
test -s build/BestSlayer.exe

STAGE="build/${NAME}"
rm -rf "$STAGE" && mkdir -p "$STAGE"
cp build/BestSlayer.exe "$STAGE/"
sed "s/{VERSION}/${LABEL}/g" tools/release/README-testeurs.txt | sed 's/$/\r/' > "$STAGE/README-testeurs.txt"
(cd build && rm -f "${NAME}.zip" && zip -q -r "${NAME}.zip" "${NAME}")
rm -rf "$STAGE"
ls -l build/BestSlayer.exe "build/${NAME}.zip"
echo "ZIP build/${NAME}.zip — ${LABEL}"
