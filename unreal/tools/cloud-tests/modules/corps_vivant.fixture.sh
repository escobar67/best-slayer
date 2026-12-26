#!/usr/bin/env bash
# Fixture du module corps_vivant : squelettes et clips des GLB du dépôt en texte, réglages aplatis, et l'en-tête qui dit où.
set -euo pipefail
tools="$BS_HERE/../body-motion"; data="$BS_SRC/../../Data"; dest="$BS_OUT/corps_vivant"
mkdir -p "$dest"
pose() { python3 "$tools/glb_poses.py" "$BS_REPO/assets/models/$1/$2.glb" "$dest/$2.txt" "${3:--}"; }
# Ennemis, boss et héros, avec tous leurs clips ; puis les coups tels que le jeu les lance (contrôle d'amplitude, amplitude.h)
bash "$tools/poses_coups.sh" "$dest"
python3 "$tools/frappes.py" "$BS_REPO" "$tools/heros_poses/impacts.json" "$dest/frappes.txt"
python3 "$tools/flat_json.py" "$data/gestes.json" "$dest/gestes_ecrits.flat"
pose characters chr_breche_tripo
# Le GLB du dépôt est 2,09 fois plus petit que son export pour le jeu (bassin à 52,7 contre 110,1 cm), dont le cycle porte les cotes
awk 'NR > 1 && $1 != "CLIP" { $3 *= 2.09; $4 *= 2.09; $5 *= 2.09 } { print }' "$dest/chr_breche_tripo.txt" > "$dest/breche_jeu.txt"
python3 "$tools/flat_json.py" "$data/animation.json" "$dest/animation.flat"
python3 "$tools/flat_json.py" "$BS_REPO/assets/data/bosses.json" "$dest/bosses.flat"
python3 "$tools/flat_json.py" "$data/reglages/bosses.json" "$dest/ripostes.flat"
python3 "$tools/flat_json.py" "$data/boss_gestures.json" "$dest/gestes.flat"
python3 "$tools/flat_json.py" "$data/gaits/course_lourde.json" "$dest/course.flat"
cat > "$BS_OUT/BSBodyFixture.h" <<H
// Généré par modules/corps_vivant.fixture.sh : ne pas modifier.
#pragma once
#include "$tools/body_rig.h"
#include "$tools/amplitude.h"
#define BS_BODY_DIR "$dest/"
H
