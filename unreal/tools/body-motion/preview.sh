#!/usr/bin/env bash
# Planches avant / après du corps vivant et glissement des pieds en cm, sans moteur :
#   bash unreal/tools/body-motion/preview.sh <dossier des GLB du jeu> <dossier de sortie> [planche…]
# GLB attendus : fantassin.glb, breche.glb (exports du jeu, unreal/tools/export_models), enm_faucheur_tripo_rig.glb,
# enm_tireur_tripo_rig.glb, enm_soigneur_jeu.glb, enm_volant_jeu.glb, enm_tank_tripo_rig.glb, enm_fissureur_tripo_rig.glb, enm_petard_tripo_rig.glb, bos_{contremaitre_robot,mere_crachat_tripo,grand_recycleur_tripo,astrarique_tripo}.glb,
# wpn_remparts_breche.glb. Il faut bpy (Blender en module Python) ; PYTHON choisit l'interpréteur.
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
src="$here/../../BestSlayer/Source/BestSlayer"; data="$here/../../BestSlayer/Data"
glb="${1:?dossier des GLB}"; dest="${2:?dossier de sortie}"; shift 2
work="$(mktemp -d)"; trap 'rm -rf "${work:?}"' EXIT
mkdir -p "$work/pose" "$dest"
for m in fantassin breche enm_faucheur_tripo_rig enm_tank_tripo_rig enm_fissureur_tripo_rig enm_petard_tripo_rig enm_tireur_tripo_rig enm_soigneur_jeu enm_volant_jeu bos_contremaitre_robot bos_mere_crachat_tripo bos_grand_recycleur_tripo bos_astrarique_tripo; do python3 "$here/glb_poses.py" "$glb/$m.glb" "$work/pose/$m.txt"; done
python3 "$here/flat_json.py" "$data/animation.json" "$work/body.flat"
python3 "$here/flat_json.py" "$data/gaits/course_lourde.json" "$work/gait.flat"
python3 "$here/flat_json.py" "$data/boss_gestures.json" "$work/gestures.flat"
python3 "$here/flat_json.py" "$data/reglages/bosses.json" "$work/bosses.flat"
g++ -std=c++20 -O2 -DBS_CLOUD_TESTS -I"$here/../cloud-tests/shim" -I"$src/Public" -I"$here" -o "$work/preview" "$here/preview.cpp" \
	"$src"/Private/Animation/BS{BodyGait,BodyMood,BodyPose,BossGesture,GestureTrack,StrikeGlow}.cpp "$src"/Private/Hero/Common/BSFlatJson.cpp "$src"/Private/Hero/Control/BSHeroPoseMath.cpp
"$work/preview" "$work/pose" "$work/body.flat" "$work/gait.flat" "$work/poses.json" "$work/gestures.flat" "$work/bosses.flat"
"${PYTHON:-python3}" "$here/render.py" "$work/poses.json" "$glb" "$dest" "$@"
