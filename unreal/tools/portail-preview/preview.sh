#!/usr/bin/env bash
# Portes des vagues, Faille et Porte de l'Arène posées sur de vraies captures du jeu, sans moteur :
#   bash unreal/tools/portail-preview/preview.sh <dossier de sortie> <dossier des captures> [filtre]
# Captures attendues : celles du passage de matin.ps1 (noms en tête de scenes.py). Le dessin est celui du jeu, le rendu est approché.
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
export BS_REPO="$(cd "$HERE/../../.." && pwd)" BS_HERE="$HERE/../cloud-tests" BS_SRC="$HERE/../../BestSlayer/Source/BestSlayer"
DEST="${1:?dossier de sortie}"; SHOTS="${2:?dossier des captures}"
BS_OUT="$(mktemp -d)"; export BS_OUT
trap 'rm -rf "${BS_OUT:?}"' EXIT
bash "$BS_HERE/modules/vfx.fixture.sh"
g++ -std=c++20 -O2 -DBS_CLOUD_TESTS -I"$BS_HERE/shim" -I"$BS_SRC/Public" -I"$BS_SRC/Private/Tests" -I"$BS_OUT" -o "$BS_OUT/preview" "$HERE/preview.cpp" \
	"$BS_SRC"/Private/Hero/Common/BSFlatJson.cpp "$BS_SRC"/Private/UI/BSHudModels.cpp "$BS_SRC"/Private/Vfx/BSVfx{Types,Config}.cpp "$BS_SRC"/Private/Vfx/BS{AaaTear,HubPortal}.cpp
python3 "$HERE/scenes.py" avant "$SHOTS" "$BS_OUT" "$DEST" "${3:-}"
xargs -P "$(nproc)" -I{} "$BS_OUT/preview" {} < "$BS_OUT/listes.txt"
python3 "$HERE/scenes.py" apres "$SHOTS" "$BS_OUT" "$DEST" "${3:-}"
