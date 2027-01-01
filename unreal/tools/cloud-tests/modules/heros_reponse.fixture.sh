#!/usr/bin/env bash
# Module heros_reponse : BSHeroJsonFixture.h (données du jeu) et BSTunedJsonFixture.h (les mêmes, réglages d'Unreal posés).
set -euo pipefail
bash "$BS_HERE/modules/heros_commun.fixture.sh"
python3 "$BS_HERE/tuned_data.py" "$BS_REPO" "$BS_OUT/reglages"
root="$BS_OUT/reglages_racine"
rm -rf "$root"; mkdir -p "$root/assets"
ln -s "$BS_OUT/reglages" "$root/assets/data"
BS_REPO="$root" BS_OUT="$root" bash "$BS_HERE/modules/heros_commun.fixture.sh"
sed 's/BSHeroJsonFixture/BSTunedJsonFixture/g' "$root/BSHeroJsonFixture.h" > "$BS_OUT/BSTunedJsonFixture.h"
