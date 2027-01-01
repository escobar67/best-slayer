#!/usr/bin/env bash
# Compile l'export du décor du Radôme avec les faux en-têtes du cloud et l'écrit. Usage : preview_export.sh <sortie.bin>
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
tests="$here/../../cloud-tests"
export BS_HERE="$tests" BS_SRC="$here/../../../BestSlayer/Source/BestSlayer" BS_OUT="${TMPDIR:-/tmp}/bs-radome-preview" BS_REPO="$(cd "$here/../../../.." && pwd)"
mkdir -p "$BS_OUT"
bash "$tests/modules/radome.fixture.sh"
g++ -std=c++20 -O1 -DBS_CLOUD_TESTS -I"$tests/shim" -I"$BS_SRC/Public" -I"$BS_SRC/Private" -I"$BS_OUT" "$here/preview_export.cpp" \
	"$BS_SRC/Private/Arena/Radome/BSRadomeLayout.cpp" "$BS_SRC/Private/Arena/Radome/BSRadomeDecor.cpp" "$BS_SRC/Private/Hero/Common/BSFlatJson.cpp" -o "$BS_OUT/export"
"$BS_OUT/export" "$@"
