#!/usr/bin/env bash
# Planches d'aperçu des effets AAA, sans moteur :
#   bash unreal/tools/aaa-preview/preview.sh <dossier de sortie> [filtre] [effets par planche]
# Les formules des matériaux sont celles de setup_aaa_materials.py et setup_play_materials.py, compilées telles quelles.
# BS_LINES=1080 BS_FULL=1 : pleine définition, pour juger l'épaisseur d'un trait.
# BS_FOND=<fichier> … melee : la mêlée dans une vraie arène (arena/cour/preview_hlsl.py … --foule=1 --px=1280 --fond=<fichier>, puis BS_LINES=720).
# BS_LIEU=fonderie|cour_nuit|cour_jour|radome avec BS_FOND … lieu_ : zones, onde, restes, coups et objets dans ce lieu.
# BS_DENSITE=0.45 : densité de particules de la qualité basse. BS_COMPTE=1 (aaa) : sommets de chaque image.
# Rendu logiciel approché (pas une capture Unreal) : juge formes, tailles, couleurs et rythme avant le PC.
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
export BS_REPO="$(cd "$HERE/../../.." && pwd)" BS_HERE="$HERE/../cloud-tests" BS_SRC="$HERE/../../BestSlayer/Source/BestSlayer"
DEST="${1:?dossier de sortie}"
BS_OUT="$(mktemp -d)"
export BS_OUT
trap 'rm -rf "${BS_OUT:?}"' EXIT
mkdir "$BS_OUT/raw" "$BS_OUT/sheets"
bash "$BS_HERE/modules/vfx.fixture.sh"
python3 "$HERE/extract.py" "$BS_OUT/formulas.h"
python3 - "$BS_REPO/assets/vfx/flipbooks" "$BS_OUT/sheets" "$BS_SRC/../../Data/matieres_effets" <<'PY'
import glob, os, sys
from PIL import Image
for path in glob.glob(os.path.join(sys.argv[1], "*.png")) + glob.glob(os.path.join(sys.argv[3], "*.png")):
    with open(os.path.join(sys.argv[2], os.path.basename(path)[:-4] + ".rgba"), "wb") as f:
        f.write(Image.open(path).convert("RGBA").tobytes())
PY
g++ -std=c++20 -O2 -DBS_LINES="${BS_LINES:-540}" -DBS_CLOUD_TESTS -I"$BS_HERE/shim" -I"$BS_SRC/Public" -I"$BS_SRC/Private/Tests" -I"$BS_OUT" -I"$HERE" -o "$BS_OUT/preview" "$HERE/preview.cpp" \
	"$BS_SRC"/Private/Hero/Common/BSFlatJson.cpp "$BS_SRC"/Private/UI/BSHudModels.cpp "$BS_SRC"/Private/Vfx/BSVfx{Types,Sim,Config,Recipes,Feedback,Danger}.cpp "$BS_SRC"/Private/Vfx/BS{BrokenGround,DemainFx}.cpp \
	"$BS_SRC"/Private/Bosses/BS{Crapaud,Recycleur}Logic.cpp "$BS_SRC"/Private/Vfx/BSAaa{Flip,Air,Laser,Hit,Extra,Hero,Zone}.cpp \
	"$BS_SRC"/Private/Enemies/BSEnemy{Fx,SpecialBrains,Rules,Brains}.cpp "$BS_SRC"/Private/Enemies/BSLateAttack.cpp "$BS_SRC"/Private/Combat/BSCombatMath.cpp
N="$(nproc)"
PIDS=()
for ((I = 0; I < N; ++I)); do "$BS_OUT/preview" "$BS_OUT/raw" "${2:-}" "$I" "$N" "$BS_OUT/sheets" & PIDS+=($!); done
for P in "${PIDS[@]}"; do wait "$P"; done
python3 "$HERE/../vfx-preview/sheet.py" "$BS_OUT/raw" "$DEST" "${3:-4}"
