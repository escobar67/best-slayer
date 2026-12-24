#!/usr/bin/env bash
# Module boss_partie : la fixture du module match, lue dans les données réglées (espace BSMatchTunedFixture).
set -euo pipefail
tuned="$BS_OUT/boss_partie"
mkdir -p "$tuned/assets/data" "$tuned/out"
python3 "$BS_HERE/tuned_data.py" "$BS_REPO" "$tuned/assets/data"
BS_REPO="$tuned" BS_OUT="$tuned/out" bash "$BS_HERE/modules/match.fixture.sh"
sed 's/BSMatchJsonFixture/BSMatchTunedFixture/' "$tuned/out/BSMatchJsonFixture.h" > "$BS_OUT/BSMatchTunedFixture.h"
