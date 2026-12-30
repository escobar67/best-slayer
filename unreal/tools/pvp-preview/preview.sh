#!/usr/bin/env bash
# Planches d'aperçu des formes du PvP (BSPvpFx, arène de BSDebordementLayout, vrai modèle du Fanal), sans moteur :
#   bash unreal/tools/pvp-preview/preview.sh <dossier de sortie> [filtre]
# Reprend le petit rendu logiciel de tools/vfx-preview (approché : ce n'est PAS une capture Unreal).
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
export BS_REPO="$(cd "$HERE/../../.." && pwd)" BS_HERE="$HERE/../cloud-tests" BS_SRC="$HERE/../../BestSlayer/Source/BestSlayer"
DEST="${1:?dossier de sortie}"
BS_OUT="$(mktemp -d)"
export BS_OUT
trap 'rm -rf "${BS_OUT:?}"' EXIT
mkdir "$BS_OUT/raw"
bash "$BS_HERE/modules/vfx.fixture.sh"
bash "$BS_HERE/modules/pvp.fixture.sh"
sed '/^int main/,$d' "$HERE/../vfx-preview/preview.cpp" > "$BS_OUT/BSPreviewRenderer.h"
g++ -std=c++20 -O2 -DBS_CLOUD_TESTS -I"$BS_HERE/shim" -I"$BS_SRC/Public" -I"$BS_SRC/Private/Tests" -I"$BS_SRC/Private/PvP/Tests" -I"$BS_OUT" -o "$BS_OUT/preview" "$HERE/preview.cpp" \
	"$BS_SRC"/Private/Hero/Common/BSFlatJson.cpp "$BS_SRC"/Private/UI/BSHudModels.cpp "$BS_SRC"/Private/Vfx/BSVfx{Types,Sim,Config,Recipes,Feedback}.cpp "$BS_SRC"/Private/Vfx/BSBrokenGround.cpp \
	"$BS_SRC"/Private/PvP/BS{PvpModel,PvpEndShow,PvpFanalModel,PvpFx,DebordementLayout,DebordementRules,FanalRules,PvpConfig,PvpMatchConfig,PvpBotBrain,PvpCombatRules,PvpEconomy,DebordementSends}.cpp
N="$(nproc)"
for ((I = 0; I < N; ++I)); do "$BS_OUT/preview" "$BS_OUT/raw" "${2:-}" "$I" "$N" & done
wait
python3 "$HERE/../vfx-preview/sheet.py" "$BS_OUT/raw" "$DEST" 3
