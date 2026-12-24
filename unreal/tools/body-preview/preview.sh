#!/usr/bin/env bash
# Planches d'aperçu du corps des ennemis (variantes, coup, quatre morts), sans moteur :
#   bash unreal/tools/body-preview/preview.sh <dossier de sortie>
# dump.cpp fait tourner le code du jeu (BSEnemyBodyFx) ; render.py pose le résultat sur les vrais modèles (Blender).
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
export BS_REPO="$(cd "$HERE/../../.." && pwd)" BS_HERE="$HERE/../cloud-tests" BS_SRC="$HERE/../../BestSlayer/Source/BestSlayer"
DEST="${1:?dossier de sortie}"
BS_OUT="$(mktemp -d)"
export BS_OUT
trap 'rm -rf "${BS_OUT:?}"' EXIT
bash "$BS_HERE/modules/corps.fixture.sh"
g++ -std=c++20 -O2 -DBS_CLOUD_TESTS -I"$BS_HERE/shim" -I"$BS_SRC/Public" -I"$BS_OUT" -o "$BS_OUT/dump" "$HERE/dump.cpp" \
	"$BS_SRC"/Private/Animation/BS{EnemyBodyFx,CrowdVariety,AnimTypes}.cpp "$BS_SRC"/Private/Presentation/BSClipRules.cpp
"$BS_OUT/dump" "$BS_OUT/body.json"
python3 "$HERE/render.py" "$BS_OUT/body.json" "$DEST"
