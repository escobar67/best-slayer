#!/usr/bin/env bash
# Fixture du module corps_vivant : squelettes et clips des GLB du dépôt en texte, réglages aplatis, et l'en-tête qui dit où.
set -euo pipefail
tools="$BS_HERE/../body-motion"; data="$BS_SRC/../../Data"; dest="$BS_OUT/corps_vivant"
mkdir -p "$dest"
pose() { python3 "$tools/glb_poses.py" "$BS_REPO/assets/models/$1/$2.glb" "$dest/$2.txt" "${3:--}"; }
pose enemies enm_faucheur_tripo_rig
pose enemies enm_tank_tripo_rig
for m in fissureur tireur petard; do pose enemies "enm_${m}_tripo_rig"; done
for m in arpenteur bourdon glaneur; do python3 "$tools/glb_poses.py" "$BS_HERE/../props/enm_$m.glb" "$dest/enm_$m.txt" -; done
# Boss : l'attente, la marche et les clips où leurs gestes de riposte prennent leurs morceaux
clips() { python3 -c 'import json, sys
g = json.load(open(sys.argv[1], encoding="utf-8"))["bosses"][sys.argv[2]]
print(",".join(sorted({"idle", "move"} | {v["clip"] for k, v in g.items() if not k.startswith("_")})))' "$data/boss_gestures.json" "$1"; }
pose bosses bos_contremaitre_robot "$(clips contremaitre)"
pose bosses bos_mere_crachat_tripo "$(clips mere_crachat)"
pose bosses bos_grand_recycleur_tripo "$(clips grand_recycleur)"
pose bosses bos_astrarique_tripo "$(clips astrarique)"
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
#define BS_BODY_DIR "$dest/"
H
