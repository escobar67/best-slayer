#!/usr/bin/env bash
# Formes des transformations, avant et après, sur les vrais héros et à la caméra du jeu, sans moteur :
#   bash unreal/tools/formes-preview/preview.sh <dossier des GLB> <dossier de sortie> [dossier de travail gardé]
# GLB attendus : fantassin.glb, severe.glb, breche.glb, demain_9.glb, wpn_remparts_breche.glb, wpn_severe_eclats.glb. Il faut bpy.
# Garder le dossier de travail évite de refaire les fonds (Blender) quand seul le code des formes change. BS_FORME=<id> : une seule.
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
export BS_REPO="$(cd "$HERE/../../.." && pwd)" BS_HERE="$HERE/../cloud-tests" BS_SRC="$HERE/../../BestSlayer/Source/BestSlayer"
GLB="$(cd "${1:?dossier des GLB}" && pwd)"; DEST="${2:?dossier de sortie}"; WORK="${3:-$(mktemp -d)}"
mkdir -p "$WORK/raw"; WORK="$(cd "$WORK" && pwd)"
export BS_OUT="$WORK"
[ -f "$WORK/fantassin.txt" ] || python3 "$HERE/../body-motion/glb_poses.py" "$GLB/fantassin.glb" "$WORK/fantassin.txt" -
for h in severe breche demain_9; do [ -f "$WORK/$h.txt" ] || gunzip -c "$HERE/../body-motion/heros_poses/$h.txt.gz" > "$WORK/$h.txt"; done
python3 "$HERE/scenes.py" plan "$WORK" "$GLB"
"${PYTHON:-python3}" "$HERE/plaques.py" "$WORK/plan.json" "$WORK" | grep PRISE || true
bash "$BS_HERE/modules/formes.fixture.sh"
g++ -std=c++20 -O2 -DBS_CLOUD_TESTS -I"$BS_HERE/shim" -I"$BS_SRC/Public" -I"$BS_SRC/Private/Tests" -I"$WORK" -o "$WORK/preview" "$HERE/preview.cpp" \
	"$BS_SRC"/Private/Hero/Common/BSFlatJson.cpp "$BS_SRC"/Private/UI/BSHudModels.cpp "$BS_SRC"/Private/Vfx/BSVfx{Types,Sim,Config,Recipes,Feedback,Danger}.cpp \
	"$BS_SRC"/Private/Vfx/BS{BrokenGround,BuildForms,FormMatter}.cpp "$BS_SRC"/Private/Vfx/BSAaa{Extra,Hit,Air,Flip}.cpp "$BS_SRC"/Private/Items/BSItemCueFx.cpp
python3 -c 'import sys; from PIL import Image; open(sys.argv[2], "wb").write(Image.open(sys.argv[1]).convert("RGBA").tobytes())' "$HERE/../../BestSlayer/Data/matieres_effets/pierre_brisee.png" "$WORK/pierre.rgba"
python3 "$HERE/scenes.py" ordres "$WORK"
"$WORK/preview" "$WORK/scene.txt" "$WORK/raw"
python3 "$HERE/scenes.py" planches "$WORK" "$DEST"
