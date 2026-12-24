#!/usr/bin/env bash
# Fixture du module corps_vivant : squelettes et clips des GLB du dépôt en texte, réglages aplatis, et l'en-tête qui dit où.
set -euo pipefail
tools="$BS_HERE/../body-motion"; data="$BS_SRC/../../Data"; dest="$BS_OUT/corps_vivant"
mkdir -p "$dest"
pose() { python3 "$tools/glb_poses.py" "$BS_REPO/assets/models/$1/$2.glb" "$dest/$2.txt" "${3:--}"; }
pose enemies enm_faucheur_tripo_rig
pose enemies enm_tank_tripo_rig
pose bosses bos_contremaitre_robot idle,move
pose characters chr_breche_tripo
python3 "$tools/flat_json.py" "$data/animation.json" "$dest/animation.flat"
python3 "$tools/flat_json.py" "$data/gaits/course_lourde.json" "$dest/course.flat"
cat > "$BS_OUT/BSBodyFixture.h" <<H
// Généré par modules/corps_vivant.fixture.sh : ne pas modifier.
#pragma once
#include "$tools/body_rig.h"
#define BS_BODY_DIR "$dest/"
H
