#!/usr/bin/env bash
# Planches d'aperçu des annonces et impacts des ennemis, sans Unreal :
#   GODOT=<binaire 4.7.2> bash unreal/tools/enemy-fx-preview/preview.sh <dossier de sortie> [filtre]
# Filtre « relief » : cône et fissure sur une rampe et une estrade.
# Filtre « tard » : deuxièmes attaques, plaques de rupture, liens et entaille des Élites.
# Filtre « bestiaire » : Arpenteur, Bourdon et Glaneur.
# Filtre « bourreau » : la carte volée par ton dernier tueur, puis rendue.
# Rendu logiciel approché (vfx-preview), avec les vrais modèles posés. Sans $GODOT, Soigneur et Volant sont absents.
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
export BS_REPO="$(cd "$HERE/../../.." && pwd)" BS_HERE="$HERE/../cloud-tests" BS_SRC="$HERE/../../BestSlayer/Source/BestSlayer"
DEST="${1:?dossier de sortie}"
BS_OUT="$(mktemp -d)"
export BS_OUT
trap 'rm -rf "${BS_OUT:?}"' EXIT
mkdir "$BS_OUT/raw" "$BS_OUT/corps"
bash "$BS_HERE/modules/vfx.fixture.sh"
# Données réglées pour Unreal (Data/reglages), pas celles de Godot
python3 "$BS_HERE/tuned_data.py" "$BS_REPO" "$BS_OUT/reglages"
BS_ENEMIES="$BS_OUT/reglages/enemies.json" bash "$BS_HERE/modules/ennemis.fixture.sh"
bash "$BS_HERE/modules/bestiaire.fixture.sh"
MODELS="$BS_REPO/assets/models/enemies"
pose() { python3 "$HERE/pose_dump.py" "$1" "$2" "$3" "$BS_OUT/corps/$4.tri"; }
pose "$MODELS/enm_tank_tripo_rig.glb" attack_windup 0.6 tank
pose "$MODELS/enm_fissureur_tripo_rig.glb" attack_windup 0.6 fissureur
pose "$MODELS/enm_faucheur_tripo_rig.glb" idle 0.3 faucheur
PROPS="$HERE/../props"
pose "$PROPS/enm_arpenteur.glb" attack_windup 0.8 arpenteur
pose "$PROPS/enm_bourdon.glb" overload_windup 0.9 bourdon
pose "$PROPS/enm_glaneur.glb" dump_windup 0.9 glaneur
pose "$PROPS/enm_glaneur.glb" dump 0.2 glaneur_verse
if [[ -x "${GODOT:-}" ]]; then
	for ID in soigneur volant; do
		(cd "$BS_REPO" && timeout 300 "$GODOT" --headless --path . -s unreal/tools/export_enemy_shapes_glb.gd -- "$ID" "$BS_OUT/$ID.glb" > /dev/null 2>&1) &
	done
	wait
	pose "$BS_OUT/soigneur.glb" attack_windup 0.8 soigneur_prep
	pose "$BS_OUT/soigneur.glb" attack 0.15 soigneur_impulsion
	pose "$BS_OUT/volant.glb" attack_windup 0.7 volant_cabre
	pose "$BS_OUT/volant.glb" attack 0.25 volant_pique
	pose "$BS_OUT/volant.glb" grounded 0.3 volant_sol
fi
g++ -std=c++20 -O2 -DBS_CLOUD_TESTS -I"$BS_HERE/shim" -I"$BS_SRC/Public" -I"$BS_SRC/Private/Tests" -I"$BS_OUT" -o "$BS_OUT/preview" "$HERE/preview.cpp" \
	"$BS_SRC"/Private/Hero/Common/BSFlatJson.cpp "$BS_SRC"/Private/UI/BSHudModels.cpp "$BS_SRC"/Private/Vfx/BSVfx{Types,Sim,Config,Recipes,Feedback}.cpp \
	"$BS_SRC"/Private/Presentation/BS{ArrivalFx,AssembleModel,BossArrival,EndShot,ForgeDoorModel,Remains}.cpp "$BS_SRC"/Private/Hero/Control/BSHeroPoseMath.cpp "$BS_SRC"/Private/Bosses/BSRecycleurLogic.cpp \
	"$BS_SRC"/Private/Vfx/BS{DemainFx,AaaRift}.cpp "$BS_SRC"/Private/Hub/BSHubWaveFx.cpp "$BS_SRC"/Private/Items/BSItemCueFx.cpp "$BS_SRC"/Private/Enemies/BSEnemy{Fx,SpecialBrains,Rules,Brains}.cpp "$BS_SRC"/Private/Enemies/BSLateAttack.cpp "$BS_SRC"/Private/Enemies/BSNemesisFx.cpp "$BS_SRC"/Private/Combat/BSCombatMath.cpp
"$BS_OUT/preview" "$BS_OUT/raw" "$BS_OUT/corps" "${2:-}"
python3 "$HERE/../vfx-preview/sheet.py" "$BS_OUT/raw" "$DEST" 3
