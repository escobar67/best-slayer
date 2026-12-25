#!/usr/bin/env bash
# Compile placements.cpp avec la logique du jeu et écrit le décor du Radôme : bash placements.sh <sortie.json>
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"; out="$(realpath -m "$1")"; tmp="$(mktemp -d)"; trap 'rm -rf "$tmp"' EXIT
export BS_HERE="$here/../../cloud-tests" BS_SRC="$here/../../../BestSlayer/Source/BestSlayer" BS_OUT="$tmp" BS_REPO="$here/../../../.."
bash "$BS_HERE/modules/radome.fixture.sh"
g++ -std=c++20 -O1 -DBS_CLOUD_TESTS -I"$BS_HERE/shim" -I"$BS_SRC/Public" -I"$tmp" "$here/placements.cpp" "$BS_SRC/Private/Arena/Radome/BSRadomeDecor.cpp" \
	"$BS_SRC/Private/Arena/Radome/BSRadomeLayout.cpp" "$BS_SRC/Private/Hero/Common/BSFlatJson.cpp" -o "$tmp/placements"
"$tmp/placements" > "$out"
