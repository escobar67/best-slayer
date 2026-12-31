#!/usr/bin/env bash
# Triangles et appels de dessin d'une image de vague, avant et après la découpe du décor, par arène et par niveau de qualité.
# Usage : bash unreal/tools/perf/mesure_image.sh [triangles par cellule] [taille minimale en cm]   (sans rien : valeurs du jeu)
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"; tests="$here/../cloud-tests"
export BS_HERE="$tests" BS_SRC="$(cd "$here/../../BestSlayer/Source/BestSlayer" && pwd)" BS_OUT="${TMPDIR:-/tmp}/bs-mesure-image" BS_REPO="$(cd "$here/../../.." && pwd)"
mkdir -p "$BS_OUT"
bash "$tests/modules/cour.fixture.sh"; bash "$tests/modules/radome.fixture.sh"
# les deux fiches de qualité, avec le même remplissage que les JSON du Radôme
python3 - "$BS_REPO/unreal/BestSlayer/Data" "$BS_OUT/BSRadomeJsonFixture.h" <<'PY'
import json, sys
src, dst = sys.argv[1:]
with open(dst, "a", encoding="utf-8") as f:
    for name, file in (("Far", "foule_lointaine.json"), ("Tiers", "niveaux_qualite.json")):
        f.write("namespace BSRadomeJsonFixture { inline void Load%s(FBSFlatJson& J) {\n" % name)
        for key, value in json.load(open(f"{src}/{file}", encoding="utf-8")).items():
            if not key.startswith("_"):
                for k, v in ([(f"{key}.{i}", x) for i, x in enumerate(value)] if isinstance(value, list) else [(key, value)]):
                    f.write(f'\tJ.AddNumber("{k}", {float(v)!r}f);\n')
        f.write("} }\n")
PY
flags="-std=c++20 -O2 -DBS_CLOUD_TESTS -I$tests/shim -I$BS_SRC/Public -I$BS_SRC/Private -I$BS_SRC/Private/Tests -I$BS_OUT"
objs=()
for f in Hero/Common/BSFlatJson Progression/BSGameRng Arena/BSArenaSpace Arena/BSDecorCells Arena/Radome/BSRadomeLayout Arena/Radome/BSRadomeDecor \
	Arena/Cour/BSCourLayout Arena/Cour/BSCourMesh Arena/Cour/BSCourPieces Arena/Cour/BSCourDecor Arena/Cour/BSCourCourt Arena/Cour/BSCourObservatory \
	Core/BSQualityTiers Presentation/BSFarCrowd; do
	o="$BS_OUT/$(basename "$f").o"; objs+=("$o")
	g++ $flags -c "$BS_SRC/Private/$f.cpp" -o "$o" &
done
for j in $(jobs -p); do wait "$j"; done
g++ $flags "$here/mesure_image.cpp" "${objs[@]}" -o "$BS_OUT/mesure"
"$BS_OUT/mesure" "$@"
