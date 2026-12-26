#!/usr/bin/env bash
# Module bestiaire_heros : les données des héros (réglées pour Unreal) et celles des ennemis.
set -euo pipefail
bash "$BS_HERE/modules/heros_reponse.fixture.sh"
bash "$BS_HERE/modules/bestiaire.fixture.sh"
