#!/usr/bin/env bash
# Tableau d'amplitude de tous les coups, sans moteur : bash unreal/tools/body-motion/amplitude.sh [avant]
# « avant » coupe les gestes écrits (gestes.json) : le clip seul. Héros : heros_poses/ ; le reste : GLB du dépôt.
# ENM_JEU : dossier de enm_soigneur_jeu.glb et enm_volant_jeu.glb (exports du jeu) ; absents, ces deux-là disent ÉCHEC.
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"; repo="$here/../../.."
src="$repo/unreal/BestSlayer/Source/BestSlayer"; data="$repo/unreal/BestSlayer/Data"
work="${WORK:-$(mktemp -d)}"; mkdir -p "$work/pose"
bash "$here/poses_coups.sh" "$work/pose"
for f in animation gestes boss_gestures; do python3 "$here/flat_json.py" "$data/$f.json" "$work/$f.flat"; done
python3 "$here/frappes.py" "$repo" "$here/heros_poses/impacts.json" "$work/frappes.txt"
g++ -std=c++20 -O2 -DBS_CLOUD_TESTS -I"$here/../cloud-tests/shim" -I"$src/Public" -I"$here" -o "$work/amplitude" "$here/amplitude.cpp" \
	"$src"/Private/Animation/BS{BodyGait,BodyMood,BodyPose,BossGesture,GestureTrack,StrikeGlow}.cpp "$src"/Private/Hero/Common/BSFlatJson.cpp "$src"/Private/Hero/Control/BSHeroPoseMath.cpp
"$work/amplitude" "$work/pose" "$work/animation.flat" "$work/gestes.flat" "$work/boss_gestures.flat" "$work/frappes.txt" "${1:-tableau}"
