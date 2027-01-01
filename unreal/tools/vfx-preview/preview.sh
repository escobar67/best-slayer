#!/usr/bin/env bash
# Planches d'aperçu des effets, sans moteur :
#   bash unreal/tools/vfx-preview/preview.sh <dossier de sortie> [filtre] [effets par planche]
# BS_DENSITE=0.45 : densité de particules de la qualité basse. BS_COMPTE=1 (aaa) : sommets de chaque image.
# Rendu logiciel approché (pas une capture Unreal) : sert à juger formes, tailles, couleurs et rythme avant le PC.
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
export BS_REPO="$(cd "$HERE/../../.." && pwd)" BS_HERE="$HERE/../cloud-tests" BS_SRC="$HERE/../../BestSlayer/Source/BestSlayer"
DEST="${1:?dossier de sortie}"
BS_OUT="$(mktemp -d)"
export BS_OUT
trap 'rm -rf "${BS_OUT:?}"' EXIT
mkdir "$BS_OUT/raw"
bash "$BS_HERE/modules/vfx.fixture.sh"
g++ -std=c++20 -O2 -DBS_CLOUD_TESTS -I"$BS_HERE/shim" -I"$BS_SRC/Public" -I"$BS_SRC/Private/Tests" -I"$BS_OUT" -o "$BS_OUT/preview" "$HERE/preview.cpp" \
	"$BS_SRC"/Private/Hero/Common/BSFlatJson.cpp "$BS_SRC"/Private/UI/BSHudModels.cpp "$BS_SRC"/Private/Vfx/BSVfx{Types,Sim,Config,Recipes,Feedback}.cpp "$BS_SRC"/Private/Vfx/BSBrokenGround.cpp \
	"$BS_SRC"/Private/Presentation/BS{ArrivalFx,AssembleModel,BossArrival,EndShot,ForgeDoorModel,Remains}.cpp "$BS_SRC"/Private/Hero/Control/BSHeroPoseMath.cpp "$BS_SRC"/Private/Bosses/BSRecycleurLogic.cpp "$BS_SRC"/Private/Items/BSItemCueFx.cpp "$BS_SRC"/Private/Vfx/BSDemainFx.cpp "$BS_SRC"/Private/Vfx/BS{AaaRift,HubPortal}.cpp "$BS_SRC"/Private/Hub/BSHubWaveFx.cpp
N="$(nproc)"
for ((I = 0; I < N; ++I)); do "$BS_OUT/preview" "$BS_OUT/raw" "${2:-}" "$I" "$N" & done
wait
python3 "$HERE/sheet.py" "$BS_OUT/raw" "$DEST" "${3:-4}"
