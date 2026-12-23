#!/usr/bin/env bash
# Compile l'export du décor avec les faux en-têtes du cloud et l'écrit. Usage : preview_export.sh <nuit|jour|obs> <graine> <sortie.bin>
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
tests="$here/../../cloud-tests"
export BS_HERE="$tests" BS_SRC="$here/../../../BestSlayer/Source/BestSlayer" BS_OUT="${TMPDIR:-/tmp}/bs-cloud-tests" BS_REPO="$(cd "$here/../../../.." && pwd)"
mkdir -p "$BS_OUT/cour-preview"
bash "$tests/modules/cour.fixture.sh"
export FLAGS="-std=c++20 -O2 -DBS_CLOUD_TESTS -I$tests/shim -I$BS_SRC/Public -I$BS_SRC/Private -I$BS_SRC/Private/Tests -I$BS_OUT"
objs=()
for f in Hero/Common/BSFlatJson Progression/BSGameRng Arena/Radome/BSRadomeLayout Arena/Cour/BSCourLayout Arena/Cour/BSCourMesh \
	Arena/Cour/BSCourPieces Arena/Cour/BSCourDecor Arena/Cour/BSCourCourt Arena/Cour/BSCourObservatory; do
	o="$BS_OUT/cour-preview/$(basename "$f").o"; objs+=("$o")
	g++ $FLAGS -c "$BS_SRC/Private/$f.cpp" -o "$o" &
done
for j in $(jobs -p); do wait "$j"; done
g++ $FLAGS "$here/preview_export.cpp" "${objs[@]}" -o "$BS_OUT/cour-preview/export"
"$BS_OUT/cour-preview/export" "$@"
