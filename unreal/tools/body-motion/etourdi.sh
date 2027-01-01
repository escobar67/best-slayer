#!/usr/bin/env bash
# Boss étourdi et frappé par l'exécution, sans moteur : mesures, puis images si un dossier de sortie est donné.
#   bash unreal/tools/body-motion/etourdi.sh [dossier de sortie] [étiquette] [animation.json] [boss…]
# animation.json : celui du dépôt par défaut ; une ancienne version donne l'« avant ». Les images demandent bpy (PYTHON choisit l'interpréteur).
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"; repo="$here/../../.."
src="$repo/unreal/BestSlayer/Source/BestSlayer"
dest="${1:-}"; tag="${2:-apres}"; file="${3:-$repo/unreal/BestSlayer/Data/animation.json}"; shift $(( $# < 3 ? $# : 3 ))
work="${WORK:-$(mktemp -d)}"; mkdir -p "$work/pose"
bash "$here/poses_coups.sh" "$work/pose"
python3 "$here/flat_json.py" "$file" "$work/$tag.flat"
g++ -std=c++20 -O2 -DBS_CLOUD_TESTS -I"$here/../cloud-tests/shim" -I"$src/Public" -I"$here" -o "$work/etourdi" "$here/etourdi.cpp" \
	"$src"/Private/Animation/BS{BodyGait,BodyMood,BodyPose,BossGesture,GestureTrack,StrikeGlow}.cpp "$src"/Private/Hero/Common/BSFlatJson.cpp "$src"/Private/Hero/Control/BSHeroPoseMath.cpp
"$work/etourdi" "$work/pose" "$work/$tag.flat" "$work/$tag.json"
if [ -n "$dest" ]; then
	mkdir -p "$dest"
	"${PYTHON:-python3}" "$here/etourdi.py" "$work/$tag.json" "$work/pose" "$repo/assets/models/bosses" "$dest" "$tag" "$@" > "$work/rendu.log" 2>&1 || { tail -20 "$work/rendu.log"; exit 1; }
fi
