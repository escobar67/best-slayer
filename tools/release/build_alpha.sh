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
# Zip au format Windows (attributs DOS, pas de droits Unix) : l'extracteur intégré de Windows l'ouvre sans erreur
python3 - "build/${NAME}.zip" "$STAGE" "$NAME" <<'PY'
import os, sys, time, zipfile
out, stage, name = sys.argv[1], sys.argv[2], sys.argv[3]
with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED, compresslevel=6) as z:
    for f in sorted(os.listdir(stage)):
        info = zipfile.ZipInfo(f"{name}/{f}", time.localtime()[:6])
        info.create_system = 0          # MS-DOS
        info.external_attr = 0x20       # attribut « archive », rien d'autre
        info.compress_type = zipfile.ZIP_DEFLATED
        with open(os.path.join(stage, f), "rb") as src, z.open(info, "w") as dst:
            while chunk := src.read(1 << 20):
                dst.write(chunk)
PY
rm -rf "$STAGE"
ls -l build/BestSlayer.exe "build/${NAME}.zip"
echo "ZIP build/${NAME}.zip — ${LABEL}"
