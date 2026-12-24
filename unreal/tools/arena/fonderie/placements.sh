#!/usr/bin/env bash
# Compile placements.cpp avec la logique du jeu et écrit les poses du décor : bash placements.sh <sortie.json> [debordement]
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"; out="$(realpath -m "$1")"; tmp="$(mktemp -d)"; trap 'rm -rf "$tmp"' EXIT
export BS_HERE="$here/../../cloud-tests" BS_SRC="$here/../../../BestSlayer/Source/BestSlayer" BS_OUT="$tmp" BS_REPO="$here/../../../.."
bash "$BS_HERE/modules/fonderie.fixture.sh"
g++ -std=c++20 -Wall -Wextra -Wshadow -Werror -Wno-unused-parameter -DBS_CLOUD_TESTS -I"$BS_HERE/shim" -I"$BS_SRC/Public" -I"$tmp" \
	"$here/placements.cpp" "$BS_SRC/Private/Arena/BSFonderieKit.cpp" "$BS_SRC/Private/Arena/BSArenaSpace.cpp" -o "$tmp/placements"
"$tmp/placements" ${2:+"$2"} > "$out"
